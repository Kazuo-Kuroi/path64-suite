// SPDX-License-Identifier: GPL-2.0-only

#include "c2w_expr.h"
#include "c2w_utils.h"
#include "open64inc.h"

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

WN *
WhirlExprBuilder::Gen_wide_value(TY_IDX ty, WN *block, WN *low, WN *high) {
  ST *temp = Gen_Temp_Symbol(ty, ".wide.value");
  const TY_IDX word = MTYPE_To_TY(MTYPE_U8);
  Append_wide_stmt(block, WN_Stid(MTYPE_U8, 0, temp, word, low), GetSrcPos());
  Append_wide_stmt(block, WN_Stid(MTYPE_U8, 8, temp, word, high), GetSrcPos());
  return WGEN_CreateComma(MTYPE_M, block, WN_Ldid(MTYPE_M, 0, temp, ty));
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
