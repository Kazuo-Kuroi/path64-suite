// SPDX-License-Identifier: GPL-2.0-only

#include "c2w_expr.h"
#include "c2w_utils.h"
#include "open64inc.h"
#include <algorithm>

using namespace clang;

namespace wgen {

static void Append_wide_stmt(WN *block, WN *stmt, SRCPOS srcpos) {
  WN_Set_Linenum(stmt, srcpos);
  WN_INSERT_BlockLast(block, stmt);
}

static ST *Save_wide_operand(WN *block, WN *value, TY_IDX ty, SRCPOS srcpos) {
  ST *temp = Gen_Temp_Symbol(ty, ".wide.operand");
  Append_wide_stmt(block, WN_Stid(MTYPE_M, 0, temp, ty, value), srcpos);
  return temp;
}

static WN *Wide_word(ST *source, int offset) {
  return WN_Ldid(MTYPE_U8, offset, source, MTYPE_To_TY(MTYPE_U8));
}

static WN *Build_wide_value(TY_IDX ty, WN *block, WN *low, WN *high, SRCPOS pos) {
  ST *temp = Gen_Temp_Symbol(ty, ".wide.value");
  const TY_IDX word = MTYPE_To_TY(MTYPE_U8);
  Append_wide_stmt(block, WN_Stid(MTYPE_U8, 0, temp, word, low), pos);
  Append_wide_stmt(block, WN_Stid(MTYPE_U8, 8, temp, word, high), pos);
  return WGEN_CreateComma(MTYPE_M, block, WN_Ldid(MTYPE_M, 0, temp, ty));
}

WN *
WhirlExprBuilder::Gen_wide_value(TY_IDX ty, WN *block, WN *low, WN *high) {
  return Build_wide_value(ty, block, low, high, GetSrcPos());
}

static WN *Keep_in_preg(WN *block, TY_IDX type, WN *value, SRCPOS pos) {
  WN *save = WGEN_StidTemp(type, value, ".bitfield");
  Append_wide_stmt(block, save, pos);
  return WN_Ldid(TY_mtype(type), WN_offset(save), WN_st(save), type);
}

static WN *Shift_left(WN *value, unsigned count) {
  return count ? WN_Shl(MTYPE_U8, value, WN_Intconst(MTYPE_I4, count)) : value;
}

static WN *Shift_right(WN *value, unsigned count) {
  return count ? WN_Lshr(MTYPE_U8, value, WN_Intconst(MTYPE_I4, count)) : value;
}

static WN *Mask_low_bits(WN *value, unsigned count) {
  return count == 64 ? value :
    WN_Band(MTYPE_U8, value, WN_Intconst(MTYPE_U8, (UINT64(1) << count) - 1));
}

static WN *Extend_bits(WN *value, unsigned count, bool sign) {
  if (count == 64) return value;
  if (!sign) return Mask_low_bits(value, count);
  return WN_Ashr(MTYPE_I8, Shift_left(value, 64 - count), WN_Intconst(MTYPE_I4, 64 - count));
}

static WN *Bitfield_value(WN *block, FLD_HANDLE field, WN *low, WN *high, SRCPOS pos) {
  const TY_IDX type = FLD_type(field);
  const bool sign = strcmp(TY_name(type), "__int128") == 0;
  const unsigned width = FLD_bsize(field);
  if (width <= 64) {
    low = Extend_bits(low, width, sign);
    if (sign) {
      low = Keep_in_preg(block, MTYPE_To_TY(MTYPE_I8), low, pos);
      high = WN_Ashr(MTYPE_I8, WN_COPY_Tree(low), WN_Intconst(MTYPE_I4, 63));
    } else {
      high = WN_Intconst(MTYPE_U8, 0);
    }
  } else {
    high = Extend_bits(high, width - 64, sign);
  }
  return Build_wide_value(type, block, low, high, pos);
}

WN *Load_wide_bitfield(WN *base, UINT64 offset, FLD_HANDLE field, bool is_volatile) {
  WN *block = WN_CreateBlock();
  TY_IDX byte = MTYPE_To_TY(MTYPE_U1);
  if (is_volatile) Set_TY_is_volatile(byte);
  base = Keep_in_preg(block, Make_Pointer_Type(byte), base, 0);
  WN *words[] = {WN_Intconst(MTYPE_U8, 0), WN_Intconst(MTYPE_U8, 0)};
  const unsigned width = FLD_bsize(field);
  for (unsigned bit = 0; bit < width;) {
    const unsigned position = FLD_bofst(field) + bit;
    const unsigned shift = position % 8;
    const unsigned count = std::min(8 - shift, width - bit);
    WN *read = WN_Iload(MTYPE_U1, offset + position / 8, byte, WN_COPY_Tree(base));
    WN *chunk = Mask_low_bits(Shift_right(WN_Int_Type_Conversion(read, MTYPE_U8), shift), count);
    const bool crosses_word = bit < 64 && bit + count > 64;
    if (crosses_word || is_volatile)
      chunk = Keep_in_preg(block, MTYPE_To_TY(MTYPE_U8), chunk, 0);
    if (crosses_word)
      words[1] = Shift_right(WN_COPY_Tree(chunk), 64 - bit);
    const unsigned word = bit / 64;
    words[word] = WN_Bior(MTYPE_U8, words[word], Shift_left(chunk, bit % 64));
    bit += count;
  }
  return Bitfield_value(block, field, words[0], words[1], 0);
}

WN *Store_wide_bitfield(WN *block, WN *base, UINT64 offset, FLD_HANDLE field,
                        WN *value, bool is_volatile, SRCPOS pos, bool result,
                        unsigned initialized_bytes) {
  TY_IDX byte = MTYPE_To_TY(MTYPE_U1);
  if (is_volatile) Set_TY_is_volatile(byte);
  const TY_IDX byte_ptr = Make_Pointer_Type(byte);
  base = Keep_in_preg(block, byte_ptr, base, pos);
  ST *saved = Save_wide_operand(block, value, FLD_type(field), pos);
  const unsigned width = FLD_bsize(field);
  for (unsigned bit = 0; bit < width;) {
    const unsigned position = FLD_bofst(field) + bit;
    const unsigned byte_index = position / 8;
    const unsigned shift = position % 8;
    const unsigned count = std::min(8 - shift, width - bit);
    WN *chunk = Shift_right(Wide_word(saved, bit / 64 * 8), bit % 64);
    if (bit < 64 && bit + count > 64)
      chunk = WN_Bior(MTYPE_U8, chunk, Shift_left(Wide_word(saved, 8), 64 - bit));
    chunk = Shift_left(Mask_low_bits(chunk, count), shift);

    if (count != 8 && byte_index < initialized_bytes) {
      const UINT64 mask = ((1U << count) - 1) << shift;
      WN *read = WN_Iload(MTYPE_U1, offset + byte_index, byte, WN_COPY_Tree(base));
      WN *neighbours = WN_Band(MTYPE_U8, WN_Int_Type_Conversion(read, MTYPE_U8),
                                WN_Intconst(MTYPE_U8, 255 ^ mask));
      chunk = WN_Bior(MTYPE_U8, neighbours, chunk);
    }
    Append_wide_stmt(block, WN_Istore(MTYPE_U1, offset + byte_index, byte_ptr,
                                      WN_COPY_Tree(base), chunk), pos);
    bit += count;
  }
  return result ? Bitfield_value(block, field, Wide_word(saved, 0), Wide_word(saved, 8), pos)
                : NULL;
}

// Dispatch using predicates saved while selecting the address. Nested
// conditionals only read the selector that belongs to the selected branch.
static void Access_wide_bitfield_choice(WN *block, WN *address, TY_IDX type,
                                       const WideBitFieldChoice &choice, ST *value,
                                       bool load, SRCPOS pos) {
  WN *branches[2];
  for (unsigned i = 0; i < 2; ++i) {
    const WideBitFieldLayout &layout = choice.operands[i];
    WN *branch = branches[i] = WN_CreateBlock();
    if (layout.choice) {
      Access_wide_bitfield_choice(branch, address, type, *layout.choice, value, load, pos);
      continue;
    }
    FLD_HANDLE field(layout.field);
    const bool is_volatile = layout.is_volatile || TY_is_volatile(type);
    TY_IDX access_type = type;
    if (is_volatile) Set_TY_is_volatile(access_type);
    WN *base = WN_COPY_Tree(address);
    if (load) {
      WN *read = field.Is_Null() ? WN_Iload(MTYPE_M, 0, access_type, base)
                                 : Load_wide_bitfield(base, 0, field, is_volatile);
      Append_wide_stmt(branch, WN_Stid(MTYPE_M, 0, value, type, read), pos);
    } else {
      WN *write = WN_Ldid(MTYPE_M, 0, value, type);
      if (field.Is_Null())
        Append_wide_stmt(branch, WN_Istore(MTYPE_M, 0, Make_Pointer_Type(access_type),
                                           base, write), pos);
      else
        Store_wide_bitfield(branch, base, 0, field, write, is_volatile, pos, false);
    }
  }
  Append_wide_stmt(block, WN_CreateIf(WN_COPY_Tree(choice.condition),
                                     branches[0], branches[1]), pos);
}

WN *Load_wide_bitfield_choice(WN *address, TY_IDX type, const WideBitFieldChoice &choice) {
  WN *block = WN_CreateBlock();
  address = Keep_in_preg(block, Make_Pointer_Type(type), address, 0);
  ST *temp = Gen_Temp_Symbol(type, ".bitfield.selected.value");
  Access_wide_bitfield_choice(block, address, type, choice, temp, true, 0);
  return WGEN_CreateComma(MTYPE_M, block, WN_Ldid(MTYPE_M, 0, temp, type));
}

void Store_wide_bitfield_choice(WN *block, WN *address, TY_IDX type,
                               const WideBitFieldChoice &choice, WN *value, SRCPOS pos) {
  ST *saved = Save_wide_operand(block, value, type, pos);
  Access_wide_bitfield_choice(block, address, type, choice, saved, false, pos);
}

WN *
WhirlExprBuilder::Gen_wide_constant(TY_IDX ty, const llvm::APInt &bits) {
  return Gen_wide_value(ty, WN_CreateBlock(),
    WN_Intconst(MTYPE_U8, bits.trunc(64).getZExtValue()),
    WN_Intconst(MTYPE_U8, bits.lshr(64).trunc(64).getZExtValue()));
}

WN *
WhirlExprBuilder::Gen_wide_call(const char *name, TY_IDX result,
                               WN *a, TY_IDX a_ty, WN *b, TY_IDX b_ty) {
  TY_IDX types[] = {a_ty, b_ty};
  const int nargs = b ? 2 : 1;
  const TYPE_ID result_mt = TY_mtype(result);
  ST *symbol = Create_function(name, result, nargs, types);
  WN *call = WN_Create(OPR_CALL, result_mt, MTYPE_V, nargs);
  WN_st_idx(call) = ST_st_idx(symbol);
  WN_Set_Call_Default_Flags(call);
  WN_kid(call, 0) = WGEN_CreateParm(TY_mtype(a_ty), a, a_ty);
  if (b) WN_kid(call, 1) = WGEN_CreateParm(TY_mtype(b_ty), b, b_ty);
  WN *block = WN_CreateBlock();
  Append_wide_stmt(block, call, GetSrcPos());
  WN *value = WN_Ldid(result_mt, -1, Return_Val_Preg, result);
  return WGEN_CreateComma(WN_rtype(value), block, value);
}

WN *
WhirlExprBuilder::Gen_wide_conversion(CastKind kind, QualType from, QualType to,
                                     WN *operand) {
  const bool from_wide = Is_wide_integer(from);
  const bool to_wide = Is_wide_integer(to);
  if (from_wide && to_wide) return operand;
  const TY_IDX from_ty = _builder->TB().ConvertType(from);
  const TY_IDX to_ty = _builder->TB().ConvertType(to);
  if (kind == CK_IntegralToFloating) {
    const bool sign = from->isSignedIntegerType();
    const TYPE_ID mt = TY_mtype(to_ty);
    const char *name = mt == MTYPE_F4 ? (sign ? "__floattisf" : "__floatuntisf") :
                       mt == MTYPE_F8 ? (sign ? "__floattidf" : "__floatuntidf") :
                                        (sign ? "__floattixf" : "__floatuntixf");
    return Gen_wide_call(name, to_ty, operand, from_ty);
  }
  if (kind == CK_FloatingToIntegral) {
    const bool sign = to->isSignedIntegerType();
    const TYPE_ID mt = TY_mtype(from_ty);
    const char *name = mt == MTYPE_F4 ? (sign ? "__fixsfti" : "__fixunssfti") :
                       mt == MTYPE_F8 ? (sign ? "__fixdfti" : "__fixunsdfti") :
                                        (sign ? "__fixxfti" : "__fixunsxfti");
    return Gen_wide_call(name, to_ty, operand, from_ty);
  }
  WN *block = WN_CreateBlock();
  if (from_wide) {
    ST *saved = Save_wide_operand(block, operand, from_ty, GetSrcPos());
    WN *low = Wide_word(saved, 0);
    WN *result;
    if (to->isBooleanType()) {
      WN *bits = WN_Bior(MTYPE_U8, low, Wide_word(saved, 8));
      result = WN_NE(MTYPE_U8, bits, WN_Intconst(MTYPE_U8, 0));
    } else {
      result = WN_Int_Type_Conversion(low, TY_mtype(to_ty));
    }
    return WGEN_CreateComma(WN_rtype(result), block, result);
  }

  // First widen to signed I8 when the source is signed. Both halves then
  // retain sign extension even for a conversion to unsigned __int128.
  const bool sign = from->isSignedIntegerOrEnumerationType();
  WN *low = WN_Int_Type_Conversion(operand, sign ? MTYPE_I8 : MTYPE_U8);
  WN *save = WGEN_StidTemp(MTYPE_To_TY(sign ? MTYPE_I8 : MTYPE_U8), low, ".wide.low");
  Append_wide_stmt(block, save, GetSrcPos());
  auto read = [&]() {
    TY_IDX ty = WN_ty(save);
    return WN_Ldid(TY_mtype(ty), WN_offset(save), WN_st(save), ty);
  };
  WN *high = sign ? WN_Ashr(MTYPE_I8, read(), WN_Intconst(MTYPE_I4, 63))
                  : WN_Intconst(MTYPE_U8, 0);
  return Gen_wide_value(to_ty, block, read(), high);
}

WN *
WhirlExprBuilder::Gen_wide_binary(BinaryOperatorKind op, QualType type,
                                 QualType rhs_type, WN *lhs, WN *rhs) {
  const TY_IDX ty = _builder->TB().ConvertType(type);
  const bool sign = type->isSignedIntegerType();
  switch (op) {
  case BO_Shl:
  case BO_Shr: {
    const char *name = op == BO_Shl ? "__ashlti3" : sign ? "__ashrti3" : "__lshrti3";
    rhs = Is_wide_integer(rhs_type)
        ? Gen_wide_conversion(CK_IntegralCast, rhs_type, _builder->Context()->IntTy, rhs)
        : WN_Int_Type_Conversion(rhs, MTYPE_I4);
    return Gen_wide_call(name, ty, lhs, ty, rhs, MTYPE_To_TY(MTYPE_I4));
  }
  case BO_Mul:
    return Gen_wide_call("__multi3", ty, lhs, ty, rhs, ty);
  case BO_Div:
    return Gen_wide_call(sign ? "__divti3" : "__udivti3", ty, lhs, ty, rhs, ty);
  case BO_Rem:
    return Gen_wide_call(sign ? "__modti3" : "__umodti3", ty, lhs, ty, rhs, ty);
  default:
    break;
  }

  WN *block = WN_CreateBlock();
  ST *a = Save_wide_operand(block, lhs, ty, GetSrcPos());
  ST *b = Save_wide_operand(block, rhs, ty, GetSrcPos());
  auto al = [&]() { return Wide_word(a, 0); };
  auto bl = [&]() { return Wide_word(b, 0); };
  auto ah = [&]() { return Wide_word(a, 8); };
  auto bh = [&]() { return Wide_word(b, 8); };
  if (op == BO_Add || op == BO_Sub) {
    const OPERATOR arithmetic = op == BO_Add ? OPR_ADD : OPR_SUB;
    WN *low = WN_Binary(arithmetic, MTYPE_U8, al(), bl());
    WN *carry = op == BO_Add ? WN_LT(MTYPE_U8, WN_COPY_Tree(low), al())
                             : WN_LT(MTYPE_U8, al(), bl());
    WN *high = WN_Binary(arithmetic, MTYPE_U8, ah(), bh());
    high = WN_Binary(arithmetic, MTYPE_U8, high, WN_Int_Type_Conversion(carry, MTYPE_U8));
    return Gen_wide_value(ty, block, low, high);
  }
  if (op == BO_And || op == BO_Or || op == BO_Xor) {
    const OPERATOR bitwise = op == BO_And ? OPR_BAND : op == BO_Or ? OPR_BIOR : OPR_BXOR;
    return Gen_wide_value(ty, block, WN_Binary(bitwise, MTYPE_U8, al(), bl()),
                          WN_Binary(bitwise, MTYPE_U8, ah(), bh()));
  }

  WN *result;
  const TYPE_ID high_mt = sign ? MTYPE_I8 : MTYPE_U8;
  WN *high_equal = WN_EQ(MTYPE_U8, ah(), bh());
  if (op == BO_EQ || op == BO_NE) {
    result = WN_Band(MTYPE_I4, high_equal, WN_EQ(MTYPE_U8, al(), bl()));
    if (op == BO_NE) result = WN_EQ(MTYPE_I4, result, WN_Intconst(MTYPE_I4, 0));
  } else {
    Is_True(op == BO_LT || op == BO_GT || op == BO_LE || op == BO_GE,
            ("unsupported wide integer operator"));
    const bool less = op == BO_LT || op == BO_LE;
    WN *high_order = less ? WN_LT(high_mt, ah(), bh()) : WN_GT(high_mt, ah(), bh());
    WN *low_order = op == BO_LT ? WN_LT(MTYPE_U8, al(), bl()) :
                    op == BO_GT ? WN_GT(MTYPE_U8, al(), bl()) :
                    op == BO_LE ? WN_LE(MTYPE_U8, al(), bl()) : WN_GE(MTYPE_U8, al(), bl());
    result = WN_Bior(MTYPE_I4, high_order, WN_Band(MTYPE_I4, high_equal, low_order));
  }
  return WGEN_CreateComma(MTYPE_I4, block, result);
}

WN *
WhirlExprBuilder::Gen_wide_case_test(QualType type, WN *index, const CaseStmt *entry) {
  const TY_IDX ty = _builder->TB().ConvertType(type);
  auto compare = [&](BinaryOperatorKind op, const Expr *bound) {
    llvm::APSInt bits;
    const bool evaluated = evaluateAsInt(bound, bits, _builder->Context());
    Is_True(evaluated, ("wide case bound is not constant"));
    WN *constant = Gen_wide_constant(ty, bits.extOrTrunc(128));
    return Gen_wide_binary(op, type, type, WN_COPY_Tree(index), constant);
  };
  WN *match = compare(entry->getRHS() ? BO_GE : BO_EQ, entry->getLHS());
  if (entry->getRHS())
    match = WN_Band(MTYPE_I4, match, compare(BO_LE, entry->getRHS()));
  return match;
}

} // namespace wgen
