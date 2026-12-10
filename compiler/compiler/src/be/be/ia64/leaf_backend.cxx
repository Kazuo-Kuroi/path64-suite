/* Standalone Linux IA-64 code generation for scalar leaf functions.
 * Distributed under the GNU General Public License, version 2 or later.
 */
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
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

static BOOL Select_Bundle(WN *entry, TY_IDX function_type, ISA_BUNDLE *bundle)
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
    TOP operation;
    INT64 operands[ISA_OPERAND_max_operands] = {0};  // Unpredicated (p0).
    if (WN_opcode(value) == OPC_I8ADD || WN_opcode(value) == OPC_I8SUB) {
        operation = WN_opcode(value) == OPC_I8ADD ? TOP_add : TOP_sub;
        operands[1] = Formal_Register(WN_kid0(value), entry, registers);
        operands[2] = Formal_Register(WN_kid1(value), entry, registers);
        if (operands[1] < 0 || operands[2] < 0)
            return FALSE;
    } else {
        // adds r8=0,inN implements an integer register copy.
        operation = TOP_adds;
        operands[2] = Formal_Register(value, entry, registers);
        if (operands[2] < 0)
            return FALSE;
    }

    const RETURN_INFO returns = Get_Return_Info(return_type, No_Simulated);
    const INT64 result[ISA_OPERAND_max_results] = {RETURN_INFO_preg(returns, 0)};
    const INT64 nop[ISA_OPERAND_max_operands] = {0};
    const INT64 branch[ISA_OPERAND_max_operands] = {
        0, ISA_ECV_Intval(ECV_bwh_sptk), ISA_ECV_Intval(ECV_ph_many),
        ISA_ECV_Intval(ECV_dh_clr), 0 // b0 is the return address.
    };
    ISA_PACK_INST slots[ISA_MAX_SLOTS];
    if (TI_ASM_Pack_Inst(TOP_nop_m, result, nop, &slots[0]) != 1 ||
        TI_ASM_Pack_Inst(operation, result, operands, &slots[1]) != 1 ||
        TI_ASM_Pack_Inst(TOP_br_ret, result, branch, &slots[2]) != 1)
        return FALSE;

    const UINT64 units =
        ((UINT64)ISA_EXEC_Unit_Prop(TOP_nop_m) << (2 * ISA_TAG_SHIFT)) |
        ((UINT64)ISA_EXEC_Unit_Prop(operation) << ISA_TAG_SHIFT) |
        ISA_EXEC_Unit_Prop(TOP_br_ret);
    return TI_ASM_Pack_Bundle(units, 1, slots, bundle) != TI_RC_ERROR;
}

static bool Write_Object(const char *path, const char *name,
                         const ISA_BUNDLE &bundle)
{
    enum { Text = 1, Symbols, Strings, Section_Names, Section_Count };
    static const char section_names[] = "\0.text\0.symtab\0.strtab\0.shstrtab";
    const size_t name_bytes = std::strlen(name) + 1;

    Elf64_Shdr sections[Section_Count] = {};
    sections[Text] = {1, SHT_PROGBITS, SHF_ALLOC | SHF_EXECINSTR, 0,
                      sizeof(Elf64_Ehdr), sizeof(bundle), 0, 0, 16, 0};
    sections[Symbols] = {7, SHT_SYMTAB, 0, 0,
                         sizeof(Elf64_Ehdr) + sizeof(bundle),
                         2 * sizeof(Elf64_Sym), Strings, 1, 8, sizeof(Elf64_Sym)};
    sections[Strings] = {15, SHT_STRTAB, 0, 0,
                         sections[Symbols].sh_offset + sections[Symbols].sh_size,
                         name_bytes + 1, 0, 0, 1, 0};
    sections[Section_Names] = {23, SHT_STRTAB, 0, 0,
                               sections[Strings].sh_offset + sections[Strings].sh_size,
                               sizeof(section_names), 0, 0, 1, 0};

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
    header.e_shnum = Section_Count;
    header.e_shstrndx = Section_Names;
    const size_t names_end = sections[Section_Names].sh_offset + sizeof(section_names);
    const size_t padding = (8 - names_end % 8) % 8;
    header.e_shoff = names_end + padding;

    Elf64_Sym symbols[2] = {};
    symbols[1].st_name = 1;
    symbols[1].st_info = ELF64_ST_INFO(STB_GLOBAL, STT_FUNC);
    symbols[1].st_shndx = Text;
    symbols[1].st_size = sizeof(bundle);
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
        std::fwrite(&bundle, sizeof(bundle), 1, file) == 1 &&
        std::fwrite(symbols, sizeof(symbols), 1, file) == 1 &&
        std::fputc(0, file) != EOF &&
        std::fwrite(name, name_bytes, 1, file) == 1 &&
        std::fwrite(section_names, sizeof(section_names), 1, file) == 1 &&
        std::fwrite(zeros, 1, padding, file) == padding &&
        std::fwrite(sections, sizeof(sections), 1, file) == 1;
    const bool closed = std::fclose(file) == 0;
    if (written && closed && std::rename(temporary.c_str(), path) == 0)
        return true;
    std::remove(temporary.c_str());
    return false;
}

static int Unsupported()
{
    std::fprintf(stderr,
        "ia64-leaf-be: expected one externally visible long function "
        "returning a long parameter or the sum or difference of two long parameters\n");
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
    if (!pu || PU_Info_next(pu) || PU_Info_child(pu))
        return Unsupported();

    const ST *function = &St_Table[PU_Info_proc_sym(pu)];
    if (ST_sclass(function) != SCLASS_TEXT ||
        ST_export(function) != EXPORT_PREEMPTIBLE || ST_is_weak_symbol(function) ||
        ST_has_named_section(function) || PU_in_elf_section(ST_pu(function)))
        return Unsupported();

    for (UINT i = 1; i < ST_Table_Size(GLOBAL_SYMTAB); ++i) {
        const ST *symbol = &St_Table(GLOBAL_SYMTAB, i);
        if (symbol != function && (ST_class(symbol) == CLASS_FUNC ||
                                   ST_class(symbol) == CLASS_VAR) &&
            ST_sclass(symbol) != SCLASS_EXTERN)
            return Unsupported();
    }

    Read_Local_Info(MEM_pu_nz_pool_ptr, pu);
    ISA_BUNDLE bundle;
    if (!Select_Bundle(PU_Info_tree_ptr(pu), ST_pu_type(function), &bundle))
        return Unsupported();

    if (!Write_Object(argv[2], ST_name(function), bundle)) {
        std::fprintf(stderr, "ia64-leaf-be: could not write %s\n", argv[2]);
        return RC_SYSTEM_ERROR;
    }
    Free_Input_Info();
    return 0;
}
