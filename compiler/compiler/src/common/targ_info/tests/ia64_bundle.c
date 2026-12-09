/* Keep verification active in all build configurations. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ti_asm.h"
#include "targ_isa_operands.h"
#include "targ_abi_properties.h"

char *Src_File_Name = "ia64-bundle-roundtrip";
char *Orig_Src_File_Name;

int main(void)
{
    ISA_BUNDLE bundle = {0};
    ISA_PACK_INST words[2] = {0};
    INT64 input[ISA_OPERAND_max_operands] = {0, 17, 33};
    INT64 output[ISA_OPERAND_max_results] = {8};
    INT64 operands[ISA_OPERAND_max_operands];
    INT64 results[ISA_OPERAND_max_results];
    char assembly[256];

    ISA_SUBSET_Value = ISA_SUBSET_intel1;
    ABI_PROPERTIES_ABI_Value = ABI_PROPERTIES_ABI_i64;
    ABI_PROPERTIES_Initialize();

    assert(TI_ASM_Pack_Inst(TOP_add, output, input, words) == 1);
    TI_ASM_Set_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 1, words[0]);
    words[0] = TI_ASM_Get_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 1);
    assert(TI_ASM_Unpack_Inst(words, ISA_EXEC_I_Unit, results, operands, FALSE) == TOP_add);
    assert(results[0] == output[0] && operands[0] == input[0] &&
           operands[1] == input[1] && operands[2] == input[2]);
    assert(TI_ASM_DisAsm_Inst(TOP_add, results, operands, 0, 0, assembly) > 0);
    assert(strstr(assembly, "add r8=r17,r33") != NULL);

    TI_ASM_Set_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_template, 0);
    input[1] = -1234;
    assert(TI_ASM_Pack_Inst(TOP_adds, output, input, words) == 1);
    TI_ASM_Set_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 1, words[0]);
    TI_ASM_Set_Bundle_Reloc_Value(&bundle, 1, (UINT64)-8192);
    assert(TI_ASM_Get_Bundle_Reloc_Value(&bundle, 1) == (UINT64)-8192);
    words[0] = TI_ASM_Get_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 1);
    assert(TI_ASM_Unpack_Inst(words, ISA_EXEC_I_Unit, results, operands, FALSE) == TOP_adds);
    assert(operands[1] == -8192);

    input[1] = 0x123456789abcdef0LL;
    assert(TI_ASM_Pack_Inst(TOP_movl, output, input, words) == 2);
    TI_ASM_Set_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_template, 4);
    TI_ASM_Set_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 1, words[0]);
    TI_ASM_Set_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 2, words[1]);
    assert(TI_ASM_Get_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_template) == 4);
    input[1] = 0x7155aabb1234cdefLL;
    TI_ASM_Set_Bundle_Reloc_Value(&bundle, 1, input[1]);
    assert(TI_ASM_Get_Bundle_Reloc_Value(&bundle, 1) == (UINT64)input[1]);
    words[0] = TI_ASM_Get_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 1);
    words[1] = TI_ASM_Get_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 2);
    assert(TI_ASM_Unpack_Inst(words, ISA_EXEC_L_Unit, results, operands, FALSE) == TOP_movl);
    assert(results[0] == output[0] && operands[0] == input[0] && operands[1] == input[1]);
}
