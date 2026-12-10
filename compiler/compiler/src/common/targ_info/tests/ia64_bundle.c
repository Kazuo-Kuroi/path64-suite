/* Keep verification active in all build configurations. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ti_asm.h"
#include "ti_errors.h"
#include "targ_isa_operands.h"
#include "targ_abi_properties.h"

char *Src_File_Name = "ia64-bundle-roundtrip";
char *Orig_Src_File_Name;

static UINT64 Slot_Mask(TOP first, TOP second, TOP third)
{
    return ((UINT64)ISA_EXEC_Unit_Prop(first) << (2 * ISA_TAG_SHIFT)) |
           ((UINT64)ISA_EXEC_Unit_Prop(second) << ISA_TAG_SHIFT) |
           ISA_EXEC_Unit_Prop(third);
}

static void Check_Bundle_Templates(void)
{
    const UINT64 mii = Slot_Mask(TOP_nop_m, TOP_add, TOP_nop_i);
    const UINT64 mlx = Slot_Mask(TOP_nop_m, TOP_movl, TOP_movl);

    assert(TI_ASM_Find_Bundle_Template(mii, 0) == 0x00);
    assert(TI_ASM_Find_Bundle_Template(mii, 1) == 0x01);
    assert(TI_ASM_Find_Bundle_Template(mii, 2) == 0x02);
    assert(TI_ASM_Find_Bundle_Template(mii, 3) == 0x03);
    assert(TI_ASM_Find_Bundle_Template(mlx, 0) == 0x04);
    assert(TI_ASM_Find_Bundle_Template(mlx, 1) == 0x05);
    assert(TI_ASM_Find_Bundle_Template(mlx, 2) == ISA_MAX_BUNDLES);
    assert(TI_ASM_Find_Bundle_Template(ISA_EXEC_Slot_Mask(0x06), 0) == ISA_MAX_BUNDLES);
    assert(TI_ASM_Find_Bundle_Template(Slot_Mask(TOP_nop_i, TOP_nop_i, TOP_nop_i),
                                       0) == ISA_MAX_BUNDLES);
}

static void Check_Packed_Bundle(void)
{
    const INT64 no_results[ISA_OPERAND_max_results] = {0};
    const INT64 result[ISA_OPERAND_max_results] = {8};
    const INT64 nop[ISA_OPERAND_max_operands] = {0};
    const INT64 add[ISA_OPERAND_max_operands] = {0, 17, 33};
    const INT64 movl[ISA_OPERAND_max_operands] = {0, 0x123456789abcdef0LL};
    ISA_PACK_INST slots[ISA_MAX_SLOTS];
    ISA_BUNDLE bundle;
    const UINT64 mii = Slot_Mask(TOP_nop_m, TOP_add, TOP_nop_i);
    const UINT64 mlx = Slot_Mask(TOP_nop_m, TOP_movl, TOP_movl);

    assert(TI_ASM_Pack_Inst(TOP_nop_m, no_results, nop, &slots[0]) == 1);
    assert(TI_ASM_Pack_Inst(TOP_add, result, add, &slots[1]) == 1);
    assert(TI_ASM_Pack_Inst(TOP_nop_i, no_results, nop, &slots[2]) == 1);
    memset(&bundle, 0xff, sizeof(bundle));
    assert(TI_ASM_Pack_Bundle(mii, 1, slots, &bundle) == 0x01);
    assert(bundle.word[0] == (1 | (slots[0] << 5) | (slots[1] << 46)));
    assert(bundle.word[1] == ((slots[1] >> 18) | (slots[2] << 23)));

    assert(TI_ASM_Pack_Inst(TOP_movl, result, movl, &slots[1]) == 2);
    assert(TI_ASM_Pack_Bundle(mlx, 1, slots, &bundle) == 0x05);
    assert(TI_ASM_Get_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot) == slots[0]);
    assert(TI_ASM_Get_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 1) == slots[1]);
    assert(TI_ASM_Get_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 2) == slots[2]);

    ISA_PACK_INST encoded[ISA_PACK_MAX_INST_WORDS] = {
        TI_ASM_Get_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 1),
        TI_ASM_Get_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 2)
    };
    INT64 decoded_results[ISA_OPERAND_max_results];
    INT64 decoded_operands[ISA_OPERAND_max_operands];
    assert(TI_ASM_Unpack_Inst(encoded, ISA_EXEC_Unit(0x05, 1),
                            decoded_results, decoded_operands, FALSE) == TOP_movl);
    assert(decoded_results[0] == result[0] && decoded_operands[1] == movl[1]);

    const ISA_BUNDLE original = bundle;
    assert(TI_ASM_Pack_Bundle(mlx, 2, slots, &bundle) == TI_RC_ERROR);
    slots[2] |= (UINT64)1 << 41;
    assert(TI_ASM_Pack_Bundle(mlx, 1, slots, &bundle) == TI_RC_ERROR);
    assert(bundle.word[0] == original.word[0] && bundle.word[1] == original.word[1]);
}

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

    Check_Bundle_Templates();
    Check_Packed_Bundle();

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
    const INT mlx = TI_ASM_Find_Bundle_Template(
        Slot_Mask(TOP_nop_m, TOP_movl, TOP_movl), 1);
    TI_ASM_Set_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_template, mlx);
    TI_ASM_Set_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 1, words[0]);
    TI_ASM_Set_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 2, words[1]);
    assert(TI_ASM_Get_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_template) == 5);
    input[1] = 0x7155aabb1234cdefLL;
    TI_ASM_Set_Bundle_Reloc_Value(&bundle, 1, input[1]);
    assert(TI_ASM_Get_Bundle_Reloc_Value(&bundle, 1) == (UINT64)input[1]);
    words[0] = TI_ASM_Get_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 1);
    words[1] = TI_ASM_Get_Bundle_Comp(&bundle, ISA_BUNDLE_PACK_COMP_slot + 2);
    assert(TI_ASM_Unpack_Inst(words, ISA_EXEC_L_Unit, results, operands, FALSE) == TOP_movl);
    assert(results[0] == output[0] && operands[0] == input[0] && operands[1] == input[1]);
}
