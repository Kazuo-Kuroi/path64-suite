#undef NDEBUG
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>

#include "defs.h"
#include "errors.h"
#include "stab.h"
#include "elf_defines.h"
#include <sys/elf_whirl.h>
#include "c_int_model.h"
#include "config.h"
#include "config_asm.h"
#include "config_debug.h"
#include "config_elf_targ.h"
#include "config_targ_opt.cxx"
#include "erglob.h"
#include "targ_sim.h"
#include "ti_init.h"
#include "ti_latency.h"

extern void Initialize_Targ_Info(void);
char* Targ_Path;

// Supply the compiler globals and allocation hooks used by the layout model.
BOOL WHIRL_Mtype_A_On = TRUE;
bool Target_Is_Little_Endian = false;
BOOL Gen_PIC_Calls;
BOOL GP_Is_Preserved;
BOOL Gen_PIC_Call_Shared;
BOOL Indexed_Loads_Allowed;
BOOL Kernel_Code;
BOOL Zeroinit_in_bss;
BOOL Align_Object;
INT32 Aggregate_Alignment;
INT32 OPT_unroll_times;
BOOL OPT_unroll_times_overridden;
static DEBUG_FLAGS debug_flags;
DEBUG_FLAGS* Current_DEBUG = &debug_flags;
static INT target_errors;

void ErrMsg(INT error, ...)
{
    assert(error == EC_Inv_TARG || error == EC_Inv_FPRs);
    ++target_errors;
}

TY_TAB Ty_tab;
TYPE_TABLE Ty_Table;
FLD_TAB Fld_Table;
TYLIST_TAB Tylist_Table;
TY_IDX MTYPE_TO_TY_array[MTYPE_LAST + 1];

void Abort_Compiler_Location(const char* file, INT line)
{
    std::fprintf(stderr, "%s:%d: ", file, line);
}

void Fail_FmtAssertion(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    std::vfprintf(stderr, format, args);
    va_end(args);
    std::abort();
}

MEM_PTR MEM_POOL_Alloc_P(MEM_POOL* pool, size_t size, INT, const char*)
{
    assert(pool == Malloc_Mem_Pool);
    void* block = std::malloc(size);
    assert(block);
    return block;
}

void MEM_POOL_FREE(MEM_POOL* pool, MEM_PTR block)
{
    assert(pool == Malloc_Mem_Pool);
    std::free(block);
}

void TY_Verify_Kind_Mtype(TY_KIND kind, mTYPE_ID mtype)
{
    assert(kind == KIND_SCALAR && (mtype == MTYPE_I4 || mtype == MTYPE_F8));
}

static TY_IDX Scalar(TYPE_ID mtype)
{
    TY_IDX idx;
    TY_Init(New_TY(idx), MTYPE_byte_size(mtype), KIND_SCALAR, mtype, 0);
    return idx;
}

static void Check_Target_Config()
{
    Preconfigure_Target();
    assert(Target_Is_Little_Endian);
    assert(!Set_Target_ABI(FALSE, TARGET_ISA_I1));
    assert(!Set_Target_ABI(TRUE, TARGET_ISA_UNDEF));
    assert(Target_ABI == ABI_UNDEF && Target_ISA == TARGET_ISA_UNDEF);

    Configure_Target();
    Initialize_C_Int_Model();
    assert(target_errors == 0);
    assert(Target == TARGET_ITANIUM && Target_ISA == TARGET_ISA_I1);
    assert(Target_ABI == ABI_I64 && Target_Int_Model == TARGET_INT_LP64);
    assert(Target_FPRs == 128 && Spill_Int_Mtype == MTYPE_I8);
    assert(Spill_Float_Mtype == MTYPE_F16 && Boolean_type == MTYPE_I4);
    assert(Char_Type_Is_Signed && !Use_32_Bit_Pointers && Pointer_Size == 8);
    assert(Pointer_Mtype == MTYPE_A8 && Pointer_Mtype2 == MTYPE_U8);
    assert(Comparison_Result_Size == 4 && Comparison_Result_Mtype == MTYPE_I4);

    char abi[] = "i64";
    char isa_name[] = "intel1";
    char processor[] = "Itanium";
    ABI_Name = abi;
    ISA_Name = isa_name;
    Processor_Name = processor;
    Configure_Target();
    assert(target_errors == 0);

    char abi32[] = "i32";
    char invalid_isa[] = "unknown";
    char unsupported_processor[] = "itanium2";
    ABI_Name = abi32;
    ISA_Name = invalid_isa;
    Processor_Name = unsupported_processor;
    Target_FPRs = 32;
    Configure_Target();
    assert(target_errors == 4);
    assert(Target_ABI == ABI_I64 && Target == TARGET_ITANIUM);
    assert(Target_FPRs == 128);

    WHIRL_Mtype_A_On = FALSE;
    IPA_Configure_Target();
    assert(Pointer_Mtype == MTYPE_U8 && Pointer_type == MTYPE_U8);
    WHIRL_Mtype_A_On = TRUE;
    IPA_Configure_Target();
    assert(Pointer_Mtype == MTYPE_A8);

    assert(Get_Elf_Target_Machine() == EM_IA_64);
    const Elf32_Word flags = Config_ELF_From_Target(TRUE, FALSE, Target_ISA);
    assert(flags == 0x10);
    BOOL is_64bit;
    INT isa;
    Config_Target_From_ELF(flags, &is_64bit, &isa);
    assert(is_64bit && Set_Target_ABI(is_64bit, isa));
    Config_Target_From_ELF(0, &is_64bit, &isa);
    assert(!is_64bit && !Set_Target_ABI(is_64bit, isa));
}

int main(int argc, char** argv)
{
    assert(argc == 2);
    Targ_Path = argv[1];
    Check_Target_Config();
    assert(Is_Caller_Save_GP);
    Initialize_Targ_Info();
    assert(ABI_PROPERTIES_ABI_Value == ABI_PROPERTIES_ABI_i64);
    assert(ISA_SUBSET_Value == ISA_SUBSET_intel1);
    assert(PROCESSOR_Value == PROCESSOR_itanium);
    assert(TI_LATENCY_Result_Available_Cycle(TOP_add, 0) == 1);
    Scalar(MTYPE_I4); /* Reserve the null type index. */
    const TY_IDX integer = Scalar(MTYPE_I4);
    const TY_IDX real = Scalar(MTYPE_F8);
    assert(RETURN_INFO_preg(Get_Return_Info(integer, No_Simulated), 0) == 8);
    assert(RETURN_INFO_preg(Get_Return_Info(real, No_Simulated), 0) == 136);

    Setup_Input_Parameter_Locations(integer);
    for (int slot = 0; slot < 9; ++slot) {
        PLOC loc = Get_Input_Parameter_Location(integer);
        assert(PLOC_offset(loc) == slot * 8);
        assert(PLOC_size(loc) == 4);
        assert(PLOC_reg(loc) == (slot < 8 ? 32 + slot : 0));
    }
    Setup_Output_Parameter_Locations(integer);
    assert(PLOC_reg(Get_Output_Parameter_Location(integer)) == 127);
    assert(PLOC_reg(Get_Output_Parameter_Location(real)) == 136);
    assert(PLOC_reg(Get_Output_Parameter_Location(integer)) == 125);
    assert(Is_Formal_Preg(32) && Is_Formal_Preg(39) && !Is_Formal_Preg(40));
    assert(Is_Formal_Preg(136) && Is_Formal_Preg(143) && !Is_Formal_Preg(144));
}
