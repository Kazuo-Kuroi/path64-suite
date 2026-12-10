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

struct Caller_Frame {
    INT pfs_register;
    INT return_register;
    size_t pfs_slot;
    size_t return_slot;
    size_t stack_slot;
    size_t prologue_slots;
    size_t restore_slot;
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
                        TY_IDX return_type, Object_Code &code, Caller_Frame &frame)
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
    const size_t first_bundle = code.bundles.size();
    frame.pfs_register = saved_pfs;
    frame.return_register = saved_b0;
    frame.pfs_slot = 0;
    if (!Emit_Bundle(code, {TOP_alloc, {saved_pfs}, {inputs, locals, outputs, 0}},
                     Nop_I, Nop_I))
        return false;
    frame.return_slot = (code.bundles.size() - first_bundle) * ISA_MAX_SLOTS + 1;
    if (!Emit_Integer(code, {TOP_mov_f_br, {saved_b0}, {0, Return_Address}}) ||
        !Emit_Integer(code, {TOP_adds, {saved_gp}, {0, 0, Global_Pointer}}))
        return false;
    frame.stack_slot = (code.bundles.size() - first_bundle) * ISA_MAX_SLOTS + 1;
    if (!Emit_Integer(code, {TOP_adds, {Stack_Pointer}, {0, -Call_Scratch_Size, Stack_Pointer}}))
        return false;
    frame.prologue_slots = (code.bundles.size() - first_bundle) * ISA_MAX_SLOTS;

    for (INT i = 0; i < outputs; ++i) {
        if (!Emit_Integer(code, {TOP_adds, {destinations[i]}, {0, 0, sources[i]}}))
            return false;
    }

    // IA-64 relocations encode the instruction slot in the low offset bits.
    const size_t call_offset = code.bundles.size() * sizeof(ISA_BUNDLE) + 2;
    if (!Emit_Bundle(code, Nop_M, Nop_I, Branch(TOP_br_call)))
        return false;
    code.calls.push_back({ST_st_idx(callee), call_offset});

    if (!Emit_Integer(code, {TOP_adds, {Global_Pointer}, {0, 0, saved_gp}}) ||
        !Emit_Integer(code, {TOP_mov_t_br, {Return_Address}, {0, saved_b0}}) ||
        !Emit_Integer(code, {TOP_mov_t_ar_r_i, {Previous_Function_State}, {0, saved_pfs}}))
        return false;
    frame.restore_slot = (code.bundles.size() - first_bundle) * ISA_MAX_SLOTS + 1;
    return Emit_Integer(code, {TOP_adds, {Stack_Pointer}, {0, Call_Scratch_Size, Stack_Pointer}}) &&
           Emit_Bundle(code, Nop_M, Nop_I, Branch(TOP_br_ret));
}

static bool Select_Function(WN *entry, TY_IDX function_type, Object_Code &code,
                            Caller_Frame &frame)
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
        return Select_Call(value, entry, registers, return_type, code, frame);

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
    Caller_Frame frame;
};

enum Object_Section {
    Text = 1, Symbols, Strings, Section_Names, Call_Relocations,
    Unwind_Info, Unwind_Table, Unwind_Relocations, Section_Count
};

static void Append_Uleb128(std::vector<unsigned char> &bytes, size_t value)
{
    do {
        const unsigned char low = value & 0x7f;
        value >>= 7;
        bytes.push_back(low | (value ? 0x80 : 0));
    } while (value);
}

static void Append_Unwind_Region(std::vector<unsigned char> &bytes, bool body, size_t slots)
{
    if (slots <= 31) {
        bytes.push_back((body ? 0x20 : 0) | slots); // R1
    } else {
        bytes.push_back(body ? 0x61 : 0x60); // R3
        Append_Uleb128(bytes, slots);
    }
}

static void Append_Unwind_Info(std::vector<unsigned char> &bytes, const Function &function)
{
    const Caller_Frame &frame = function.frame;
    const size_t slots = function.size / sizeof(ISA_BUNDLE) * ISA_MAX_SLOTS;
    const size_t first = bytes.size();
    bytes.resize(first + sizeof(Elf64_Xword));
    Append_Unwind_Region(bytes, false, frame.prologue_slots);
    bytes.push_back(0xe6); // P7: pfs_when
    Append_Uleb128(bytes, frame.pfs_slot);
    bytes.push_back(0xb1); // P3: pfs_gr
    bytes.push_back(frame.pfs_register);
    bytes.push_back(0xe4); // P7: rp_when
    Append_Uleb128(bytes, frame.return_slot);
    bytes.push_back(0xb0); // P3: rp_gr
    bytes.push_back(0x80 | frame.return_register);
    bytes.push_back(0xe0); // P7: mem_stack_f (size is in 16-byte units)
    Append_Uleb128(bytes, frame.stack_slot);
    Append_Uleb128(bytes, Call_Scratch_Size / 16);
    Append_Unwind_Region(bytes, true, slots - frame.prologue_slots);
    bytes.push_back(0xc0); // B2: epilogue, with no additional prologue to pop
    Append_Uleb128(bytes, slots - 1 - frame.restore_slot);

    // The header contains version 1 and the descriptor length in 8-byte words.
    bytes.resize((bytes.size() + 7) & ~size_t(7), 0);
    const Elf64_Xword header = (Elf64_Xword(1) << 48) |
        ((bytes.size() - first) / sizeof(Elf64_Xword) - 1);
    std::memcpy(bytes.data() + first, &header, sizeof(header));
}


static void Add_Function_Symbol(ST_IDX index, size_t offset, size_t size,
                                std::string &strings, std::vector<Elf64_Sym> &symbols)
{
    const char *name = ST_name(&St_Table[index]);
    Elf64_Sym symbol = {};
    symbol.st_name = strings.size();
    symbol.st_info = ELF64_ST_INFO(STB_GLOBAL, STT_FUNC);
    symbol.st_shndx = size == 0 ? SHN_UNDEF : Text;
    symbol.st_value = offset;
    symbol.st_size = size;
    strings.append(name, std::strlen(name) + 1);
    symbols.push_back(symbol);
}

static bool Write_Object(const char *path, const std::vector<Function> &functions,
                         const Object_Code &code)
{
    const bool has_calls = !code.calls.empty();
    const size_t section_count = has_calls ? size_t(Section_Count) : size_t(Call_Relocations);
    std::string strings(1, '\0');
    std::vector<Elf64_Sym> symbols(1);
    std::vector<unsigned char> unwind_info;
    std::vector<Elf64_Xword> unwind_table;
    std::vector<Elf64_Rela> unwind_relocations;
    if (has_calls) {
        Elf64_Sym section_symbol = {};
        section_symbol.st_info = ELF64_ST_INFO(STB_LOCAL, STT_SECTION);
        section_symbol.st_shndx = Text;
        const Elf64_Xword text_symbol = symbols.size();
        symbols.push_back(section_symbol);
        section_symbol.st_shndx = Unwind_Info;
        const Elf64_Xword unwind_symbol = symbols.size();
        symbols.push_back(section_symbol);
        for (const Function &function : functions) {
            if (!function.frame.prologue_slots)
                continue;
            const size_t table_offset = unwind_table.size() * sizeof(Elf64_Xword);
            const auto text_reloc = ELF64_R_INFO(text_symbol, R_IA_64_SEGREL64LSB);
            unwind_relocations.push_back({table_offset, text_reloc, Elf64_Sxword(function.offset)});
            unwind_relocations.push_back({table_offset + 8, text_reloc,
                                          Elf64_Sxword(function.offset + function.size)});
            unwind_relocations.push_back({table_offset + 16,
                ELF64_R_INFO(unwind_symbol, R_IA_64_SEGREL64LSB), Elf64_Sxword(unwind_info.size())});
            unwind_table.resize(unwind_table.size() + 3);
            Append_Unwind_Info(unwind_info, function);
        }
    }
    const size_t first_global = symbols.size();
    std::vector<ST_IDX> symbol_indices(first_global);
    for (const Function &function : functions) {
        Add_Function_Symbol(function.symbol, function.offset, function.size, strings, symbols);
        symbol_indices.push_back(function.symbol);
    }

    std::vector<Elf64_Rela> relocations;
    for (const Direct_Call &call : code.calls) {
        size_t index = first_global;
        while (index < symbol_indices.size() && symbol_indices[index] != call.target)
            ++index;
        if (index == symbol_indices.size()) {
            Add_Function_Symbol(call.target, 0, 0, strings, symbols);
            symbol_indices.push_back(call.target);
        }
        relocations.push_back({call.offset,
            ELF64_R_INFO(static_cast<Elf64_Xword>(index), R_IA_64_PCREL21B), 0});
    }

    struct Section_Data {
        const char *name;
        const void *data;
        size_t size;
        Elf64_Word type;
        Elf64_Xword flags;
        size_t alignment;
        Elf64_Word link;
        Elf64_Word info;
        size_t entry_size;
    };
    const Elf64_Xword info_link = 0x40;  // SHF_INFO_LINK
    const Elf64_Xword link_order = 0x80; // SHF_LINK_ORDER
    const Elf64_Word ia64_unwind = 0x70000001; // SHT_IA_64_UNWIND
    std::string section_names(1, '\0');
    const Section_Data contents[] = {
        {},
        {".text", code.bundles.data(), code.bundles.size() * sizeof(ISA_BUNDLE),
         SHT_PROGBITS, SHF_ALLOC | SHF_EXECINSTR, 16, 0, 0, 0},
        {".symtab", symbols.data(), symbols.size() * sizeof(Elf64_Sym),
         SHT_SYMTAB, 0, 8, Strings, Elf64_Word(first_global), sizeof(Elf64_Sym)},
        {".strtab", strings.data(), strings.size(), SHT_STRTAB, 0, 1, 0, 0, 0},
        {".shstrtab", nullptr, 0, SHT_STRTAB, 0, 1, 0, 0, 0},
        {".rela.text", relocations.data(), relocations.size() * sizeof(Elf64_Rela),
         SHT_RELA, info_link, 8, Symbols, Text, sizeof(Elf64_Rela)},
        {".IA_64.unwind_info", unwind_info.data(), unwind_info.size(),
         SHT_PROGBITS, SHF_ALLOC, 8, 0, 0, 0},
        {".IA_64.unwind", unwind_table.data(), unwind_table.size() * sizeof(Elf64_Xword),
         ia64_unwind, SHF_ALLOC | link_order, 8, Text, Text, 0},
        {".rela.IA_64.unwind", unwind_relocations.data(), unwind_relocations.size() * sizeof(Elf64_Rela),
         SHT_RELA, info_link, 8, Symbols, Unwind_Table, sizeof(Elf64_Rela)}
    };

    Elf64_Shdr sections[Section_Count] = {};
    for (size_t i = 1; i < section_count; ++i) {
        sections[i].sh_name = section_names.size();
        section_names.append(contents[i].name, std::strlen(contents[i].name) + 1);
    }
    size_t position = sizeof(Elf64_Ehdr);
    for (size_t i = 1; i < section_count; ++i) {
        const Section_Data &data = contents[i];
        position = (position + data.alignment - 1) & ~(data.alignment - 1);
        const size_t size = i == Section_Names ? section_names.size() : data.size;
        sections[i] = {sections[i].sh_name, data.type, data.flags, 0, position, size,
                       data.link, data.info, data.alignment, data.entry_size};
        position += size;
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
    header.e_shoff = (position + 7) & ~size_t(7);

    const char zeros[16] = {};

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
    bool written = std::fwrite(&header, sizeof(header), 1, file) == 1;
    position = sizeof(header);
    for (size_t i = 1; written && i < section_count; ++i) {
        const Elf64_Shdr &section = sections[i];
        const size_t padding = section.sh_offset - position;
        const void *data = i == Section_Names ? section_names.data() : contents[i].data;
        written = std::fwrite(zeros, 1, padding, file) == padding &&
                  std::fwrite(data, 1, section.sh_size, file) == section.sh_size;
        position = section.sh_offset + section.sh_size;
    }
    const size_t padding = header.e_shoff - position;
    written = written && std::fwrite(zeros, 1, padding, file) == padding &&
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
        Caller_Frame frame = {};
        const bool selected = Select_Function(PU_Info_tree_ptr(pu), ST_pu_type(function), code, frame);
        Free_Local_Info(pu);
        MEM_POOL_Pop(MEM_pu_pool_ptr);
        MEM_POOL_Pop(MEM_pu_nz_pool_ptr);
        if (!selected)
            return Unsupported();
        functions.push_back({ST_st_idx(function), offset,
                             code.bundles.size() * sizeof(ISA_BUNDLE) - offset, frame});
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
