/* Standalone Linux IA-64 code generation for small scalar functions.
 * Distributed under the GNU General Public License, version 2 or later.
 */
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <unistd.h>

#include "elf_defines.h"
#include <sys/elf_whirl.h>

#include "defs.h"
#include "config.h"
#include "config_elf_targ.h"
#include "cmplrs/rcodes.h"
#include "errors.h"
#define MODULE_NAME ia64_leaf_be
#include "err_host.tab"
#include "mempool.h"
#include "wn.h"
#include "pu_info.h"
#include "ir_bread.h"
#include "stab.h"
#include "targ_sim.h"
#include "targ_isa_enums.h"
#include "targ_isa_operands.h"
#include "ti_asm.h"
#include "ti_errors.h"
#include "wn_pragmas.h"

INT8 Debug_Level = 0;

static INT Formal_Register(const WN *value, const WN *entry,
                           const INT *registers)
{
    if (WN_opcode(value) != OPC_I8I8LDID || WN_offset(value) != 0 ||
        WN_field_id(value) != 0 || TY_is_volatile(WN_ty(value)))
        return -1;

    for (INT i = 0; i < WN_num_formals(entry); ++i) {
        if (WN_st_idx(value) == WN_st_idx(WN_formal(entry, i)))
            return registers[i];
    }
    return -1;
}

struct Instruction {
    TOP opcode;
    INT64 result[ISA_OPERAND_max_results];
    INT64 operands[ISA_OPERAND_max_operands];
};

struct Direct_Call {
    ST_IDX target;
    size_t offset;
};

struct Object_Code {
    std::vector<ISA_BUNDLE> bundles;
    std::vector<Direct_Call> calls;
};

static const INT64 Return_Address = 0;  // b0
static const INT64 Global_Pointer = 1;   // r1
static const INT64 Stack_Pointer = 12;   // r12
static const INT64 Previous_Function_State = 64;  // ar.pfs
static const INT64 Call_Scratch_Size = 16;
static const INT First_Stacked_Register = 32;

static Instruction Branch(TOP opcode)
{
    return {opcode, {Return_Address}, {
        0, ISA_ECV_Intval(ECV_bwh_sptk), ISA_ECV_Intval(ECV_ph_many),
        ISA_ECV_Intval(ECV_dh_clr), Return_Address
    }};
}

static bool Emit_Bundle(Object_Code &code, const Instruction &memory,
                        const Instruction &integer, const Instruction &last)
{
    const Instruction instructions[] = {memory, integer, last};
    ISA_PACK_INST slots[ISA_MAX_SLOTS];
    UINT64 units = 0;
    for (INT slot = 0; slot < ISA_MAX_SLOTS; ++slot) {
        const Instruction &inst = instructions[slot];
        if (TI_ASM_Pack_Inst(inst.opcode, inst.result, inst.operands, &slots[slot]) != 1)
            return false;
        units = (units << ISA_TAG_SHIFT) | ISA_EXEC_Unit_Prop(inst.opcode);
    }
    ISA_BUNDLE bundle;
    if (TI_ASM_Pack_Bundle(units, 1, slots, &bundle) == TI_RC_ERROR)
        return false;
    code.bundles.push_back(bundle);
    return true;
}

static const Instruction Nop_M = {TOP_nop_m, {}, {}};
static const Instruction Nop_I = {TOP_nop_i, {}, {}};

static bool Emit_Integer(Object_Code &code, const Instruction &inst)
{
    return Emit_Bundle(code, Nop_M, inst, Nop_I);
}

static bool Select_Call(const WN *value, const WN *entry, const INT *registers,
                        TY_IDX return_type, Object_Code &code)
{
    const WN *block = WN_kid0(value);
    const WN *result = WN_kid1(value);
    if (WN_operator(block) != OPR_BLOCK || WN_opcode(result) != OPC_I8I8LDID ||
        WN_offset(result) != -1 || WN_st(result) != Return_Val_Preg)
        return false;
    const WN *call = WN_first(block);
    if (!call || WN_next(call) || WN_opcode(call) != OPC_I8CALL)
        return false;
    const INT outputs = WN_kid_count(call);
    const ST *callee = WN_st(call);
    if (outputs < 1 || outputs > 2 || ST_class(callee) != CLASS_FUNC ||
        ST_is_weak_symbol(callee) ||
        (ST_sclass(callee) != SCLASS_TEXT && ST_sclass(callee) != SCLASS_EXTERN))
        return false;
    const TY_IDX callee_type = ST_pu_type(callee);
    if (!TY_has_prototype(callee_type) || TY_is_varargs(Ty_Table[callee_type]) ||
        TY_mtype(TY_ret_type(callee_type)) != MTYPE_I8)
        return false;

    const INT inputs = WN_num_formals(entry);
    const INT saved_pfs = First_Stacked_Register + inputs;
    const INT saved_b0 = saved_pfs + 1;
    const INT saved_gp = saved_pfs + 2;
    const INT locals = 3;
    const INT first_output = saved_pfs + locals;
    INT sources[2];
    INT destinations[2];
    Setup_Output_Parameter_Locations(return_type);
    TYLIST_IDX callee_formal = TY_tylist(callee_type) + 1;
    for (INT i = 0; i < outputs; ++i, ++callee_formal) {
        const WN *parameter = WN_kid(call, i);
        const TY_IDX expected = Tylist_Table[callee_formal];
        if (WN_opcode(parameter) != OPC_I8PARM || !WN_Parm_By_Value(parameter) ||
            TY_mtype(WN_ty(parameter)) != MTYPE_I8 ||
            !expected || TY_mtype(expected) != MTYPE_I8)
            return false;
        sources[i] = Formal_Register(WN_kid0(parameter), entry, registers);
        if (sources[i] < 0)
            return false;
        const PREG_NUM preg = PLOC_reg(Get_Output_Parameter_Location(expected));
        if (!Is_Int_Output_Preg(preg))
            return false;
        destinations[i] = first_output + Int_Preg_Max_Offset - preg;
    }
    if (Tylist_Table[callee_formal])
        return false;

    // Reserve the callee's memory-stack scratch area. Keep return state
    // in stacked locals, which the register-stack engine preserves across calls.
    // TOP_alloc takes input, local, output, and rotating register counts.
    if (!Emit_Bundle(code, {TOP_alloc, {saved_pfs}, {inputs, locals, outputs, 0}},
                     Nop_I, Nop_I) ||
        !Emit_Integer(code, {TOP_mov_f_br, {saved_b0}, {0, Return_Address}}) ||
        !Emit_Integer(code, {TOP_adds, {saved_gp}, {0, 0, Global_Pointer}}) ||
        !Emit_Integer(code, {TOP_adds, {Stack_Pointer}, {0, -Call_Scratch_Size, Stack_Pointer}}))
        return false;

    for (INT i = 0; i < outputs; ++i) {
        if (!Emit_Integer(code, {TOP_adds, {destinations[i]}, {0, 0, sources[i]}}))
            return false;
    }

    // IA-64 relocations encode the instruction slot in the low offset bits.
    const size_t call_offset = code.bundles.size() * sizeof(ISA_BUNDLE) + 2;
    if (!Emit_Bundle(code, Nop_M, Nop_I, Branch(TOP_br_call)))
        return false;
    code.calls.push_back({ST_st_idx(callee), call_offset});

    return Emit_Integer(code, {TOP_adds, {Global_Pointer}, {0, 0, saved_gp}}) &&
           Emit_Integer(code, {TOP_mov_t_br, {Return_Address}, {0, saved_b0}}) &&
           Emit_Integer(code, {TOP_mov_t_ar_r_i, {Previous_Function_State}, {0, saved_pfs}}) &&
           Emit_Integer(code, {TOP_adds, {Stack_Pointer}, {0, Call_Scratch_Size, Stack_Pointer}}) &&
           Emit_Bundle(code, Nop_M, Nop_I, Branch(TOP_br_ret));
}

static bool Select_Function(WN *entry, TY_IDX function_type, Object_Code &code)
{
    if (WN_operator(entry) != OPR_FUNC_ENTRY ||
        WN_num_formals(entry) < 1 || WN_num_formals(entry) > 2 ||
        TY_is_varargs(Ty_Table[function_type]) ||
        TY_mtype(TY_ret_type(function_type)) != MTYPE_I8 ||
        WN_first(WN_func_pragmas(entry)) || WN_first(WN_func_varrefs(entry)))
        return FALSE;

    const TY_IDX return_type = TY_ret_type(function_type);
    INT registers[2];
    Setup_Input_Parameter_Locations(return_type);
    for (INT i = 0; i < WN_num_formals(entry); ++i) {
        const ST *formal = WN_st(WN_formal(entry, i));
        if (ST_sclass(formal) != SCLASS_FORMAL || !ST_is_value_parm(formal) ||
            TY_mtype(ST_type(formal)) != MTYPE_I8 ||
            TY_is_volatile(ST_type(formal)))
            return FALSE;
        registers[i] = PLOC_reg(Get_Input_Parameter_Location(ST_type(formal)));
    }

    const WN *ret = WN_entry_first(entry);
    if (ret && WN_operator(ret) == OPR_PRAGMA &&
        WN_pragma(ret) == WN_PRAGMA_PREAMBLE_END)
        ret = WN_next(ret);
    if (!ret || WN_operator(ret) != OPR_RETURN_VAL || WN_next(ret))
        return FALSE;

    const WN *value = WN_kid0(ret);
    if (WN_opcode(value) == OPC_I8COMMA)
        return Select_Call(value, entry, registers, return_type, code);

    const RETURN_INFO returns = Get_Return_Info(return_type, No_Simulated);
    Instruction inst = {TOP_adds, {RETURN_INFO_preg(returns, 0)}, {}};
    if (WN_opcode(value) == OPC_I8ADD || WN_opcode(value) == OPC_I8SUB) {
        inst.opcode = WN_opcode(value) == OPC_I8ADD ? TOP_add : TOP_sub;
        inst.operands[1] = Formal_Register(WN_kid0(value), entry, registers);
        inst.operands[2] = Formal_Register(WN_kid1(value), entry, registers);
        if (inst.operands[1] < 0 || inst.operands[2] < 0)
            return false;
    } else {
        inst.operands[2] = Formal_Register(value, entry, registers);
        if (inst.operands[2] < 0)
            return false;
    }
    return Emit_Bundle(code, Nop_M, inst, Branch(TOP_br_ret));
}

struct Function {
    ST_IDX symbol;
    size_t offset;
    size_t size;
};


static void Add_Function_Symbol(ST_IDX index, size_t offset, size_t size,
                                std::string &strings, std::vector<Elf64_Sym> &symbols)
{
    const char *name = ST_name(&St_Table[index]);
    Elf64_Sym symbol = {};
    symbol.st_name = strings.size();
    symbol.st_info = ELF64_ST_INFO(STB_GLOBAL, STT_FUNC);
    symbol.st_shndx = size == 0 ? SHN_UNDEF : 1;
    symbol.st_value = offset;
    symbol.st_size = size;
    strings.append(name, std::strlen(name) + 1);
    symbols.push_back(symbol);
}

static bool Write_Object(const char *path, const std::vector<Function> &functions,
                         const Object_Code &code)
{
    enum { Text = 1, Symbols, Strings, Section_Names, Relocations, Section_Count };
    static const char section_names[] = "\0.text\0.symtab\0.strtab\0.shstrtab\0.rela.text";
    const bool has_calls = !code.calls.empty();
    const size_t section_count = has_calls ? size_t(Section_Count) : size_t(Relocations);
    std::string strings(1, '\0');
    std::vector<Elf64_Sym> symbols(1);
    std::vector<ST_IDX> symbol_indices(1);
    for (const Function &function : functions) {
        Add_Function_Symbol(function.symbol, function.offset, function.size, strings, symbols);
        symbol_indices.push_back(function.symbol);
    }

    std::vector<Elf64_Rela> relocations;
    for (const Direct_Call &call : code.calls) {
        size_t index = 1;
        while (index < symbol_indices.size() && symbol_indices[index] != call.target)
            ++index;
        if (index == symbol_indices.size()) {
            Add_Function_Symbol(call.target, 0, 0, strings, symbols);
            symbol_indices.push_back(call.target);
        }
        relocations.push_back({call.offset,
            ELF64_R_INFO(static_cast<Elf64_Xword>(index), R_IA_64_PCREL21B), 0});
    }

    const size_t code_bytes = code.bundles.size() * sizeof(ISA_BUNDLE);
    const size_t symbol_bytes = symbols.size() * sizeof(Elf64_Sym);
    const size_t names_bytes = has_calls ? sizeof(section_names) : sizeof(section_names) - sizeof(".rela.text");
    Elf64_Shdr sections[Section_Count] = {};
    sections[Text] = {1, SHT_PROGBITS, SHF_ALLOC | SHF_EXECINSTR, 0,
                      sizeof(Elf64_Ehdr), code_bytes, 0, 0, 16, 0};
    sections[Symbols] = {7, SHT_SYMTAB, 0, 0, sizeof(Elf64_Ehdr) + code_bytes,
                         symbol_bytes, Strings, 1, 8, sizeof(Elf64_Sym)};
    sections[Strings] = {15, SHT_STRTAB, 0, 0,
                         sections[Symbols].sh_offset + symbol_bytes,
                         strings.size(), 0, 0, 1, 0};
    sections[Section_Names] = {23, SHT_STRTAB, 0, 0,
                               sections[Strings].sh_offset + strings.size(),
                               names_bytes, 0, 0, 1, 0};
    const size_t names_end = sections[Section_Names].sh_offset + names_bytes;
    const size_t padding = (8 - names_end % 8) % 8;
    const size_t relocation_bytes = relocations.size() * sizeof(Elf64_Rela);
    const Elf64_Xword info_link = 0x40;  // SHF_INFO_LINK
    if (has_calls) {
        sections[Relocations] = {33, SHT_RELA, info_link, 0, names_end + padding,
                                 relocation_bytes, Symbols, Text, 8, sizeof(Elf64_Rela)};
    }

    Elf64_Ehdr header = {};
    std::memcpy(header.e_ident, ELFMAG, SELFMAG);
    header.e_ident[EI_CLASS] = ELFCLASS64;
    header.e_ident[EI_DATA] = ELFDATA2LSB;
    header.e_ident[EI_VERSION] = EV_CURRENT;
    header.e_type = ET_REL;
    header.e_machine = Get_Elf_Target_Machine();
    header.e_version = EV_CURRENT;
    header.e_flags = Config_ELF_From_Target(TRUE, FALSE, Target_ISA);
    header.e_ehsize = sizeof(header);
    header.e_shentsize = sizeof(Elf64_Shdr);
    header.e_shnum = section_count;
    header.e_shstrndx = Section_Names;
    header.e_shoff = names_end + padding + relocation_bytes;

    const char zeros[8] = {};

    std::string temporary = std::string(path) + ".XXXXXX";
    const int fd = mkstemp(&temporary[0]);
    if (fd < 0)
        return false;
    FILE *file = fdopen(fd, "wb");
    if (!file) {
        close(fd);
        std::remove(temporary.c_str());
        return false;
    }
    const bool written =
        std::fwrite(&header, sizeof(header), 1, file) == 1 &&
        std::fwrite(code.bundles.data(), 1, code_bytes, file) == code_bytes &&
        std::fwrite(symbols.data(), 1, symbol_bytes, file) == symbol_bytes &&
        std::fwrite(strings.data(), 1, strings.size(), file) == strings.size() &&
        std::fwrite(section_names, 1, names_bytes, file) == names_bytes &&
        std::fwrite(zeros, 1, padding, file) == padding &&
        (!has_calls || std::fwrite(relocations.data(), 1, relocation_bytes, file) == relocation_bytes) &&
        std::fwrite(sections, sizeof(Elf64_Shdr), section_count, file) == section_count;
    const bool closed = std::fclose(file) == 0;
    if (written && closed && std::rename(temporary.c_str(), path) == 0)
        return true;
    std::remove(temporary.c_str());
    return false;
}

static int Unsupported()
{
    std::fprintf(stderr,
        "ia64-leaf-be: unsupported WHIRL; expected externally visible long functions "
        "returning a parameter, a sum or difference, or a direct call with long parameters\n");
    return RC_USER_ERROR;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        std::fprintf(stderr, "Usage: ia64-leaf-be input.B output.o\n");
        return RC_USER_ERROR;
    }
    if (!HOST_IS_LITTLE_ENDIAN) {
        std::fprintf(stderr, "ia64-leaf-be requires a little-endian host\n");
        return RC_USER_ERROR;
    }

    MEM_Initialize();
    Set_Error_Tables(PHASES_NAME, ERRLIST_NAME);
    Init_Error_Handler(10);
    Set_Error_Line(ERROR_LINE_UNKNOWN);
    Configure_Target();
    Init_Targ_Sim();

    Open_Input_Info(argv[1]);
    Initialize_Symbol_Tables(FALSE);
    New_Scope(GLOBAL_SYMTAB, Malloc_Mem_Pool, FALSE);
    PU_Info *pu = Read_Global_Info(NULL);
    Initialize_Special_Global_Symbols();
    if (!pu)
        return Unsupported();

    for (UINT i = 1; i < ST_Table_Size(GLOBAL_SYMTAB); ++i) {
        const ST *symbol = &St_Table(GLOBAL_SYMTAB, i);
        if (ST_class(symbol) == CLASS_VAR && ST_sclass(symbol) != SCLASS_EXTERN)
            return Unsupported();
    }

    Object_Code code;
    std::vector<Function> functions;
    for (; pu != NULL; pu = PU_Info_next(pu)) {
        const ST *function = &St_Table[PU_Info_proc_sym(pu)];
        if (PU_Info_child(pu) || ST_sclass(function) != SCLASS_TEXT ||
            ST_export(function) != EXPORT_PREEMPTIBLE || ST_is_weak_symbol(function) ||
            ST_has_named_section(function) || PU_in_elf_section(ST_pu(function)))
            return Unsupported();

        MEM_POOL_Push(MEM_pu_nz_pool_ptr);
        MEM_POOL_Push(MEM_pu_pool_ptr);
        Read_Local_Info(MEM_pu_nz_pool_ptr, pu);
        const size_t offset = code.bundles.size() * sizeof(ISA_BUNDLE);
        const bool selected = Select_Function(PU_Info_tree_ptr(pu), ST_pu_type(function), code);
        Free_Local_Info(pu);
        MEM_POOL_Pop(MEM_pu_pool_ptr);
        MEM_POOL_Pop(MEM_pu_nz_pool_ptr);
        if (!selected)
            return Unsupported();
        functions.push_back({ST_st_idx(function), offset,
                             code.bundles.size() * sizeof(ISA_BUNDLE) - offset});
    }

    // An alias or other code symbol without a body cannot be emitted here.
    for (UINT i = 1; i < ST_Table_Size(GLOBAL_SYMTAB); ++i) {
        const ST *symbol = &St_Table(GLOBAL_SYMTAB, i);
        if (ST_class(symbol) == CLASS_FUNC && ST_sclass(symbol) == SCLASS_TEXT) {
            bool defined = false;
            for (const Function &function : functions)
                defined |= function.symbol == ST_st_idx(symbol);
            if (!defined)
                return Unsupported();
        }
    }

    if (!Write_Object(argv[2], functions, code)) {
        std::fprintf(stderr, "ia64-leaf-be: could not write %s\n", argv[2]);
        return RC_SYSTEM_ERROR;
    }
    Free_Input_Info();
    return 0;
}
