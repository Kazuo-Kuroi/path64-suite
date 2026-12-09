#undef NDEBUG
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>

#include "defs.h"
#include "errors.h"
#include "stab.h"
#include "config_targ.h"
#include "targ_sim.h"

// Supply the compiler globals and allocation hooks used by the layout model.
TARGET_ABI Target_ABI = ABI_I64;
CLASS_INDEX Pointer_Mtype = MTYPE_A8;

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

int main()
{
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
