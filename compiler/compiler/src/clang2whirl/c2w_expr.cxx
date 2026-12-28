/*
  Copyright (C) 2019-2020 XC5 Limited, Inc.  All Rights Reserved.

  This program is free software; you can redistribute it and/or modify it
  under the terms of version 2 of the GNU General Public License as
  published by the Free Software Foundation.

  This program is distributed in the hope that it would be useful, but
  WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  

  Further, this software is distributed without any warranty that it is
  free of the rightful claim of any third person regarding infringement 
  or the like.  Any license provided herein, whether implied or 
  otherwise, applies only to this software file.  Patent licenses, if 
  any, provided herein do not apply to combinations of this program with 
  other software, or any other product whatsoever.  

  You should have received a copy of the GNU General Public License along
  with this program; if not, write the Free Software Foundation, Inc., 59
  Temple Place - Suite 330, Boston MA 02111-1307, USA.

  http://www.xcalibyte.com

  For more information, see:
  http://github.com/open64-compiler/open64
  http://gitee.com/open64-compiler/open64

*/

#include <clang/AST/VTableBuilder.h>
#include "c2w_expr.h"
#include "c2w_builder.h"
#include "c2w_stmt.h"
#include "c2w_tracer.h"
#include "c2w_cxxabi.h"
#include "c2w_utils.h"
#include "c2w_path64.h"
#include "pscrt_atomic.h"
#include <vector>
// clang header files
#include "clanginc.h"
// open64 header files
#include "open64inc.h"

using namespace clang;

namespace wgen {

static inline TYPE_ID
Widen_mtype(TYPE_ID t) {
  if (MTYPE_is_m(t))
    return t;
  if (MTYPE_is_void(t) || t == MTYPE_BS) {
    Is_True(false, ("Widen_mtype: for MTYPE_V or MTYPE_BS"));
    return t;
  }
  if (MTYPE_byte_size(t) >= 4)
    return t;
  return Mtype_TransferSize(MTYPE_I4, t);
}

// Get real whirl node
// 1. for UnaryOperator whose opcode is
// UO_PreInc/UO_PreDec/UO_PostInc/UO_PostDec
// such as: j = i < 0 ? ++i : --i;
// 2. for CXXConstructExpr
// such as: j ? A(1) : A(0);
// first get whirl node which is stored into current block
// and then create RCOMMA/COMMA for it
static WN *
Get_real_wn(WN *wn, const Expr *expr, TY_IDX ty) {
  // NOT NEEDED any more, should be removed later.
  return wn;
#if 0
  bool handle_wn = false;
  bool post_fix = false;
  OPERATOR opr = WN_operator(wn);

  expr = expr->IgnoreParenImpCasts();

  if (isa<CXXConstructExpr>(expr) ||
      isa<CXXBindTemporaryExpr>(expr) &&
      isa<CXXConstructExpr>(cast<CXXBindTemporaryExpr>(expr)->getSubExpr()))
    handle_wn = true;

  // get real call for CallExpr,
  // ignore builtin calls that may generate
  // OPR_INTCONST/OPR_CONST/OPR_INTRINSIC_OP
  if (isa<CallExpr>(expr) && opr != OPR_CALL && opr != OPR_COMMA &&
      opr != OPR_INTCONST && opr != OPR_CONST &&
      opr != OPR_INTRINSIC_OP)
    handle_wn = true;

  if (isa<UnaryOperator>(expr)) {
    UnaryOperatorKind opcode = cast<UnaryOperator>(expr)->getOpcode();
    if (opcode == UO_PreInc  ||
        opcode == UO_PreDec ||
        opcode == UO_PostInc ||
        opcode == UO_PostDec)
      handle_wn = true;
    if (cast<UnaryOperator>(expr)->isPostfix())
      post_fix = true;
  }

  if (!handle_wn)
    return wn;

  WN *ret = wn;
  WN *cur_blk = WhirlBlockUtil::getCurrentBlock();
  Is_True(opr == OPR_LDID ||
          opr == OPR_ILOAD ||
          opr == OPR_LDA ||
          MTYPE_is_complex(TY_mtype(ty)) && opr == OPR_PAIR ||
          (opr == OPR_CVT || opr == OPR_CVTL || opr == OPR_TAS),
          ("invalid whirl node"));

  if (WN_operator(wn) == OPR_ILOAD ||
      (WN_operator(wn) == OPR_CVT &&
       WN_operator(WN_kid0(wn)) == OPR_ILOAD))
    wn = WN_COPY_Tree(wn);
  else if (WN_operator(wn) == OPR_LDA ||
           (WN_operator(wn) == OPR_CVT &&
            WN_operator(WN_kid0(wn)) == OPR_LDA)) {
    WN *tmp = wn;
    bool has_cvt = false;
    if (WN_operator(wn) == OPR_CVT) {
      tmp = WN_kid0(wn);
      has_cvt = true;
    }
    TY_IDX ty = TY_pointed(WN_ty(tmp));
    tmp = WN_Ldid(TY_mtype(ty), 0, WN_st(tmp), ty);;
    if (has_cvt)
      WN_kid0(wn) = tmp;
    else
      wn = tmp;
  }

  WN *base = WN_CreateBlock();
  WN *ld = WN_COPY_Tree(WN_last(cur_blk));
  WN_INSERT_BlockLast(base, ld);
  WN_DELETE_FromBlock(cur_blk, WN_last(cur_blk));

  if (post_fix) {
    WN_INSERT_BlockBefore(base, ld, WN_COPY_Tree(WN_last(cur_blk)));
    WN_DELETE_FromBlock(cur_blk, WN_last(cur_blk));
  }

  Is_True(WN_operator(WN_last(base)) == OPR_STID   ||
          WN_operator(WN_last(base)) == OPR_ISTORE ||
          WN_operator(WN_last(base)) == OPR_CALL, ("invalid whirl node"));

  ret = WGEN_CreateComma(WN_rtype(wn), base, wn);

  return ret;
#endif
}

// check whether the WHIRL operator has subsumed cvtl in its semantics
// (intended only for integer operations)
bool
Has_subsumed_cvtl(OPERATOR opr)
{
  if (OPERATOR_is_load(opr) || OPERATOR_is_leaf(opr))
    return TRUE;
  if (opr == OPR_CVT || opr == OPR_CVTL || opr == OPR_TAS)
    return TRUE;
  if (opr == OPR_EQ || opr == OPR_NE ||
      opr == OPR_GE || opr == OPR_GT ||
      opr == OPR_LE || opr == OPR_LT ||
      opr == OPR_LNOT || opr == OPR_LAND || opr == OPR_LIOR ||
      opr == OPR_CAND || opr == OPR_CIOR)
    return TRUE;
  return FALSE;
}

RV
WhirlExprBuilder::GetRV(const Expr *expr, BOOL retv) {
  if (!retv || expr->getType()->isVoidType())
    return R_NVALUE;
  return expr->isGLValue() ? R_LVALUE : R_RVALUE;
}

Result
WhirlExprBuilder::ConvertArrayInitLoopExpr(const ArrayInitLoopExpr *expr, Result dest) {
  Is_True(!dest.isNone() &&
          (dest.IsDot() || dest.IsRef()) &&
          dest.FieldId() > 0,
          ("invalid dest?"));
  TY_IDX ty = _builder->TB().ConvertType(expr->getType());
  Is_True(TY_kind(ty) == KIND_ARRAY, ("not array type"));
  SRCPOS spos = SetSrcPos(getLocation(expr));
#ifdef Is_True_On
  const OpaqueValueExpr *common = expr->getCommonExpr();
  const Expr *source = common->getSourceExpr();
  if (isa<DeclRefExpr>(source)) {
    Is_True(_builder->LambdaHelper().IsInLambdaConstruct(),
            ("not in lambda construct?"));
    const DeclRefExpr *decl_ref = cast<DeclRefExpr>(source);
    const FieldDecl *fld = _builder->LambdaHelper().GetCapFld(decl_ref->getDecl());
    Is_True(fld == NULL || fld->getFieldIndex() + 1 == dest.FieldId(),
            ("field id mismatch"));
  }
  else if (isa<MemberExpr>(source)) {
    const ValueDecl *decl = cast<MemberExpr>(source)->getMemberDecl();
    Is_True(decl && isa<FieldDecl>(decl), ("not field decl"));
    Is_True(_builder->TB().GetFieldIDFromDecl(decl) == dest.FieldId(),
            ("field id mismatch"));
  }
  else {
    Is_True(FALSE, ("TODO: handle me"));
  }
#endif

  // check multi-dimension array
  const Expr *sub_expr = expr->getSubExpr();
  uint64_t elem = expr->getArraySize().getZExtValue();
  unsigned level = 0;
  while (isa<ArrayInitLoopExpr>(sub_expr)) {
    const ArrayInitLoopExpr* init_expr = cast<ArrayInitLoopExpr>(sub_expr);
    elem *= init_expr->getArraySize().getZExtValue();
    ++ level;
    sub_expr = init_expr->getSubExpr();
  }

  // check sub expr
  const Expr *array_expr = NULL;
  const CXXConstructorDecl *ctor_decl = NULL;
  if (isa<CXXConstructExpr>(sub_expr)) {
    const CXXConstructExpr *ctor_expr = cast<CXXConstructExpr>(sub_expr);
    if (!ctor_expr->getConstructor()->isTrivial()) {
      ctor_decl = ctor_expr->getConstructor();
      Is_True(ctor_decl->isCopyOrMoveConstructor(), ("not copy/move ctor"));
    }
    Is_True(ctor_expr->getConstructionKind() == CXXConstructExpr::CK_Complete,
            ("not C1?"));
    Is_True(ctor_expr->getNumArgs() == 1, ("more than 1 arg?"));
    // (a captured array is not const, the constructor's argument is)
    array_expr = ctor_expr->getArg(0)->IgnoreParenImpCasts();
  }
  else {
    Is_True(isa<ImplicitCastExpr>(sub_expr) &&
            cast<ImplicitCastExpr>(sub_expr)->getCastKind() == CK_LValueToRValue,
            ("not lvalue to rvalue cast?"));
    array_expr = cast<ImplicitCastExpr>(sub_expr)->getSubExpr();
  }

  Is_True(isa<ArraySubscriptExpr>(array_expr),
          ("not ArraySubscriptExpr for ArrayInitLoopExpr"));
  TY_IDX ele_ty = _builder->TB().ConvertType(array_expr->getType());
  TY_IDX ptr_ty = Make_Pointer_Type(ele_ty);

  while (level > 0) {
    const ArraySubscriptExpr *subs_expr = cast<ArraySubscriptExpr>(array_expr);
    Is_True(subs_expr->getLHS() && isa<ImplicitCastExpr>(subs_expr->getLHS()),
            ("lhs is not ImplicitCastExpr"));
    Is_True(subs_expr->getRHS() && isa<ArrayInitIndexExpr>(subs_expr->getRHS()),
            ("rhs is not ArrayInitIndexExpr"));
    const ImplicitCastExpr *lhs = cast<ImplicitCastExpr>(subs_expr->getLHS());
    Is_True(lhs->getCastKind() == CK_ArrayToPointerDecay, ("not array to ptr"));
    const Expr *lhs_sub = lhs->getSubExpr();
    Is_True(lhs && isa<OpaqueValueExpr>(lhs_sub), ("not OpaqueValueExpr"));
    const Expr *src_expr = cast<OpaqueValueExpr>(lhs_sub)->getSourceExpr();
    Is_True(src_expr && isa<ArraySubscriptExpr>(src_expr), ("not array subs expr"));
    array_expr = cast<ArraySubscriptExpr>(src_expr);
    -- level;
  }
  Is_True(isa<ArraySubscriptExpr>(array_expr),
          ("not ArraySubscriptExpr for ArrayInitLoopExpr"));

  Result r = ConvertExpr(array_expr);
  WN *rhs = r.GetLValue();
  WN *lhs = dest.GetLValue();
  if (ctor_decl == NULL) {
    // not call ctor, do a bitwised-copy
    WN *mload = WN_CreateMload(0, ptr_ty, rhs, WN_Intconst(MTYPE_I4, TY_size(ty)));
    WN *mstore = WN_CreateMstore(0, ptr_ty, mload, lhs, WN_Intconst(MTYPE_I4, TY_size(ty)));
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), mstore);
    WN_Set_Linenum(mstore, spos);
    return Result::nwNone();
  }

  // generate a loop to construct each element
  // save lhs & rhs into iter
  WN *parm_dst = WGEN_StidTemp(ptr_ty, lhs, ".lhs.iter");
  WN_Set_Linenum(parm_dst, spos);
  WN *parm_src = WGEN_StidTemp(ptr_ty, rhs, ".rhs.iter");
  WN_Set_Linenum(parm_src, spos);
  WN *blk = WhirlBlockUtil::getCurrentBlock();
  WN_INSERT_BlockLast(blk, parm_dst);
  WN_INSERT_BlockLast(blk, parm_src);

  // get constructor st and create call
  GlobalDecl gd(ctor_decl, CXXCtorType::Ctor_Complete);
  ST_IDX st_idx = _builder->Get_func_st(gd);
  Is_True(st_idx, ("wrong ctor st_idx"));
  WN *ctor_call = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, 2);
  WN_Set_Linenum(ctor_call, spos);
  WN_st_idx(ctor_call) = st_idx;
  WN_Set_Call_Default_Flags(ctor_call);
  if (!_builder->DeclBuilder().Call_nothrow(ctor_decl))
    Mark_call_region(ctor_call);
  WN_kid(ctor_call, 0) = WGEN_CreateParm(Pointer_Mtype,
                                         WN_Ldid(Pointer_Mtype, WN_offset(parm_dst),
                                                 WN_st(parm_dst), ptr_ty),
                                         ptr_ty);
  WN_kid(ctor_call, 1) = WGEN_CreateParm(Pointer_Mtype,
                                         WN_Ldid(Pointer_Mtype, WN_offset(parm_src),
                                                 WN_st(parm_src), ptr_ty),
                                         ptr_ty);
  if (emit_exceptions && ctor_decl->getParent()->hasNonTrivialDestructor() &&
      !_builder->DeclBuilder().Call_nothrow(ctor_decl)) {
    // destroy the elements already copied when one throws
    const TYPE_ID count_type = _builder->TB().GetUIntPtrMType();
    ST *first = Create_tmp_sym(ptr_ty, ".array.first", spos);
    ST *next = Create_tmp_sym(ptr_ty, ".array.next", spos);
    WN *save = WN_Stid(Pointer_Mtype, 0, first, ptr_ty,
      WN_Ldid(Pointer_Mtype, WN_offset(parm_dst), WN_st(parm_dst), ptr_ty));
    WN_Set_Linenum(save, spos);
    WN_INSERT_BlockLast(blk, save);
    WN *bytes = WN_Sub(count_type, WN_Ldid(Pointer_Mtype, 0, next, ptr_ty),
                       WN_Ldid(Pointer_Mtype, 0, first, ptr_ty));
    WN *done = WN_Div(count_type, bytes, WN_Intconst(count_type, TY_size(ele_ty)));
    WN *cleanup = ArrayCleanupCall(_builder->Context()->getRecordType(ctor_decl->getParent()),
                                   WN_Ldid(Pointer_Mtype, 0, first, ptr_ty), done, spos);
    ExpressionCleanupScope cleanup_scope(ST_st_idx(next), cleanup);
    WhirlStmtBuilder stmt_builder(_builder);
    WN *part = WN_CreateBlock();
    save = WN_Stid(Pointer_Mtype, 0, next, ptr_ty,
      WN_Ldid(Pointer_Mtype, WN_offset(parm_dst), WN_st(parm_dst), ptr_ty));
    WN_Set_Linenum(save, spos);
    WN_INSERT_BlockLast(part, save);
    WN_INSERT_BlockLast(part, stmt_builder.Setup_eh_region(ctor_call, spos, false));
    ctor_call = part;
  }
  WN *bound = WN_Intconst(elem > INT_MAX ? MTYPE_I8 : MTYPE_I4, elem);
  WN *parm[2] = { parm_dst, parm_src };
  WN *loop = ConvertConstantArray(ele_ty, bound, ctor_call, parm, 2);
  WN_INSERT_BlockLast(blk, loop);
  return Result::nwNone();
}

Result
WhirlExprBuilder::ConvertArraySubscriptExpr(const ArraySubscriptExpr *expr) {
  TRACE_FUNC();
  const Expr *base = expr->getBase();
  const Expr *index = expr->getIdx();

  Result base_r = ConvertExpr(base);
  // Path64: a cast of &x to the type that it has already leaves the type of x
  // in the result, as in reinterpret_cast<char *>(&c)[0]. The base expression
  // itself is a pointer.
  Is_True(base->isGLValue() || TY_kind(base_r.Ty()) == KIND_POINTER ||
          TY_kind(base_r.Ty()) == KIND_ARRAY || base->getType()->isPointerType(),
          ("base is not pointer"));
  if (isa<ArrayInitIndexExpr>(index)) {
    if (base->isGLValue())
      base_r.SetLValue();
    return base_r;
  }

  Result index_r = ConvertExpr(index);
  WN *wn0 = base->isGLValue() ? base_r.GetLValue() : base_r.GetRValue();   // ARRAY base
  WN *wn1 = NULL;                  // ARRAY elem count
  WN *wn2 = index_r.GetRValue();   // ARRAY index
  if (Is_wide_integer(index->getType()))
    wn2 = Gen_wide_conversion(CK_IntegralCast, index->getType(),
                              _builder->Context()->getPointerDiffType(), wn2);

  TY_IDX ty = _builder->TB().ConvertType(expr->getType());
  TY_IDX base_ty = _builder->TB().ConvertType(base->getType());

  TY_IDX obj_ty = base_r.Ty();
  if (!base->isGLValue() && base->getType()->isPointerType() &&
      TY_kind(obj_ty) != KIND_POINTER && TY_kind(obj_ty) != KIND_ARRAY &&
      TY_kind(base_ty) == KIND_POINTER)
    obj_ty = TY_pointed(base_ty);
  else if (TY_kind(obj_ty) == KIND_POINTER) {
    obj_ty = TY_pointed(obj_ty);
    if (base_r.isNode() && WN_operator(base_r.Node()) == OPR_LDID) {
      ST *st = WN_st(base_r.Node());
      if (WN_field_id(base_r.Node()) == 0)
        obj_ty = TY_pointed(ST_type(*st));
      else {
        TY_IDX st_ty_idx = ST_type(*st);
        UINT cur_field_id = 0;
        FLD_HANDLE fld = FLD_get_to_field(st_ty_idx, WN_field_id(base_r.Node()), cur_field_id);
        obj_ty = TY_pointed(FLD_type(fld));
      }
    }
  }

  if (base_r.FieldId() > 0) {
    Is_True(TY_kind(obj_ty) == KIND_STRUCT, ("base not struct"));
    UINT fld_id = 0;
    UINT64 ofst = 0;
    FLD_HANDLE fh = get_fld_and_offset(obj_ty, base_r.FieldId(), fld_id, ofst);
    Is_True(!fh.Is_Null(), ("not find the field"));
    obj_ty = FLD_type(fh);
  }

  TY_IDX ret_ty = base_ty;
  // handle vector type
  ExprObjectKind ok = expr->getObjectKind();
  if (ok == OK_VectorComponent) {
    // Path64: v[i] is the vector's address plus i elements (upstream
    // scaled by the whole vector's size). A vector value that is not an
    // lvalue goes in a temporary first.
    ret_ty = Make_Pointer_Type(ty);
    if (!base->isGLValue()) {
      WN *blk = WN_CreateBlock();
      ST *tmp = C2W_Vector_Temp(blk, base_ty, wn0, GetSrcPos());
      wn0 = WGEN_CreateComma(Pointer_Mtype, blk,
                             WN_Lda(Pointer_Mtype, 0, tmp));
    }
    WN *idx = WN_Type_Conversion(wn2, MTYPE_is_signed(WN_rtype(wn2))
                                        ? Pointer_Mtype
                                        : Mtype_TransferSign(MTYPE_U4, Pointer_Mtype));
    WN *ofst = WN_Mpy(WN_rtype(idx), idx, WN_Intconst(WN_rtype(idx), TY_size(ty)));
    Result r = Result::nwNode(WN_Add(Pointer_Mtype, wn0, ofst), ret_ty);
    r.SetArray();
    return r;
  }

  // Path64: the element is itself a variable-length array (a[i] of
  // int a[n][m]), so its size is not a constant: scale the index by the
  // run-time size. (Upstream scaled by the array type's size, which is 0.)
  if (expr->getType()->isArrayType() &&
      expr->getType()->isVariablyModifiedType()) {
    WN *idx = wn2;
    if (MTYPE_byte_size(WN_rtype(idx)) < MTYPE_byte_size(Pointer_Mtype))
      idx = WN_Cvt(WN_rtype(idx),
                   MTYPE_is_signed(WN_rtype(idx)) ? MTYPE_I8 : MTYPE_U8, idx);
    WN *ofst = WN_Mpy(Pointer_Mtype, idx,
                      _builder->Emit_vla_size(expr->getType()));
    Result r = Result::nwNode(WN_Add(Pointer_Mtype, wn0, ofst), ret_ty);
    r.SetArray();
    return r;
  }

  // obj_ty is the type of the object that the base was made from. The base can
  // have been cast to another type, so it does not tell the size of an element.
  // GNU C allows subscripts of void pointers, with a stride of one byte.
  const UINT64 element_size = expr->getType()->isVoidType() ? 1 :
    _builder->Context()->getTypeSizeInChars(expr->getType()).getQuantity();
  const bool cpp_record = _builder->Lang_CPP() && expr->getType()->isRecordType();

  // handle non-array and vector type
  if (TY_kind(obj_ty) != KIND_ARRAY ||
      TY_kind(ty) == KIND_ARRAY && TY_size(ty) >= TY_size(obj_ty) ||
      TY_size(TY_etype(obj_ty)) != element_size &&
      !(cpp_record && TY_kind(TY_etype(obj_ty)) == KIND_STRUCT)) {
    // generate wn0 + wn2 * scale, at the width of a pointer
    WN *ofst;
    TYPE_ID rtyp = WN_rtype(wn2);
    if (MTYPE_byte_size(rtyp) < MTYPE_byte_size(Pointer_Mtype) &&
        WN_operator(wn2) != OPR_INTCONST) {
      TYPE_ID wide = MTYPE_is_signed(rtyp) ? MTYPE_I8 : MTYPE_U8;
      wn2 = WN_Cvt(rtyp, wide, wn2);
      rtyp = wide;
    }
    if (WN_operator(wn2) == OPR_INTCONST)
      ofst = WN_Intconst(Pointer_Mtype, WN_const_val(wn2) * element_size);
    else
      ofst = WN_Mpy(rtyp, wn2, WN_Intconst(rtyp, element_size));
    WN* ret = WN_Add(Pointer_Mtype, wn0, ofst);
    Result r = Result::nwNode(ret, ret_ty);
    r.SetArray();
    return r;
  }

  // handle array
  Is_True(TY_kind(obj_ty) == KIND_ARRAY, ("should be KIND_ARRAY"));
  ARB_HANDLE arb = TY_arb(obj_ty);
  if (ARB_const_ubnd(arb))
    wn1 = WN_Intconst(MTYPE_I4, ARB_ubnd_val(arb) - ARB_lbnd_val(arb) + 1);
  else {
    // assumed to have one element for incomplete array type
    if (TY_is_incomplete(obj_ty)) {
      wn1 = WN_Intconst(MTYPE_I4, 0);
    } else {
      Is_True(ARB_ubnd_var(arb),
              ("no variable that stores the non-constant upper bound"));
      ST* var_st = &St_Table[ARB_ubnd_var(arb)];
      TY_IDX ty = ST_type(var_st);
      TYPE_ID mtyp = Mtype_comparison(TY_mtype(ty));
      wn1 = WN_Add(mtyp, WN_Ldid(mtyp, 0, var_st, ty),
                   WN_Intconst(mtyp, 1));
    }
  }

  WN *array_wn;
  // check if current dimensions could be expanded
  bool expand_dimensions = false;
  if (WN_operator(wn0) == OPR_ARRAY && base_r.FieldId() == 0) {
    if (const CastExpr *ce = dyn_cast<CastExpr>(base)) {
      if (ce->getCastKind() == CK_ArrayToPointerDecay) {
        const Expr *sub_expr = ce->getSubExpr();
        if (isa<ArraySubscriptExpr>(sub_expr) &&
            !(sub_expr->getType()->isVariableArrayType())) {
          Is_True(sub_expr->getType()->isArrayType(),
                  ("array to pointer decay must have array source type"));
          expand_dimensions = true;
        }
      }
    }
  }
  // Expand the current dimension by growing the array just expanded.
  if (expand_dimensions) {
    int old_kid_count = WN_kid_count(wn0);
    int new_kid_count = old_kid_count + 2;
    array_wn = WN_Create(OPR_ARRAY, Pointer_Mtype, MTYPE_V, new_kid_count);
    for (int kid = 0; kid < (old_kid_count >> 1); kid++) {
      WN_kid(array_wn, kid + 1) = WN_kid(wn0, kid + 1);
      WN_kid(array_wn, (new_kid_count >> 1) + kid + 1) =
        WN_kid(wn0, (old_kid_count >> 1) + kid + 1);
    }
    WN_kid(array_wn, 0) = WN_kid(wn0, 0);
    WN_kid(array_wn, new_kid_count >> 1) = wn1;
    WN_kid(array_wn, new_kid_count - 1) = wn2;
    WN_Delete(wn0);
  }
  else
    array_wn = WN_Ternary(OPR_ARRAY, Pointer_Mtype, wn0, wn1, wn2);

  TY_IDX ety = TY_etype(obj_ty);
  WN_element_size(array_wn) = TY_size(ety);
  if (cpp_record)
    WN_element_size(array_wn) = element_size;
  if (TY_align(obj_ty) < TY_align(ety))
    Set_TY_align(ety, TY_align(obj_ty));

  Result r = Result::nwNode(array_wn, ret_ty);
  r.SetArray();
  return r;
}

// One arm of a conditional expression: a block for its statements.  Its
// temporaries are destroyed only if the arm was entered.
class ConditionalArm {
  WN *_before, *_init, *_enter, *_block;
  size_t _temporaries;
public:
  ConditionalArm(SRCPOS spos) : _before(WhirlBlockUtil::getCurrentBlock()),
                                _temporaries(Temporary_cleanup_depth()) {
    const TY_IDX int_ty = MTYPE_To_TY(MTYPE_I4);
    ST *reached = Create_tmp_sym(int_ty, ".arm.reached", spos);
    _init = WN_Stid(MTYPE_I4, 0, reached, int_ty, WN_Intconst(MTYPE_I4, 0));
    WN_Set_Linenum(_init, spos);
    WN_INSERT_BlockLast(_before, _init);
    Push_conditional_temporary_guard(ST_st_idx(reached));
    _block = WhirlBlockUtil::nwBlock();
    _enter = WN_Stid(MTYPE_I4, 0, reached, int_ty, WN_Intconst(MTYPE_I4, 1));
    WN_Set_Linenum(_enter, spos);
    WN_INSERT_BlockLast(_block, _enter);
  }
  // Leave the arm.  Most have no temporaries and need no guard.
  WN *Finish() {
    WhirlBlockUtil::popCurrentBlock();
    Pop_conditional_temporary_guard();
    if (Temporary_cleanup_depth() == _temporaries) {
      WN_DELETE_FromBlock(_before, _init);
      WN_DELETE_FromBlock(_block, _enter);
    }
    return _block;
  }
};

Result
WhirlExprBuilder::ConvertBinaryConditionalOperator(const BinaryConditionalOperator *expr) {
  TRACE_FUNC();
  Expr *cond_expr = expr->getCond();
  Expr *true_expr = expr->getTrueExpr();
  Expr *false_expr = expr->getFalseExpr();

  WN *cond, *true_wn, *false_wn;
  cond = ConvertToNode(cond_expr);

  TY_IDX ty = _builder->TB().ConvertType(expr->getType());
  // If cond operator is not OPR_CONST or load,
  // save expr node cond, and use LDID of that stored address as cond
  if (WN_operator(cond) != OPR_CONST &&
      !OPCODE_is_load(WN_opcode(cond))) {
    TY_IDX cond_ty = _builder->TB().ConvertType(cond_expr->getType());
    ST *tmp_st = Gen_Temp_Symbol(cond_ty, "__save_expr");
    WN *st_wn = WN_Stid(TY_mtype(cond_ty), 0, tmp_st, cond_ty, cond);
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
    WN_Set_Linenum(st_wn, GetSrcPos());
    cond = WN_Ldid(TY_mtype(cond_ty), 0, tmp_st, cond_ty);
  }

  if (true_expr == cond_expr)
    true_wn = WN_COPY_Tree(cond);
  else
    true_wn = ConvertToNode(true_expr);

  // evaluated only when the condition is false
  ConditionalArm false_arm(GetSrcPos());
  false_wn = ConvertToNode(false_expr);
  WN *false_blk = false_arm.Finish();
  if (WN_first(false_blk) && OPERATOR_is_expression(WN_operator(false_wn)))
    false_wn = WGEN_CreateComma(Mtype_comparison(TY_mtype(ty)), false_blk, false_wn);

  // handle cond wn
  cond = Handle_cond_wn(cond);
  WN *ret = WGEN_CreateCselect(TY_mtype(ty), cond, true_wn, false_wn);

  return Result::nwNode(ret, ty);
}

static bool WN_hasReturnValueLDID(WN *wn) {
  if (wn == NULL)
    return false;
  if (WN_operator(wn) == OPR_LDID)
    return WN_offset(wn) == -1;
  if (WN_operator(wn) == OPR_COMMA)
    return WN_hasReturnValueLDID(WN_kid1(wn));
  if (WN_operator(wn) == OPR_RCOMMA)
    return WN_hasReturnValueLDID(WN_kid0(wn));
  INT kidno;
  for (kidno = 0; kidno < WN_kid_count(wn); kidno++) {
    if (WN_hasReturnValueLDID(WN_kid(wn, kidno)))
      return true;
  }
  return false;
}

Result
WhirlExprBuilder::SaveWideBitFieldBase(Result field, WN *block) {
  TY_IDX type = field.Ty();
  if (TY_kind(type) != KIND_POINTER) type = Make_Pointer_Type(type);
  WN *save = WGEN_StidTemp(type, field.BitFieldBase(), ".bitfield.base");
  WN_Set_Linenum(save, GetSrcPos());
  WN_INSERT_BlockLast(block, save);
  Result saved = Result::nwNode(WN_Ldid(Pointer_Mtype, WN_offset(save), WN_st(save), type), type);
  saved.SetFieldId(field.FieldId());
  saved.SetBitFieldChoice(field.BitFieldChoice());
  saved.SetLValue();
  return saved;
}

Result
WhirlExprBuilder::EmitWideBitFieldAssignment(Result lhs, WN *block, WN *value, RV kind) {
  UINT64 offset = 0;
  FLD_HANDLE field = lhs.WideBitField(offset);
  WN *base = lhs.BitFieldBase();
  WN *result = NULL;
  if (lhs.BitFieldChoice()) {
    // C++ assignments and prefix updates produce the selected lvalue.
    Is_True(kind == R_LVALUE || kind == R_NVALUE, ("unexpected bit-field result"));
    Store_wide_bitfield_choice(block, base, TY_pointed(lhs.Ty()), *lhs.BitFieldChoice(),
                               value, GetSrcPos());
  } else {
    result = Store_wide_bitfield(block, base, offset, field, value,
                                 lhs.BitFieldIsVolatile(field), GetSrcPos(), kind == R_RVALUE);
  }
  if (kind == R_LVALUE) {
    Result lvalue = Result::nwNode(WGEN_CreateComma(Pointer_Mtype, block, lhs.BitFieldBase()),
                                   lhs.Ty());
    lvalue.SetFieldId(lhs.FieldId());
    lvalue.SetBitFieldChoice(lhs.BitFieldChoice());
    lvalue.SetLValue();
    return lvalue;
  }
  return kind == R_RVALUE ? Result::nwNode(result, FLD_type(field))
                          : Result::nwNode(block, 0);
}

// Must this address be computed only once?  It has side effects, or it depends
// on memory that a store to it can change, such as: a[i++] = x, a[a[0]] = x
static BOOL
Compute_address_once(WN *addr) {
  switch (WN_operator(addr)) {
    case OPR_COMMA: case OPR_RCOMMA: case OPR_CSELECT: case OPR_ILOAD:
      return TRUE;
    default:
      break;
  }
  for (INT i = 0; i < WN_kid_count(addr); i++)
    if (Compute_address_once(WN_kid(addr, i)))
      return TRUE;
  return FALSE;
}

Result
WhirlExprBuilder::EmitAssignNode(Result lhs, Result rhs, TY_IDX ty, RV rv) {
  Is_True(lhs.isNode() || lhs.isSym(),
          ("invalid lhs for assignment operator"));
  Is_True(!rhs.isNone(),
          ("invalid rhs"));
  Is_True(ty != (TY_IDX)0,
          ("TY for assignment operator can not be NULL"));

  if (lhs.IsWideBitFieldLValue()) {
    WN *block = WN_CreateBlock();
    Result saved = SaveWideBitFieldBase(lhs, block);
    return EmitWideBitFieldAssignment(saved, block, rhs.GetRValue(), rv);
  }

  WN* rhs_wn = rhs.GetRValue();
  WN* block;
  TYPE_ID rtype = WN_rtype(rhs_wn);
  if (rv == R_LVALUE) {
    block = WN_CreateBlock();
    rhs_wn = Handle_expr_for_copy(block, rhs_wn, ty, GetSrcPos());
  }
  else {
    block = WhirlBlockUtil::getCurrentBlock();
  }

  WN* ret = NULL;
  if (lhs.isNode()) {
    if (!lhs.IsRValue() ||
        lhs.IsArray() || lhs.IsArrow() || lhs.IsDeref() || lhs.IsRef()) {
      TY_IDX pty = lhs.Ty();
      Is_True(TY_kind(pty) == KIND_POINTER, ("not pointer type"));
      TY_IDX lty = TY_pointed(pty);
      UINT64 ofst = 0;
      UINT32 fid_id = lhs.FieldId();
      if (fid_id) {
        UINT32 fld = 0;  // field id (Path64: IDTYPE is pointer-sized)
        Is_True(TY_kind(lty) == KIND_STRUCT, ("not struct type"));
        FLD_HANDLE fh = get_fld_and_offset(lty, fid_id, fld, ofst);
        Is_True(!fh.Is_Null(), ("not find the field"));
        if (FLD_is_bit_field(fh)) {
          ty = MTYPE_To_TY(MTYPE_BS);
          ofst = 0;
        }
      }
      if (WN_hasReturnValueLDID(lhs.Node()) ||
          (rv != R_NVALUE && Compute_address_once(lhs.Node()))) {
        WN *lhs_wn = Handle_expr_for_copy(block, lhs.Node(), pty, GetSrcPos());
        if (lhs_wn != lhs.Node()) {
          lhs = Result::nwNode(lhs_wn, pty);
          lhs.SetFieldId(fid_id);
        }
      }

      ret = WN_Istore(TY_mtype(ty), ofst,
                      pty, lhs.Node(), rhs_wn, lhs.FieldId());
    }
    else {
      Is_True(false, ("lhs not deref"));
      return Result::nwNone();
    }
  }
  else if (lhs.isSym()) {
    Is_True(!lhs.IsAddrOf(), ("invalid lhs with '&'"));
    if (lhs.IsDeref() || lhs.IsRef()) {
      TY_IDX pty = lhs.Ty();
      Is_True(TY_kind(pty) == KIND_POINTER, ("not pointer type"));
      TY_IDX lty = TY_pointed(pty);
      if (lhs.FieldId()) {
        // A field of the object a reference (or deref'ed symbol) names:
        // store through the reference at the field's offset and id, so
        // the ISTORE's type is the struct the field id belongs to.
        UINT64 ofst = 0;
        UINT32 fld = 0;
        Is_True(TY_kind(lty) == KIND_STRUCT, ("not struct type"));
        FLD_HANDLE fh = get_fld_and_offset(lty, lhs.FieldId(), fld, ofst);
        Is_True(!fh.Is_Null(), ("not find the field"));
        if (FLD_is_bit_field(fh)) {
          ty = MTYPE_To_TY(MTYPE_BS);
          ofst = 0;
        }
        ST *st = ST_ptr(lhs.Sym());
        WN *base;
        if (TY_kind(ST_type(st)) == KIND_POINTER && !lhs.IsConstSym())
          base = WN_Ldid(Pointer_Mtype, 0, st, ST_type(st), 0);
        else {
          Set_ST_addr_saved(st);
          base = WN_Lda(Pointer_Mtype, 0, st, 0);
        }
        ret = WN_Istore(TY_mtype(ty), ofst, pty, base, rhs_wn,
                        lhs.FieldId());
      }
      else {
        WN* addr = lhs.GetLValue();
        ret = WN_Istore(TY_mtype(ty), 0, pty, addr, rhs_wn);
      }
    }
    else {
      UINT64 ofst = 0;
      if (lhs.FieldId()) {
        UINT32 fld = 0;  // field id (Path64: IDTYPE is pointer-sized)
        FLD_HANDLE fh = get_fld_and_offset(lhs.Ty(), lhs.FieldId(), fld, ofst);
        Is_True(!fh.Is_Null(), ("not find the field"));
        if (FLD_is_bit_field(fh)) {
          ty = MTYPE_To_TY(MTYPE_BS);
          ofst = 0;
        }
      }
      ret = WN_Stid(TY_mtype(ty), ofst, ST_ptr(lhs.Sym()), lhs.Ty(), rhs_wn, lhs.FieldId());
    }
  }

  WN_Set_Linenum(ret, GetSrcPos());

  if (rv == R_LVALUE && TY_mtype(ty) == MTYPE_BS) {
    // An address does not say which bits of the word are meant: give the
    // address of the struct, and keep the field id.
    WN_INSERT_BlockLast(block, ret);
    WN *base;
    TY_IDX base_ty = lhs.Ty();
    if (lhs.isNode())
      base = WN_COPY_Tree_Without_Commas(lhs.Node());
    else {
      ST *st = ST_ptr(lhs.Sym());
      if ((lhs.IsDeref() || lhs.IsRef()) && TY_kind(ST_type(st)) == KIND_POINTER &&
          !lhs.IsConstSym())
        base = WN_Ldid(Pointer_Mtype, 0, st, ST_type(st), 0);
      else {
        Set_ST_addr_saved(st);
        base = WN_Lda(Pointer_Mtype, 0, st, 0);
        if (!lhs.IsDeref() && !lhs.IsRef())
          base_ty = Make_Pointer_Type(base_ty);
      }
    }
    rhs = Result::nwNode(WGEN_CreateComma(WN_rtype(base), block, base), base_ty);
    rhs.SetFieldId(lhs.FieldId());
  }
  else if (rv == R_LVALUE) {
    WN_INSERT_BlockLast(block, ret);
    WN *lhs_wn = WN_COPY_Tree(lhs.GetLValue());
    WN *comma = WGEN_CreateComma(WN_rtype(lhs_wn), block, lhs_wn);
    rhs = Result::nwNode(comma, Make_Pointer_Type(ty));
  }
  else if (rv != R_NVALUE) {
    WN_INSERT_BlockLast(block, ret);
    lhs = lhs.ConvertToRValue(ty);
    WN *lhs_wn = WN_COPY_Tree_Without_Commas(lhs.GetRValue());
    rhs = Result::nwNode(lhs_wn, ty);
    rhs.SetRValue();
  }
  else {
    return Result::nwNode(ret, 0);
  }
  return rhs;

#if 0
  WN *ret = NULL;
  WN *ld_wn = NULL;
  // expr->getLHS() is OPR_ARRAY
  if (WN_operator(lhs) == OPR_ARRAY) {
    ret = WN_Istore(TY_mtype(ty), 0, Make_Pointer_Type(ty), lhs, rhs, 0);
    ld_wn = WN_Iload(TY_mtype(ty), 0, ty, lhs, 0);
  } else {
    UINT32 field_id = WN_field_id(lhs) ? WN_field_id(lhs) : 0;
    UINT64 ofst_value = WN_offset(lhs);
    ld_wn = lhs;
    if (WN_operator(lhs) == OPR_ILOAD) {
      ret = WN_CreateIstore(OPR_ISTORE, MTYPE_V, WN_desc(lhs),
                            ofst_value, WN_load_addr_ty(lhs), rhs,
                            WN_kid0(lhs), field_id);
    } else {
      OPERATOR opr = WN_operator(lhs);
      if (opr == OPR_CVT || opr == OPR_CVTL || opr == OPR_TAS)
        lhs = WN_kid0(lhs);
      ret = WN_Stid(TY_mtype(ty), ofst_value, WN_st(lhs), WN_ty(lhs), rhs, field_id);
    }
  }

  WN_Set_Linenum(ret, GetSrcPos());
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), ret);
  return ld_wn;
#endif
}

// generate wn for BO_LT/BO_LE/BO_GT/BO_GE/BO_EQ/BO_NE
// and check if conversion is needed
static WN *
Gen_wn_for_cmp(OPERATOR opr, TYPE_ID mtyp, TYPE_ID lhs_mtyp, TYPE_ID rhs_mtyp,
               WN *lhs, WN *rhs) {
  WN *ret = NULL;

  if (MTYPE_size_min(rhs_mtyp) > MTYPE_size_min(lhs_mtyp) &&
      ! Has_subsumed_cvtl(WN_operator(lhs)))
    lhs = WN_CreateCvtl(OPR_CVTL, Widen_mtype(lhs_mtyp), MTYPE_V,
                        MTYPE_size_min(lhs_mtyp), lhs);
  if (MTYPE_size_min(lhs_mtyp) > MTYPE_size_min(rhs_mtyp) &&
      ! Has_subsumed_cvtl(WN_operator(rhs)))
    rhs = WN_CreateCvtl(OPR_CVTL, Widen_mtype(rhs_mtyp), MTYPE_V,
                        MTYPE_size_min(rhs_mtyp), rhs);

  if (MTYPE_is_integral(mtyp) && MTYPE_is_integral(lhs_mtyp) &&
      MTYPE_size_min(mtyp) > MTYPE_size_min(lhs_mtyp))
    lhs = WN_CreateCvtl(OPR_CVTL, Widen_mtype(lhs_mtyp), MTYPE_V,
                        MTYPE_size_min(lhs_mtyp), lhs);

  if (MTYPE_is_integral(mtyp) && MTYPE_is_integral(rhs_mtyp) &&
      MTYPE_size_min(mtyp) > MTYPE_size_min(rhs_mtyp))
    rhs = WN_CreateCvtl(OPR_CVTL, Widen_mtype(rhs_mtyp), MTYPE_V,
                        MTYPE_size_min(rhs_mtyp), rhs);

  ret = WN_CreateExp2(opr, Widen_mtype(mtyp),
                      Widen_mtype(lhs_mtyp), lhs, rhs);
  return ret;
}

// Path64: for arithmetic on a pointer to a variable-length array, the
// run-time size of the pointee; NULL otherwise.
static WN *
Vla_pointee_size(WhirlBuilder *builder, QualType t1, QualType t2) {
  QualType types[2] = { t1, t2 };
  for (int i = 0; i < 2; i++) {
    if (const PointerType *ptr = types[i]->getAs<PointerType>()) {
      QualType pointee = ptr->getPointeeType();
      if (pointee->isArrayType() && pointee->isVariablyModifiedType())
        return builder->Emit_vla_size(pointee);
    }
  }
  return NULL;
}

// generate wn for BO_Add/BO_Sub/BO_AddAssign/BO_SubAssign
// (vla_size: see Vla_pointee_size)
// WHIRL may give an empty class size zero for base layout. Pointer
// arithmetic needs Clang's complete-object size, including explicit alignment.
static UINT64
Cxx_pointee_size(WhirlBuilder *builder, QualType lhs, QualType rhs) {
  if (!builder->Lang_CPP())
    return 0;
  QualType pointer = lhs->isPointerType() ? lhs : rhs;
  if (!pointer->isPointerType())
    return 0;
  QualType object = pointer->getPointeeType();
  if (!object->isRecordType() || object->isIncompleteType())
    return 0;
  return builder->Context()->getTypeSizeInChars(object).getQuantity();
}

static WN *
Gen_wn_for_add_and_sub(BinaryOperatorKind opcode, TY_IDX ty_idx, TY_IDX lhs_ty, TY_IDX rhs_ty,
                       WN *lhs, WN *rhs, WN *vla_size, UINT64 object_size) {
  Is_True((lhs != NULL && rhs != NULL),
          ("WN for Gen_wn_for_add_and_sub can not be NULL"));
  Is_True(ty_idx != (TY_IDX)0 && lhs_ty != (TY_IDX)0 && rhs_ty != (TY_IDX)0,
          ("TY for Gen_wn_for_add_and_sub can not be NULL"));
  Is_True(opcode == BO_Add || opcode == BO_AddAssign ||
          opcode == BO_Sub || opcode == BO_SubAssign,
          ("invalid opcode for Gen_wn_for_add_and_sub"));

  WN *ret = NULL;

  bool is_add = false;
  if (opcode == BO_Add || opcode == BO_AddAssign)
    is_add = true;

  // computing the difference between two pointers
  if (!is_add && TY_kind(lhs_ty) == KIND_POINTER &&
                 TY_kind(rhs_ty) == KIND_POINTER &&
                 TY_kind(ty_idx) == KIND_SCALAR) {
    TY_IDX ty = TY_pointed(lhs_ty);
    TYPE_ID mtyp = TY_mtype(ty_idx);
    WN *diff = WN_Sub(mtyp, lhs, rhs);
    // (two spellings of one VLA type can have different TY entries)
    if (vla_size)
      return WN_Div(mtyp, diff, vla_size);
    Is_True(TY_IDX_index(ty) == TY_IDX_index(TY_pointed(rhs_ty)),
            ("should point to the same type"));
    UINT64 element_size = TY_size(ty);
    if (object_size)
      element_size = object_size;
    // GNU void-pointer arithmetic uses a byte stride.
    if (element_size <= 1)
      return diff;

    WN *size = WN_Intconst(mtyp, element_size);
    return WN_Div(mtyp, diff, size);
  }

  // adjust offset for pointer
  if (TY_kind(ty_idx) == KIND_POINTER) {
    WN *base, *adjust;
    if (TY_kind(lhs_ty) == KIND_SCALAR) {
      adjust = lhs;
      base = rhs;
    } else if (TY_kind(rhs_ty) == KIND_SCALAR) {
      adjust = rhs;
      base = lhs;
    } else
      Is_True(false, ("unsupported whirl node"));

    Is_True(OPERATOR_is_expression(WN_operator(base)) &&
            MTYPE_is_integral(WN_rtype(base)) &&
            MTYPE_byte_size(WN_rtype(base)) == MTYPE_byte_size(Pointer_Mtype),
            ("bad whirl node or rtype"));

    TY_IDX pointed_ty = TY_pointed(ty_idx);
    // a fix for void pointed type: such as: (void *)c + 4
    // Empty C++ objects occupy at least their alignment even when the
    // layout TY has size zero for empty-base optimization.
    UINT64 ty_size = TY_mtype(pointed_ty) == MTYPE_V ? 1 : TY_size(pointed_ty);
    if (object_size)
      ty_size = object_size;
    // The index can be negative: extend it to the width of a pointer.
    if (WN_operator(adjust) != OPR_INTCONST &&
        MTYPE_byte_size(WN_rtype(adjust)) < MTYPE_byte_size(WN_rtype(base)))
      adjust = WN_Cvt(WN_rtype(adjust),
                      MTYPE_is_signed(WN_rtype(adjust)) ? MTYPE_I8 : MTYPE_U8,
                      adjust);
    if (vla_size) {
      lhs = base;
      rhs = WN_Mpy(WN_rtype(base), adjust, vla_size);
    } else
    if (WN_operator(adjust) != OPR_INTCONST) {
      WN *ofst = ty_size == 1 ? adjust
                              : WN_Mpy(WN_rtype(base), adjust,
                                       WN_Intconst(WN_rtype(base), ty_size));
      lhs = base;
      rhs = ofst;
      // fall through to generate binary operator
    } else {
      UINT64 ofst_value = WN_const_val(adjust) * ty_size;
      lhs = base;
      rhs = WN_Intconst(WN_rtype(base), ofst_value);
      // fall through to generate binary operator
    }
  }

  // A cast between int and unsigned generates no code, so the operand can have
  // the other signedness; only the type of the result says whether it wraps.
  TYPE_ID ret_mtyp = WN_rtype(lhs);
  if (TY_kind(ty_idx) == KIND_SCALAR) {
    TYPE_ID mtyp = TY_mtype(ty_idx);
    if (MTYPE_is_integral(mtyp) && MTYPE_is_integral(ret_mtyp) &&
        MTYPE_byte_size(mtyp) == MTYPE_byte_size(ret_mtyp))
      ret_mtyp = mtyp;
  }
  ret = is_add ?
        WN_Add(ret_mtyp, lhs, rhs) :
        WN_Sub(ret_mtyp, lhs, rhs);

  return ret;
}

Result
WhirlExprBuilder::ConvertCXXMFPFromFA(const UnaryOperator* expr, INT64 ofst) {
  const MemberPointerType *mpt = expr->getType()->getAs<MemberPointerType>();
  Is_True(mpt != NULL && mpt->isMemberFunctionPointer(),
          ("not member function pointer"));
  Is_True(expr->getOpcode() == UO_AddrOf &&
          isa<DeclRefExpr>(expr->getSubExpr()),
          ("not function decl ref"));
  Result r = ConvertExpr(expr);
  Is_True(r.isSym() && r.IsAddrOf() &&
          TY_kind(r.Ty()) == KIND_FUNCTION,
          ("not function type"));
  const Decl *decl = cast<DeclRefExpr>(expr->getSubExpr())->getDecl();
  Is_True(decl != NULL && isa<CXXMethodDecl>(decl),
          ("not cxx method decl"));
  ST *tmp_st = New_ST(CURRENT_SYMTAB);
  TY_IDX ty = _builder->TB().ConvertType(expr->getType());
  // TODO: have a unique mfp ty_idx
  Is_True(TY_kind(ty) == KIND_STRUCT &&
          TY_size(ty) == 2 * MTYPE_byte_size(Pointer_Mtype),
          ("not member function type"));
  ST_Init(tmp_st, Save_Unique_Str(".mpt.init"), CLASS_VAR,
          CURRENT_SYMTAB == GLOBAL_SYMTAB ? SCLASS_FSTATIC : SCLASS_AUTO,
          EXPORT_LOCAL, ty);
  const CXXMethodDecl *method = cast<CXXMethodDecl>(decl);
  WN *stid;
  // function address or offset in vtable
  if (method->isVirtual()) {
    // virtual function, store offset in vtable + 1 into first field
    ASTContext *ast_c = _builder->Context();
    ItaniumVTableContext *vt_ctx
        = cast<ItaniumVTableContext>(ast_c->getVTableContext());
    const clang::CXXDestructorDecl* dtor
        = dyn_cast<clang::CXXDestructorDecl>(method);
    UINT64 vofst;
    if (dtor)
      vofst = vt_ctx->getMethodVTableIndex(GlobalDecl(dtor, CXXDtorType::Dtor_Complete).getCanonicalDecl());
    else
      vofst = vt_ctx->getMethodVTableIndex(GlobalDecl(method).getCanonicalDecl());
    vofst *= MTYPE_byte_size(Pointer_Mtype);
    stid = WN_Stid(Pointer_Mtype, 0, tmp_st, ty,
                   WN_Intconst(Pointer_Mtype, vofst + 1), 1);
  }
  else {
    // non-virtual function, store function address to first field
    stid = WN_Stid(Pointer_Mtype, 0, tmp_st, ty,
                   r.GetRValue(), 1);
  }
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
  WN_Set_Linenum(stid, GetSrcPos());
  // store offset to this to second field
  stid = WN_Stid(MTYPE_I8, 8, tmp_st, ty,
                 WN_Intconst(MTYPE_I8, ofst), 2);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
  WN_Set_Linenum(stid, GetSrcPos());
  // generate mldid
  WN *mldid = WN_Ldid(MTYPE_M, 0, tmp_st, ty);
  return Result::nwNode(mldid, ty);
}

Result
WhirlExprBuilder::ConvertCXXMFPFromWhirl(WN *value, TY_IDX ty, INT64 ofst) {
  // TODO: have a unique mfp ty_idx
  Is_True(TY_kind(ty) == KIND_STRUCT &&
          TY_size(ty) == 2 * MTYPE_byte_size(Pointer_Mtype),
          ("not member function type"));
  // create a temp
  ST *tmp_st = New_ST(CURRENT_SYMTAB);
  ST_Init(tmp_st, Save_Unique_Str(".mpt.temp"), CLASS_VAR,
          CURRENT_SYMTAB == GLOBAL_SYMTAB ? SCLASS_FSTATIC : SCLASS_AUTO,
          EXPORT_LOCAL, ty);
  Set_ST_is_temp_var(tmp_st);
  // store to temp
  WN *stid = WN_Stid(MTYPE_M, 0, tmp_st, ty, value, 0);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
  WN_Set_Linenum(stid, GetSrcPos());
  // adjust offset
  WN *ldid = WN_Ldid(MTYPE_I8, 8, tmp_st, ty, 2);
  WN *add = WN_Add(MTYPE_I8,
                   WN_Ldid(MTYPE_I8, 8, tmp_st, ty, 2),
                   WN_Intconst(MTYPE_I8, ofst));
  stid = WN_Stid(MTYPE_I8, 8, tmp_st, ty, add, 2);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
  WN_Set_Linenum(stid, GetSrcPos());
  // generate mldid
  WN *mldid = WN_Ldid(MTYPE_M, 0, tmp_st, ty);
  return Result::nwNode(mldid, ty);
}

// compare member function pointer
Result
HandleBinaryOperatorForMemberFunctionPointer(BinaryOperatorKind opcode,
                                             TY_IDX ty_idx, TY_IDX lhs_ty, TY_IDX rhs_ty,
                                             WN *lhs, WN *rhs, SRCPOS spos) {
  Is_True(opcode == BO_EQ || opcode == BO_NE,
          ("wrong opcode"));
  Is_True(TY_kind(lhs_ty) == KIND_STRUCT &&
          TY_kind(rhs_ty) == KIND_STRUCT,
          ("ty is not struct"));
  Is_True(WN_rtype(lhs) == MTYPE_M &&
          WN_rtype(rhs) == MTYPE_M,
          ("not mtype m"));
  TYPE_ID mtyp = TY_mtype(ty_idx);
  WN *ret = NULL;

  if ((WN_operator(lhs) == OPR_LDID ||
       WN_operator(lhs) == OPR_ILOAD) &&
      (WN_operator(rhs) == OPR_LDID ||
       WN_operator(rhs) == OPR_ILOAD)) {
    // get the first element of lhs
    TYPE_ID lhs_mtyp = Pointer_Mtype;
    WN_set_rtype(lhs, Pointer_Mtype);
    WN_set_desc(lhs, Pointer_Mtype);
    WN_set_field_id(lhs, WN_field_id(lhs) + 1);
    // get the first element of rhs
    TYPE_ID rhs_mtyp = Pointer_Mtype;
    WN_set_rtype(rhs, Pointer_Mtype);
    WN_set_desc(rhs, Pointer_Mtype);
    WN_set_field_id(rhs, WN_field_id(rhs) + 1);

    // only compare the first element
    if (opcode == BO_EQ)
      ret = Gen_wn_for_cmp(OPR_EQ, mtyp,
                           lhs_mtyp, rhs_mtyp, lhs, rhs);
    else
      ret = Gen_wn_for_cmp(OPR_NE, mtyp,
                           lhs_mtyp, rhs_mtyp, lhs, rhs);
  } else {
    Is_True(WN_operator(lhs) == OPR_COMMA ||
            WN_operator(rhs) == OPR_COMMA,
            ("invalid wn"));
    WN *blk = WN_CreateBlock();
    // store lhs comma to temp
    if (WN_operator(lhs) == OPR_COMMA) {
      ST *temp = Gen_Temp_Symbol(lhs_ty, ".temp_save");
      WN *stid = WN_Stid(TY_mtype(lhs_ty), 0, temp, lhs_ty, lhs);
      WN_Set_Linenum(stid, spos);
      WN_INSERT_BlockLast(blk, stid);
      lhs = WN_Ldid(TY_mtype(lhs_ty), 0, temp, lhs_ty);
    }
    // store rhs comma to temp
    if (WN_operator(rhs) == OPR_COMMA) {
      ST *temp = Gen_Temp_Symbol(rhs_ty, ".temp_save");
      WN *stid = WN_Stid(TY_mtype(rhs_ty), 0, temp, rhs_ty, rhs);
      WN_Set_Linenum(stid, spos);
      WN_INSERT_BlockLast(blk, stid);
      rhs = WN_Ldid(TY_mtype(rhs_ty), 0, temp, rhs_ty);
    }
    TYPE_ID fld1_mtyp = Pointer_Mtype;
    TYPE_ID fld2_mtyp = MTYPE_I8;
    // get the first element of lhs
    WN *lhs_kid1 = WN_COPY_Tree(lhs);
    WN_set_rtype(lhs_kid1, fld1_mtyp);
    WN_set_desc(lhs_kid1, fld1_mtyp);
    WN_set_field_id(lhs_kid1, WN_field_id(lhs_kid1) + 1);
    // get the second element of lhs
    WN *lhs_kid2 = WN_COPY_Tree(lhs);
    WN_set_rtype(lhs_kid2, fld2_mtyp);
    WN_set_desc(lhs_kid2, fld2_mtyp);
    WN_set_field_id(lhs_kid2, WN_field_id(lhs_kid2) + 2);
    // get the first element of rhs
    WN *rhs_kid1 = WN_COPY_Tree(rhs);
    WN_set_rtype(rhs_kid1, fld1_mtyp);
    WN_set_desc(rhs_kid1, fld1_mtyp);
    WN_set_field_id(rhs_kid1, WN_field_id(rhs_kid1) + 1);
    // get the second element of rhs
    WN *rhs_kid2 = WN_COPY_Tree(rhs);
    WN_set_rtype(rhs_kid2, fld2_mtyp);
    WN_set_desc(rhs_kid2, fld2_mtyp);
    WN_set_field_id(rhs_kid2, WN_field_id(rhs_kid2) + 2);

    WN *wn = NULL;
    if (opcode == BO_EQ) {
      // check L1 == R2 && (L2 == R2 || L1 == 0)
      WN *cmp1 = WN_EQ(MTYPE_U4, lhs_kid1, rhs_kid1);
      WN *cmp2 = WN_EQ(MTYPE_U4, lhs_kid2, rhs_kid2);
      wn = WN_CAND(cmp1, WN_CIOR(cmp2,
                                 WN_EQ(MTYPE_U4, WN_COPY_Tree(lhs_kid1),
                                       WN_Intconst(fld1_mtyp, 0))));
    } else {
      // check L1 != R2 || (L2 != R2 && L1 != 0)
      WN *cmp1 = WN_NE(MTYPE_U4, lhs_kid1, rhs_kid1);
      WN *cmp2 = WN_NE(MTYPE_U4, lhs_kid2, rhs_kid2);
      wn = WN_CIOR(cmp1, WN_CAND(cmp2,
                                 WN_NE(MTYPE_U4, WN_COPY_Tree(lhs_kid1),
                                       WN_Intconst(fld1_mtyp, 0))));
    }
    ret = WN_CreateComma(OPR_COMMA, WN_rtype(wn), MTYPE_V, blk, wn);
  }
  return Result::nwNode(ret, ty_idx);
}

// update incomplete pointee ty
void
WhirlExprBuilder::Update_pointee_ty(QualType type, TY_IDX ty_idx) {
  if (TY_kind(ty_idx) == KIND_POINTER &&
      TY_is_incomplete(TY_pointed(ty_idx))) {
    if (type->isPointerType() || type->isReferenceType())
      _builder->TB().ConvertType(type->getPointeeType());
    else
      _builder->TB().ConvertType(type);
  }
}

// A comparison of two vectors (GCC's vector extension, which Clang's
// intrinsic headers use): each result element is all ones where the
// comparison holds and zero where not. Signed == and > on 128-bit integer
// vectors are one SSE2 instruction; the rest go element by element.
WN *
WhirlExprBuilder::ConvertVectorCompare(BinaryOperatorKind opcode, QualType rqt,
                                       QualType vqt, WN *lhs, WN *rhs) {
  TY_IDX rty = _builder->TB().ConvertType(rqt);
  TY_IDX vty = _builder->TB().ConvertType(vqt);
  const VectorType *vt = vqt->getAs<VectorType>();
  const VectorType *rvt = rqt->getAs<VectorType>();
  QualType eqt = vt->getElementType();
  TY_IDX ety = _builder->TB().ConvertType(eqt);
  TY_IDX rety = _builder->TB().ConvertType(rvt->getElementType());
#ifdef TARG_X8664
  if (TY_size(vty) == 16 && eqt->isSignedIntegerType() &&
      (opcode == BO_EQ || opcode == BO_GT || opcode == BO_LT)) {
    INTRINSIC iopc = INTRINSIC_NONE;
    switch (TY_size(ety)) {
    case 1: iopc = opcode == BO_EQ ? INTRN_PCMPEQB128 : INTRN_PCMPGTB128; break;
    case 2: iopc = opcode == BO_EQ ? INTRN_PCMPEQW128 : INTRN_PCMPGTW128; break;
    case 4: iopc = opcode == BO_EQ ? INTRN_PCMPEQD128 : INTRN_PCMPGTD128; break;
    }
    if (iopc != INTRINSIC_NONE) {
      if (opcode == BO_LT) {   // a < b is b > a
        WN *t = lhs;
        lhs = rhs;
        rhs = t;
      }
      WN *kids[2];
      kids[0] = WGEN_CreateParm(TY_mtype(vty), lhs, vty);
      kids[1] = WGEN_CreateParm(TY_mtype(vty), rhs, vty);
      WN *wn = WN_Create_Intrinsic(OPR_INTRINSIC_OP, TY_mtype(vty), MTYPE_V,
                                   iopc, 2, kids);
      return TY_mtype(vty) == TY_mtype(rty) ? wn : WN_Tas(TY_mtype(rty), rty, wn);
    }
  }
#endif
  OPERATOR opr;
  switch (opcode) {
  case BO_LT: opr = OPR_LT; break;
  case BO_GT: opr = OPR_GT; break;
  case BO_LE: opr = OPR_LE; break;
  case BO_GE: opr = OPR_GE; break;
  case BO_EQ: opr = OPR_EQ; break;
  default:    opr = OPR_NE; break;
  }
  WN *blk = WN_CreateBlock();
  SRCPOS pos = GetSrcPos();
  ST *sa = C2W_Vector_Temp(blk, vty, lhs, pos);
  ST *sb = C2W_Vector_Temp(blk, vty, rhs, pos);
  ST *res = C2W_Vector_Temp(blk, rty, NULL, pos);
  TYPE_ID emt = Mtype_comparison(TY_mtype(ety));
  TYPE_ID rmt = Mtype_comparison(TY_mtype(rety));
  for (unsigned k = 0; k < vt->getNumElements(); k++) {
    WN *cmp = WN_CreateExp2(opr, MTYPE_I4, emt, C2W_Vector_Elt(sa, ety, k),
                            C2W_Vector_Elt(sb, ety, k));
    WN *v = WN_Select(rmt, cmp, WN_Intconst(rmt, -1), WN_Intconst(rmt, 0));
    C2W_Vector_Set_Elt(blk, res, rety, k, v, pos);
  }
  return WGEN_CreateComma(TY_mtype(rty), blk, WN_Ldid(TY_mtype(rty), 0, res, rty));
}

// *, / and % on vectors of integers: the back end multiplies 16-bit
// elements (PMULLW) and, with SSE4.1, 32-bit ones (PMULLD); everything
// else, division included, goes element by element.
WN *
WhirlExprBuilder::ConvertIntVectorArith(BinaryOperatorKind opcode, QualType vqt,
                                        WN *lhs, WN *rhs) {
  TY_IDX vty = _builder->TB().ConvertType(vqt);
  const VectorType *vt = vqt->getAs<VectorType>();
  TY_IDX ety = _builder->TB().ConvertType(vt->getElementType());
#ifdef TARG_X8664
  if (opcode == BO_Mul && TY_size(vty) == 16) {
    INTRINSIC iopc = INTRINSIC_NONE;
    if (TY_size(ety) == 2)
      iopc = INTRN_PMULLW128;
    else if (TY_size(ety) == 4 &&
             _builder->Context()->getTargetInfo().hasFeature("sse4.1"))
      iopc = INTRN_PMULLD128;
    if (iopc != INTRINSIC_NONE) {
      WN *kids[2];
      kids[0] = WGEN_CreateParm(TY_mtype(vty), lhs, vty);
      kids[1] = WGEN_CreateParm(TY_mtype(vty), rhs, vty);
      return WN_Create_Intrinsic(OPR_INTRINSIC_OP, TY_mtype(vty), MTYPE_V,
                                 iopc, 2, kids);
    }
  }
#endif
  WN *blk = WN_CreateBlock();
  SRCPOS pos = GetSrcPos();
  ST *sa = C2W_Vector_Temp(blk, vty, lhs, pos);
  ST *sb = C2W_Vector_Temp(blk, vty, rhs, pos);
  ST *res = C2W_Vector_Temp(blk, vty, NULL, pos);
  TYPE_ID cmt = Mtype_comparison(TY_mtype(ety));
  for (unsigned k = 0; k < vt->getNumElements(); k++) {
    WN *a = C2W_Vector_Elt(sa, ety, k), *b = C2W_Vector_Elt(sb, ety, k);
    WN *v = opcode == BO_Mul ? WN_Mpy(cmt, a, b)
          : opcode == BO_Div ? WN_Div(cmt, a, b)
                             : WN_Binary(OPR_REM, cmt, a, b);
    C2W_Vector_Set_Elt(blk, res, ety, k, v, pos);
  }
  return WGEN_CreateComma(TY_mtype(vty), blk, WN_Ldid(TY_mtype(vty), 0, res, vty));
}

Result
WhirlExprBuilder::ConvertBinaryOperator(const BinaryOperator *expr, BOOL retv) {
  TRACE_FUNC();
  ST *st;
  WN *wn, *ret;

  Expr *lhs_expr = expr->getLHS();
  Expr *rhs_expr = expr->getRHS();

  QualType lhs_type = lhs_expr->getType();
  QualType rhs_type = rhs_expr->getType();
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  TY_IDX lhs_ty = _builder->TB().ConvertType(lhs_type);
  TY_IDX rhs_ty = _builder->TB().ConvertType(rhs_type);

  TYPE_ID mtyp = TY_mtype(ty_idx);
  TYPE_ID lhs_mtyp = TY_mtype(lhs_ty);
  TYPE_ID rhs_mtyp = TY_mtype(rhs_ty);
  RV rv = GetRV(expr, retv);
  SRCPOS spos = SetSrcPos(getLocation(expr));

  BinaryOperatorKind opcode = expr->getOpcode();
  if (opcode == BO_Comma && expr->getObjectKind() == OK_BitField) {
    // Keep the right operand's field layout with its lvalue.
    ConvertToNode(lhs_expr, Result::nwNone(), FALSE);
    return ConvertExpr(rhs_expr, Result::nwNone(), retv);
  }
  if (opcode == clang::BO_Assign) {
#ifdef TARG_X8664
    if (!_builder->Context()->getLangOpts().CPlusPlus && lhs_type->isAtomicType())
      return ConvertImplicitAtomicStore(lhs_expr, rhs_expr, retv);
#endif
    // assign is special, handle it here
    Result lhs_r = ConvertExpr(lhs_expr);
    Result rhs_r = Result::nwNone();
    SetSrcPos(getLocation(expr));
    if (lhs_type->isMemberPointerType() &&
        lhs_type->getAs<MemberPointerType>()->isMemberFunctionPointer() &&
        isa<UnaryOperator>(rhs_expr) &&
        cast<UnaryOperator>(rhs_expr)->getOpcode() == UO_AddrOf) {
      Is_True(rhs_type->isMemberPointerType() &&
              rhs_type->getAs<MemberPointerType>()->isMemberFunctionPointer(),
              ("rhs not member function pointer"));
      rhs_r = ConvertCXXMFPFromFA(cast<UnaryOperator>(rhs_expr), 0);
    }
    else {
      rhs_r = ConvertExpr(rhs_expr);
    }
    Result asgn = EmitAssignNode(lhs_r, rhs_r, ty_idx, rv);
    return asgn;
  }

  BOOL lhs_retv = opcode == clang::BO_Comma ? FALSE : TRUE;
  const bool short_circuit = opcode == clang::BO_LAnd || opcode == clang::BO_LOr;
  // The left operand always runs, but its temporaries are made inside the
  // expression: only their flags tell the EH cleanup which of them exist.
  ConditionalArm *lhs_arm = short_circuit ? new ConditionalArm(spos) : NULL;
  WN *lhs = ConvertToNode(lhs_expr, Result::nwNone(), lhs_retv);
  lhs = Get_real_wn(lhs, lhs_expr, lhs_ty);
  if (short_circuit) {
    WN *lhs_block = lhs_arm->Finish();
    delete lhs_arm;
    if (WN_first(lhs_block))
      lhs = WGEN_CreateComma(WN_rtype(lhs), lhs_block, lhs);
    else
      WN_Delete(lhs_block);
  }
  // Materializing a reference argument can emit stores and calls directly
  // into the current block. Keep those statements inside the RHS so they
  // execute only when the logical operator selects that operand.
  ST *rhs_guard = NULL;
  if (short_circuit) {
    rhs_guard = Create_tmp_sym(MTYPE_To_TY(MTYPE_I4), ".logical.rhs", spos);
    WN *init = WN_Stid(MTYPE_I4, 0, rhs_guard, ST_type(rhs_guard), WN_Intconst(MTYPE_I4, 0));
    WN_Set_Linenum(init, spos);
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), init);
    Push_conditional_temporary_guard(ST_st_idx(rhs_guard));
  }
  WN *rhs_block = short_circuit ? WhirlBlockUtil::nwBlock() : NULL;
  if (short_circuit) {
    WN *reached = WN_Stid(MTYPE_I4, 0, rhs_guard, ST_type(rhs_guard), WN_Intconst(MTYPE_I4, 1));
    WN_Set_Linenum(reached, spos);
    WN_INSERT_BlockLast(rhs_block, reached);
  }
  WN *rhs = ConvertToNode(rhs_expr, Result::nwNone(), TRUE);
  rhs = Get_real_wn(rhs, rhs_expr, rhs_ty);
  if (short_circuit) {
    WhirlBlockUtil::popCurrentBlock();
    Pop_conditional_temporary_guard();
    if (WN_first(rhs_block))
      rhs = WGEN_CreateComma(WN_rtype(rhs), rhs_block, rhs);
    else
      WN_Delete(rhs_block);
  }
  if (expr->isGLValue())
    ty_idx = Make_Pointer_Type(ty_idx);

  if ((opcode == BO_Add || opcode == BO_Sub) && lhs_type->isPointerType() &&
      Is_wide_integer(rhs_type)) {
    const QualType index_type = _builder->Context()->getPointerDiffType();
    rhs = Gen_wide_conversion(CK_IntegralCast, rhs_type, index_type, rhs);
    rhs_ty = _builder->TB().ConvertType(index_type);
  } else if (opcode == BO_Add && rhs_type->isPointerType() && Is_wide_integer(lhs_type)) {
    const QualType index_type = _builder->Context()->getPointerDiffType();
    lhs = Gen_wide_conversion(CK_IntegralCast, lhs_type, index_type, lhs);
    lhs_ty = _builder->TB().ConvertType(index_type);
    lhs_type = index_type;
  }

  if (Is_wide_integer(lhs_type) && (expr->isComparisonOp() ||
      opcode == BO_Add || opcode == BO_Sub || opcode == BO_Mul || opcode == BO_Div ||
      opcode == BO_Rem || opcode == BO_Shl || opcode == BO_Shr ||
      opcode == BO_And || opcode == BO_Or || opcode == BO_Xor))
    return Result::nwNode(Gen_wide_binary(opcode, lhs_type, rhs_type, lhs, rhs), ty_idx);

  // handle complex type
  if (expr->getType()->isComplexType()) {
    if (!lhs_type->isComplexType()) {
      // get zero value
      WN *zero = Gen_null_const(lhs_ty);
      lhs = WN_Binary(OPR_PAIR, mtyp, lhs, zero);
    } else if (!rhs_type->isComplexType()) {
      WN *zero = Gen_null_const(rhs_ty);
      rhs = WN_Binary(OPR_PAIR, mtyp, rhs, zero);
    }
  }
  if (lhs_type->isMemberPointerType() &&
      lhs_type->getAs<MemberPointerType>()->isMemberFunctionPointer() &&
      (opcode == clang::BO_EQ || opcode == clang::BO_NE)) {
    Is_True(rhs_type->isMemberPointerType(), ("not member pointer"));
    // compare member function pointer
    return HandleBinaryOperatorForMemberFunctionPointer(opcode, ty_idx,
                                                        lhs_ty, rhs_ty,
                                                        lhs, rhs, spos);
  }

  if (lhs_type->isVectorType() && expr->isComparisonOp())
    return Result::nwNode(ConvertVectorCompare(opcode, expr->getType(),
                                               lhs_type, lhs, rhs), ty_idx);

  switch (opcode) {
    case clang::BO_Add:
    case clang::BO_Sub:
    {
      Update_pointee_ty(lhs_type, lhs_ty);
      Update_pointee_ty(rhs_type, rhs_ty);
      ret = Gen_wn_for_add_and_sub(opcode, ty_idx, lhs_ty,
                                   rhs_ty, lhs, rhs,
                                   Vla_pointee_size(_builder, lhs_type, rhs_type),
                                   Cxx_pointee_size(_builder, lhs_type, rhs_type));
      break;
    }
    case clang::BO_Mul:
      if (lhs_type->isVectorType() &&
          lhs_type->getAs<VectorType>()->getElementType()->isIntegerType())
        ret = ConvertIntVectorArith(opcode, lhs_type, lhs, rhs);
      else
        ret = WN_Mpy(mtyp, lhs, rhs);
      break;
    case clang::BO_Div:
      if (lhs_type->isVectorType() &&
          lhs_type->getAs<VectorType>()->getElementType()->isIntegerType())
        ret = ConvertIntVectorArith(opcode, lhs_type, lhs, rhs);
      else
        ret = WN_Div(mtyp, lhs, rhs);
      break;
    case clang::BO_Rem:
      if (lhs_type->isVectorType())
        ret = ConvertIntVectorArith(opcode, lhs_type, lhs, rhs);
      else
        ret = WN_Binary(OPR_REM, mtyp, lhs, rhs);
      break;
    case clang::BO_Shl:
      ret = WN_Shl(mtyp, lhs, rhs);
      break;
    case clang::BO_Shr:
      if (MTYPE_signed(mtyp))
        ret = WN_Ashr(mtyp, lhs, rhs);
      else
        ret = WN_Lshr(mtyp, lhs, rhs);
      break;
    case clang::BO_LT:
      ret = Gen_wn_for_cmp(OPR_LT, mtyp,
                           lhs_mtyp, rhs_mtyp, lhs, rhs);
      break;
    case clang::BO_GT:
      ret = Gen_wn_for_cmp(OPR_GT, mtyp,
                           lhs_mtyp, rhs_mtyp, lhs, rhs);
      break;
    case clang::BO_LE:
      ret = Gen_wn_for_cmp(OPR_LE, mtyp,
                           lhs_mtyp, rhs_mtyp, lhs, rhs);
      break;
    case clang::BO_GE:
      ret = Gen_wn_for_cmp(OPR_GE, mtyp,
                           lhs_mtyp, rhs_mtyp, lhs, rhs);
      break;
    case clang::BO_EQ:
      ret = Gen_wn_for_cmp(OPR_EQ, mtyp,
                           lhs_mtyp, rhs_mtyp, lhs, rhs);
      break;
    case clang::BO_NE:
      ret = Gen_wn_for_cmp(OPR_NE, mtyp,
                           lhs_mtyp, rhs_mtyp, lhs, rhs);
      break;
    case clang::BO_And:
      ret = WN_Band(mtyp, lhs, rhs);
      break;
    case clang::BO_Xor:
      ret = WN_Bxor(mtyp, lhs, rhs);
      break;
    case clang::BO_Or:
      ret = WN_Bior(mtyp, lhs, rhs);
      break;
    case clang::BO_LAnd:
    case clang::BO_LOr:
    {
      lhs = Handle_cond_wn(lhs);
      rhs = Handle_cond_wn(rhs);

      if (opcode == BO_LAnd)
        ret = WN_CAND(lhs, rhs);
      else
        ret = WN_CIOR(lhs, rhs);
      if (WN_operator(ret) != OPR_CAND &&
          WN_operator(ret) != OPR_CIOR) {
        TYPE_ID ret_mtyp = WN_rtype(ret);
        ret = WN_NE(ret_mtyp, ret,
                    Gen_null_const(MTYPE_To_TY(ret_mtyp)));
      }
      break;
    }
    case clang::BO_Comma:
      // insert lhs to current block
      if (lhs) {
        if (WN_operator(lhs) == OPR_COMMA)
          lhs = WN_kid0(lhs);
        else if (OPERATOR_is_expression(WN_operator(lhs))) {
          lhs = WN_CreateEval(lhs);
          WN_Set_Linenum(lhs, GetSrcPos());
        }
        WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), lhs);
      }
      if (!rhs)
        return Result::nwNone();
      // insert rhs stmt to current block
      if (!OPERATOR_is_expression(WN_operator(rhs))) {
        WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(),
                            rhs);
        return Result::nwNone();
      }
      ret = rhs;
      break;
#if LLVM_VERSION_MAJOR >= 7
    case clang::BO_Cmp:
#endif
      Is_True(false, ("TODO: unsupported BO_Cmp/BO_PtrMemD"));
    case clang::BO_PtrMemD:
      {
        Is_True(TY_kind(ty_idx) == KIND_POINTER, ("not pointer type"));
        ret = WN_Add(Pointer_Mtype, lhs, rhs);
        Result r = Result::nwNode(ret, ty_idx);
        r.SetDeref();
        return r;
      }
      break;
    case clang::BO_PtrMemI:
      Is_True(TY_kind(ty_idx) == KIND_POINTER, ("not pointer type"));
      ret = WN_Add(Pointer_Mtype, lhs, rhs);
      break;
    default:
      Is_True(false, ("unsupport opcode for BinaryOperator"));
  }
  Result r = Result::nwNode(ret, ty_idx);
  return r;
}

void
WhirlExprBuilder::SetCallParm(const clang::CallExpr *expr, WN *wn, int &start_offset) {
  int parm_idx = start_offset;
  const FunctionDecl *callee = expr->getDirectCallee();
  for (const Expr *args : expr->arguments()) {
    int i = parm_idx - start_offset;
    WN *arg_wn;
    TY_IDX arg_ty_idx = _builder->TB().ConvertType(args->getType());
    if (i == 0 && isa<CXXOperatorCallExpr>(expr) && callee &&
        isa<CXXMethodDecl>(callee) && !cast<CXXMethodDecl>(callee)->isStatic() &&
        !args->isGLValue()) {
      // the object of a member operator call (C()(x)) is a prvalue: it
      // is passed as 'this', the address of a temporary holding it
      Result r = ConvertExpr(args);
      ST *obj_st;
      if (r.isSym() && !r.IsRef() && !r.IsDeref() && !r.FieldId())
        obj_st = ST_ptr(r.Sym());
      else {
        obj_st = Create_tmp_sym(arg_ty_idx, ".opobj", GetSrcPos());
        WN *val = r.GetRValue();
        // A derived-to-base cast of a prvalue already denotes the base
        // subobject's address; copy its value into the operator temporary.
        if (TY_kind(r.Ty()) == KIND_POINTER && !args->getType()->isPointerType())
          val = WN_Iload(TY_mtype(arg_ty_idx), 0, arg_ty_idx, val);
        WN *stid = WN_Stid(TY_mtype(arg_ty_idx), 0, obj_st, arg_ty_idx, val);
        WN_Set_Linenum(stid, GetSrcPos());
        WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
      }
      Set_ST_addr_saved(obj_st);
      arg_wn = WN_Lda(Pointer_Mtype, 0, obj_st);
      arg_ty_idx = Make_Pointer_Type(arg_ty_idx);
    }
    else if (WhirlTypeBuilder::IsIndirectArgument(args->getType()) && !args->isGLValue()) {
      Result arg = ConvertExpr(args);
      arg_wn = arg.GetLValue();
      arg_ty_idx = Make_Pointer_Type(arg_ty_idx);
    }
    else {
      arg_wn = ConvertToNode(args);
      if (args->isGLValue())
        arg_ty_idx = Make_Pointer_Type(arg_ty_idx);
    }

    // if parm is a function call, insert call wn into current block
    // and then generate ldid wn from WN_kid0 of call wn.
    if (WN_operator(arg_wn) == OPR_CALL) {
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), arg_wn);
      WN *node = WN_kid0(WN_kid0(arg_wn));
      Is_True(WN_operator(node) == OPR_LDA, ("invalid whirl node"));
      ST *tmp_st = WN_st(node);
      TY_IDX tmp_ty = ST_type(tmp_st);
      arg_wn = WN_Ldid(TY_mtype(tmp_ty), 0, tmp_st, tmp_ty);
    } else if (WN_operator(arg_wn) == OPR_ICALL) {
      WN *blk = WN_CreateBlock();
      WN_INSERT_BlockLast(blk, arg_wn);
      WN *ret = WN_Ldid(TY_mtype(arg_ty_idx), -1, Return_Val_Preg, arg_ty_idx);
      arg_wn = WGEN_CreateComma(WN_rtype(ret), blk, ret);
    }

    Is_True(arg_ty_idx != (TY_IDX) 0 && arg_wn != NULL, ("arg is null"));

    TYPE_ID arg_mtype = TY_mtype(arg_ty_idx);
    if (arg_mtype == MTYPE_M)
      arg_mtype = WN_rtype(arg_wn);
    WN *parm = WGEN_CreateParm(Mtype_comparison(arg_mtype), arg_wn, arg_ty_idx);
    WN_kid(wn, parm_idx++) = parm;
  }
  start_offset = parm_idx;
}

// handle Base of MemberExpr
// this function will be called by ConvertCallExpr
void
WhirlExprBuilder::EmitCallee(const Expr *expr) {
  expr = expr->IgnoreParens();
  if (const ImplicitCastExpr *cast_expr = dyn_cast<ImplicitCastExpr>(expr)) {
    if (cast_expr->getCastKind() == CK_FunctionToPointerDecay ||
        cast_expr->getCastKind() == CK_BuiltinFnToFnPtr)
      EmitCallee(cast_expr->getSubExpr());
  } else if (const MemberExpr *mem_expr = dyn_cast<MemberExpr>(expr)) {
    if (isa<FunctionDecl>(mem_expr->getMemberDecl())) {
      // emit code to compute the specified expression, ignoring the result
      WN *ret = ConvertToNode(mem_expr->getBase());
      if (OPERATOR_is_expression(WN_operator(ret)))
        ret = WN_CreateEval(ret);
      WN_Set_Linenum(ret, GetSrcPos());
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), ret);
    }
  }
}

// Whether a call of the virtual method MD on the object BASE always reaches MD
// itself, so that it needs no vtable lookup: nothing can override MD, or BASE
// names a complete object rather than a pointer or reference to one. These are
// the cases of Clang's CanDevirtualizeMemberFunctionCall, less those where the
// call reaches another method than MD.
static bool
Is_direct_virtual_call(const Expr *base, const CXXMethodDecl *md) {
  if (md->isPure())
    return false;
  if (md->hasAttr<FinalAttr>() || md->getParent()->hasAttr<FinalAttr>())
    return true;
  base = base->getBestDynamicClassTypeExpr();
  const CXXRecordDecl *record = base->getType()->getAsCXXRecordDecl();
  if (record == NULL)  // a pointer
    return false;
  const CXXMethodDecl *target = md->getCorrespondingMethodInClass(record);
  if (target == NULL || target->getCanonicalDecl() != md->getCanonicalDecl())
    return false;
  if (base->isRValue())
    return true;
  const ValueDecl *object = NULL;
  if (const DeclRefExpr *ref = dyn_cast<DeclRefExpr>(base))
    object = dyn_cast<VarDecl>(ref->getDecl());
  else if (const MemberExpr *member = dyn_cast<MemberExpr>(base))
    object = member->getMemberDecl();
  // a reference's own type is not a record type
  return object != NULL && object->getType()->isRecordType();
}

Result
WhirlExprBuilder::ConvertCallExpr(const CallExpr *expr, BOOL retv, Result dest) {
  TRACE_FUNC();
  const FunctionDecl *callee = expr->getDirectCallee();
  WN *call_wn = NULL;
  WN *ld_wn = NULL;
  TY_IDX ret_ty_idx;
  TY_IDX result_type = _builder->TB().ConvertType(expr->getType());
  const bool memory_result = !expr->isGLValue() && TY_return_in_mem(result_type);
  Result result_object = dest;
  if (memory_result && result_object.isNone()) {
    ST *object = Create_tmp_sym(result_type, ".call_result", GetSrcPos());
    result_object = Result::nwSym(ST_st_idx(object), result_type);
  }

  // generate parm for implicit object
  const auto *cxx_call_expr = dyn_cast<CXXMemberCallExpr>(expr);
  const Expr *impl_obj = cxx_call_expr ? cxx_call_expr->getImplicitObjectArgument() : NULL;
  UINT num_args = expr->getNumArgs();
  num_args = impl_obj ? num_args + 1 : num_args;
  if (memory_result) ++num_args;

  // check if MemberExpr is Arrow
  bool mem_expr_is_arrow = false;
  if (cxx_call_expr) {
    const MemberExpr *mem_expr =
      dyn_cast<MemberExpr>(cxx_call_expr->getCallee()->ignoreParenBaseCasts());
    Is_True(mem_expr, ("invalid MemberExpr"));
    if (mem_expr->isArrow())
      mem_expr_is_arrow = true;
  } else {
    EmitCallee(expr->getCallee());
  }

  // a + b, a(b), a[b]... with a virtual operator
  const CXXMethodDecl *virtual_operator = NULL;
  if (isa<CXXOperatorCallExpr>(expr) && callee != NULL) {
    const CXXMethodDecl *method = dyn_cast<CXXMethodDecl>(callee);
    if (method && method->isVirtual() &&
        !Is_direct_virtual_call(expr->getArg(0), method))
      virtual_operator = method;
  }

  bool indirect_call = false;
  if (callee != NULL) {
    // defer method expr if not exist
    if (isa<CXXMethodDecl>(callee)) {
      const CXXMethodDecl *cxx_callee = cast<CXXMethodDecl>(callee);
      if (cxx_callee->isTrivial() &&
          (cxx_callee->isCopyAssignmentOperator() ||
           cxx_callee->isMoveAssignmentOperator())) {
        Is_True(impl_obj && num_args == 2,
                ("wrong arg num for copy/move assignment"));
        if (cxx_callee->getParent()->isEmpty())
          return ConvertEmptyAssignment(impl_obj, expr->getArg(0), retv);
        Result lhs = ConvertExpr(impl_obj);
        Result rhs = ConvertExpr(expr->getArg(0));
        TY_IDX ty = _builder->TB().ConvertType(expr->getType());
        // the following codes are needed for copy/move assignment:
        // set deref flag for lhs if it is RValue
        // and get rvalue for rhs
        if (isa<CXXMemberCallExpr>(expr)) {
          if (lhs.IsRValue())
            lhs.SetDeref();
          rhs = rhs.ConvertToRValue(ty);
        }

        RV rv = GetRV(expr, retv);
        return EmitAssignNode(lhs, rhs, ty, rv);
      }
      else if (cxx_callee->isTrivial() && isa<CXXDestructorDecl>(callee)) {
        if (impl_obj) ConvertToNode(impl_obj, Result::nwNone(), FALSE);
        return Result::nwNone();
      }
      Is_True(!cxx_callee->isTrivial(), ("callee is trivial"));
    }

    unsigned builtin_id = callee->getBuiltinID();
    if (builtin_id != 0) {
      Result r = ConvertBuiltinExpr(expr, callee, builtin_id, retv);
      if (r.isNode())
        return r;
      // fall through to generate normal call
    }

    if (const CXXDestructorDecl *dtor = dyn_cast<CXXDestructorDecl>(callee)) {
      if (dtor->getParent()->hasTrivialDestructor()) {
        if (impl_obj) ConvertToNode(impl_obj, Result::nwNone(), FALSE);
        return Result::nwNone();
      }
    }

    if (virtual_operator) {
      TY_IDX func_ty = _builder->TB().ConvertType(callee->getType().getTypePtr(), FALSE,
                         virtual_operator->getParent()->getTypeForDecl());
      ret_ty_idx = result_type;
      if (expr->isGLValue())
        ret_ty_idx = Make_Pointer_Type(ret_ty_idx);
      call_wn = WN_Icall(retv && !memory_result ? TY_mtype(ret_ty_idx) : MTYPE_V, MTYPE_V,
                         num_args + 1, func_ty);
    } else {
      GlobalDecl gd = GetGlobalDecl(callee);
      ST_IDX ce_st = _builder->Get_func_st(gd);
      Is_True(ce_st != ST_IDX_ZERO, ("bad st"));

      // get right return type from callee type
      ret_ty_idx = TY_ret_type(ST_pu_type(ce_st));
      call_wn = WN_Create(OPR_CALL, retv && !memory_result ? TY_mtype(ret_ty_idx) : MTYPE_V, MTYPE_V, num_args);
      WN_st_idx(call_wn) = ce_st;
    }
    WN_Set_Linenum(call_wn, SetSrcPos(getLocation(expr)));
    WN_Set_Call_Default_Flags(call_wn);
    if (virtual_operator)
      WN_Set_Call_Is_Virtual(call_wn);
    if (!_builder->DeclBuilder().Call_nothrow(callee))
      Mark_call_region(call_wn);
  } else {
    indirect_call = true;
    const Expr *ind_callee = expr->getCallee();
    ld_wn = ConvertToNode(ind_callee);
    if (ld_wn == NULL) {
      Is_True(ind_callee->getStmtClass() == Expr::CXXPseudoDestructorExprClass,
              ("not CXXPseudoDestructorExpr"));
      return Result::nwNone();
    }
    Is_True(OPERATOR_is_expression(WN_operator(ld_wn)) &&
            WN_rtype(ld_wn) == Pointer_Mtype, ("invalid wn"));

    QualType func_type;
    if (auto ptrType = ind_callee->getType()->getAs<PointerType>()) {
      func_type = ptrType->getPointeeType();
    } else {
      func_type = ind_callee->getType();
    }
    Is_True(func_type->isFunctionType(), ("invalid function type"));
    TY_IDX rty = _builder->TB().ConvertType(func_type);
    ret_ty_idx = _builder->TB().ConvertType(expr->getType());
    if (expr->isGLValue())
      ret_ty_idx = Make_Pointer_Type(ret_ty_idx);
    call_wn = WN_Icall(retv && !memory_result ? TY_mtype(ret_ty_idx) : MTYPE_V, MTYPE_V,
                       num_args + 1, rty);
    WN_Set_Linenum(call_wn, SetSrcPos(getLocation(expr)));
    WN_Set_Call_Default_Flags(call_wn);
    if (!_builder->DeclBuilder().Call_nothrow(expr->getCalleeDecl()))
      Mark_call_region(call_wn);
  }
  Is_True(call_wn != NULL, ("missing call whirl node"));

  int  parm_idx = 0;
  if (memory_result) {
    WN *address = result_object.GetLValue();
    WN_kid(call_wn, parm_idx++) = WGEN_CreateParm(Pointer_Mtype, address,
                                                 Make_Pointer_Type(result_type));
  }
  if(impl_obj) {
    Result r = ConvertExpr(impl_obj);
    WN *impl_node = impl_obj->getType()->isPointerType()
                        ? r.GetRValue() : r.GetLValue();
    TY_IDX ty_idx = _builder->TB().ConvertType(impl_obj->getType());
    if (WN_rtype(impl_node) == MTYPE_M) {
      // A member call can use a record returned in registers as its object.
      // Materialize that value so the implicit this argument is an address.
      WN *store = WGEN_StidTemp(ty_idx, impl_node, ".member_object");
      WN_Set_Linenum(store, GetSrcPos());
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), store);
      impl_node = WN_Lda(Pointer_Mtype, 0, WN_st(store));
    }
    if (TY_kind(ty_idx) != KIND_POINTER) {
      Is_True(TY_kind(ty_idx) == KIND_STRUCT, ("ty is not struct"));
      ty_idx = Make_Pointer_Type(ty_idx);
    }
    else {
      Is_True(TY_kind(TY_pointed(ty_idx)) == KIND_STRUCT, ("ty pointee is not struct"));
    }
    WN *impl_parm = WGEN_CreateParm(Mtype_comparison(TY_mtype(ty_idx)), impl_node, ty_idx);
    WN_kid(call_wn, parm_idx++) = impl_parm;
  }

  SetCallParm(expr, call_wn, parm_idx);

  // handle indirect call
  if (indirect_call) {
    WN_kid(call_wn, parm_idx) = ld_wn;
  }
  if (virtual_operator) {
    // The object is both the this argument and the source of the vtable
    // pointer: save its address so that it is evaluated once.
    WN *this_parm = WN_kid(call_wn, memory_result ? 1 : 0);
    TY_IDX this_ty = WN_ty(this_parm);
    WN *save = WGEN_StidTemp(this_ty, WN_kid0(this_parm), ".virtual_object");
    WN_Set_Linenum(save, GetSrcPos());
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), save);
    WN *object = WN_Ldid(Pointer_Mtype, WN_offset(save), WN_st(save), this_ty);
    WN_kid0(this_parm) = object;
    ItaniumVTableContext *vtables =
      cast<ItaniumVTableContext>(_builder->Context()->getVTableContext());
    UINT64 slot = vtables->getMethodVTableIndex(GlobalDecl(virtual_operator).getCanonicalDecl());
    WN *vptr = WN_Iload(Pointer_Mtype, 0, this_ty, WN_COPY_Tree(object), 0);
    WN_kid(call_wn, num_args) =
      WN_Iload(Pointer_Mtype, slot * MTYPE_byte_size(Pointer_Mtype),
               WN_ty(call_wn), vptr, 0);
  }

  if (memory_result) {
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), call_wn);
    return retv ? result_object : Result::nwNone();
  }

  if (retv && !expr->getType()->isVoidType()) {
    ret_ty_idx = _builder->TB().ConvertType(expr->getType());
    TY_IDX ret_obj_idx = ret_ty_idx;
    if (expr->isGLValue())
      ret_ty_idx = Make_Pointer_Type(ret_ty_idx);
    TYPE_ID ret_ty = TY_mtype(ret_ty_idx);
    WN *blk = WN_CreateBlock();
    WN_INSERT_BlockLast(blk, call_wn);
    WN *ret = WN_Ldid(TY_mtype(ret_ty_idx), -1, Return_Val_Preg, ret_ty_idx);
    WN *comma = WGEN_CreateComma(WN_rtype(ret), blk, ret);

    Result r = Result::nwNode(comma, ret_ty_idx);
    if (!expr->isGLValue())
      r.SetRValue();
    else
      r.SetRef();
    return r;
  }
  else {
    return Result::nwNode(call_wn, 0);
  }
}

Result
WhirlExprBuilder::ConvertChooseExpr(const ChooseExpr *expr) {
  TRACE_FUNC();
  return ConvertExpr(expr->getChosenSubExpr());
}

Result
WhirlExprBuilder::ConvertConvertVectorExpr(const ConvertVectorExpr *expr) {
  WN *src = ConvertToNode(expr->getSrcExpr());
  Is_True(src && OPERATOR_is_expression(WN_operator(src)),
          ("bad src wn"));
  // Converts each element's value (int <-> float as well), unlike a cast
  // of the bits.
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  QualType src_qt = expr->getSrcExpr()->getType();
  const VectorType *svt = src_qt->getAs<VectorType>();
  const VectorType *dvt = expr->getType()->getAs<VectorType>();
  Is_True(svt && dvt && svt->getNumElements() == dvt->getNumElements(),
          ("bad __builtin_convertvector"));
  TY_IDX sty = _builder->TB().ConvertType(src_qt);
  TY_IDX sety = _builder->TB().ConvertType(svt->getElementType());
  TY_IDX dety = _builder->TB().ConvertType(dvt->getElementType());
  WN *blk = WN_CreateBlock();
  SRCPOS pos = GetSrcPos();
  ST *s = C2W_Vector_Temp(blk, sty, src, pos);
  ST *d = C2W_Vector_Temp(blk, ty_idx, NULL, pos);
  for (unsigned k = 0; k < svt->getNumElements(); k++)
    C2W_Vector_Set_Elt(blk, d, dety, k,
                       WN_Type_Conversion(C2W_Vector_Elt(s, sety, k),
                                          TY_mtype(dety)), pos);
  WN *val = WN_Ldid(TY_mtype(ty_idx), 0, d, ty_idx);
  return Result::nwNode(WGEN_CreateComma(TY_mtype(ty_idx), blk, val), ty_idx);
}

// x op= v, ++x, x++ (and --) on an _Atomic integer lvalue: one atomic
// read-modify-write (lock add/xadd/cmpxchg...), as Clang's own code
// generator makes it. Returns NULL when the operation has no such form
// (other operators, pointers, other sizes); the caller then does it
// non-atomically.
WN *
WhirlExprBuilder::Gen_atomic_rmw(const Expr *lhs, const Expr *rhs, int op,
                                 bool post, BOOL retv) {
  QualType at = lhs->getType();
  if (!at->isAtomicType())
    return NULL;
  QualType vt = at->getAs<AtomicType>()->getValueType();
  if (!vt->isIntegerType())
    return NULL;
  TY_IDX ty = _builder->TB().ConvertType(vt);
  UINT size = TY_size(ty);
  if (size != 4 && size != 8)
    return NULL;
  INTRINSIC i4;
  switch (op) {
  case BO_AddAssign: i4 = post ? INTRN_FETCH_AND_ADD_I4 : INTRN_ADD_AND_FETCH_I4; break;
  case BO_SubAssign: i4 = post ? INTRN_FETCH_AND_SUB_I4 : INTRN_SUB_AND_FETCH_I4; break;
  case BO_AndAssign: i4 = INTRN_AND_AND_FETCH_I4; break;
  case BO_OrAssign:  i4 = INTRN_OR_AND_FETCH_I4; break;
  case BO_XorAssign: i4 = INTRN_XOR_AND_FETCH_I4; break;
  default: return NULL;
  }
  TYPE_ID mty = TY_mtype(ty);
  WN *addr = ConvertExpr(lhs).GetLValue();
  WN *val = rhs ? WN_Type_Conversion(ConvertToNode(rhs), mty)
                : WN_Intconst(mty, 1);
  TY_IDX pty = Make_Pointer_Type(ty);
  WN *kids[2];
  kids[0] = WGEN_CreateParm(Pointer_Mtype, addr, pty);
  kids[1] = WGEN_CreateParm(mty, val, ty);
  WN *call = WN_Create_Intrinsic(OPR_INTRINSIC_CALL, mty, MTYPE_V,
                                 Sync_Intrinsic_For_Size(i4, size), 2, kids);
  WN_Set_Linenum(call, GetSrcPos());
  if (!retv)
    return call;
  WN *blk = WN_CreateBlock();
  WN_INSERT_BlockLast(blk, call);
  WN *stid = WGEN_StidTemp(ty, WN_Ldid(mty, -1, Return_Val_Preg, ty),
                           "atomic.ret");
  WN_INSERT_BlockLast(blk, stid);
  WN_Set_Linenum(stid, GetSrcPos());
  WN *ldid = WN_Ldid(mty, WN_offset(stid), WN_st(stid), ty);
  return WGEN_CreateComma(Mtype_comparison(mty), blk, ldid);
}

WN *
WhirlExprBuilder::Gen_compound_value(const CompoundAssignOperator *expr, WN *lhs, WN *rhs) {
  QualType result = expr->getType();
  if (const auto *atomic = result->getAs<AtomicType>())
    result = atomic->getValueType();
  const QualType compute = expr->getComputationLHSType();
  const QualType rhs_type = expr->getRHS()->getType();
  if (Is_wide_integer(compute)) {
    const auto op = BinaryOperator::getOpForCompoundAssignment(expr->getOpcode());
    if (!Is_wide_integer(result))
      lhs = Gen_wide_conversion(CK_IntegralCast, result, compute, lhs);
    QualType operand_type = rhs_type;
    if (op != BO_Shl && op != BO_Shr && !Is_wide_integer(rhs_type)) {
      rhs = Gen_wide_conversion(CK_IntegralCast, rhs_type, compute, rhs);
      operand_type = compute;
    }
    WN *value = Gen_wide_binary(op, compute, operand_type, lhs, rhs);
    return Is_wide_integer(result) ? value :
           Gen_wide_conversion(CK_IntegralCast, compute, result, value);
  }

  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  TYPE_ID mtyp = TY_mtype(ty_idx);

  TY_IDX compute_ty = _builder->TB().ConvertType(expr->getComputationLHSType());
  TYPE_ID comp_mtyp = TY_mtype(compute_ty);

  TY_IDX lhs_ty = _builder->TB().ConvertType(expr->getLHS()->getType());
  TY_IDX rhs_ty = _builder->TB().ConvertType(expr->getRHS()->getType());

  WN *cvt_lhs = Is_wide_integer(result)
    ? Gen_wide_conversion(compute->isRealFloatingType() ? CK_IntegralToFloating : CK_IntegralCast,
                           result, compute, lhs)
    : WN_Type_Conversion(lhs, comp_mtyp);

  // check if need convert for rhs
  TYPE_ID rhs_mtyp = TY_mtype(rhs_ty);
  if (MTYPE_is_complex(comp_mtyp) && !MTYPE_is_complex(rhs_mtyp)) {
    // check if scalar -> complex convert
    Is_True(Mtype_complex_to_real(comp_mtyp) == rhs_mtyp,
            ("invalid scalar to complex convert"));
    rhs = WN_Binary(OPR_PAIR, comp_mtyp,
                    rhs,
                    WN_Floatconst(rhs_mtyp, 0.0));
  }
  else {
    rhs = Is_wide_integer(rhs_type)
      ? Gen_wide_conversion(compute->isRealFloatingType() ? CK_IntegralToFloating : CK_IntegralCast,
                             rhs_type, compute, rhs)
      : WN_Type_Conversion(rhs, comp_mtyp);
  }

  WN *wn = NULL;
  BinaryOperatorKind opcode = expr->getOpcode();

  switch (opcode) {
  case BO_MulAssign:
    wn = WN_Mpy(comp_mtyp, cvt_lhs, rhs);
    break;
  case BO_DivAssign:
    wn = WN_Div(comp_mtyp, cvt_lhs, rhs);
    break;
  case BO_RemAssign: {
    wn = WN_Binary(OPR_REM, comp_mtyp, cvt_lhs, rhs);
    break;
  }
  case BO_ShlAssign:
    wn = WN_Shl(comp_mtyp, cvt_lhs, rhs);
    break;
  case BO_ShrAssign:
    wn = WN_Binary(MTYPE_signed(comp_mtyp)? OPR_ASHR : OPR_LSHR,
                   comp_mtyp, cvt_lhs, rhs);
    break;
  case BO_AddAssign:
  case BO_SubAssign:
  {
    Update_pointee_ty(expr->getLHS()->getType(), lhs_ty);
    Update_pointee_ty(expr->getRHS()->getType(), rhs_ty);
    wn = Gen_wn_for_add_and_sub(opcode, compute_ty, lhs_ty,
                                rhs_ty, cvt_lhs, rhs,
                                Vla_pointee_size(_builder,
                                                 expr->getLHS()->getType(),
                                                 expr->getRHS()->getType()),
                                Cxx_pointee_size(_builder, expr->getLHS()->getType(),
                                                 expr->getRHS()->getType()));
    break;
  }
  case BO_AndAssign:
    wn = WN_Band(comp_mtyp, cvt_lhs, rhs);
    break;
  case BO_XorAssign:
    wn = WN_Bxor(comp_mtyp, cvt_lhs, rhs);
    break;
  case BO_OrAssign:
    wn = WN_Bior(comp_mtyp, cvt_lhs, rhs);
    break;
  default:
    Is_True(false, ("invalid compound assignment type"));
  }

  if (result->isBooleanType())
    return WN_NE(WN_rtype(wn), wn, Gen_null_const(compute_ty));
  if (Is_wide_integer(result))
    return Gen_wide_conversion(compute->isRealFloatingType() ? CK_FloatingToIntegral : CK_IntegralCast,
                               compute, result, wn);
  return WN_Type_Conversion(wn, mtyp);
}

Result
WhirlExprBuilder::ConvertCompoundAssignOperator(const CompoundAssignOperator *expr, BOOL retv) {
  TRACE_FUNC();
#ifdef TARG_X8664
  if (!_builder->Context()->getLangOpts().CPlusPlus && expr->getLHS()->getType()->isAtomicType())
    return ConvertImplicitAtomicUpdate(expr->getLHS(), expr->getRHS(), expr,
                                       false, false, retv);
#endif
  if (WN *rmw = Gen_atomic_rmw(expr->getLHS(), expr->getRHS(),
                               expr->getOpcode(), false, retv))
    return Result::nwNode(rmw, _builder->TB().ConvertType(expr->getType()));

  const TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  Result lhs_r = ConvertExpr(expr->getLHS());
  if (lhs_r.IsWideBitFieldLValue()) {
    WN *block = WN_CreateBlock();
    Result saved = SaveWideBitFieldBase(lhs_r, block);
    WN *old = saved.ConvertToRValue(ty_idx).GetRValue();
    WN *rhs = ConvertToNode(expr->getRHS());
    WN *value = Gen_compound_value(expr, old, rhs);
    return EmitWideBitFieldAssignment(saved, block, value, GetRV(expr, retv));
  }
  if (lhs_r.isNode() && WN_hasReturnValueLDID(lhs_r.Node())) {
    WN *lhs_wn = Handle_expr_for_copy(WhirlBlockUtil::getCurrentBlock(),
                                      lhs_r.Node(), lhs_r.Ty(), GetSrcPos());
    if (lhs_wn != lhs_r.Node()) {
      UINT32 fid_id = lhs_r.FieldId();
      lhs_r = Result::nwNode(lhs_wn, lhs_r.Ty());
      lhs_r.SetFieldId(fid_id);
     }
  }
  Result lhs_rhs_r = lhs_r.ConvertToRValue(ty_idx);
  WN *lhs = lhs_rhs_r.GetRValue();
  WN *rhs = ConvertToNode(expr->getRHS());

  if (lhs_r.isNode())
    lhs_r.SetNode(WN_COPY_Tree_Without_Commas(lhs_r.Node()));
  WN *value = Gen_compound_value(expr, lhs, rhs);
  SetSrcPos(getLocation(expr));
  RV rv = GetRV(expr, retv);
  Result asgn = EmitAssignNode(lhs_r, Result::nwNode(value, ty_idx), ty_idx, rv);
  return asgn;
}

#ifdef TARG_X8664
static WN *Atomic_temp_address(ST *temp) {
  Set_ST_addr_saved(temp);
  return WN_Lda(Pointer_Mtype, 0, temp);
}

static void Append_atomic_stmt(WN *block, WN *stmt, SRCPOS pos) {
  WN_Set_Linenum(stmt, pos);
  WN_INSERT_BlockLast(block, stmt);
}

Result
WhirlExprBuilder::ConvertImplicitAtomicLoad(const Expr *expr) {
  const QualType storage = expr->getType();
  const QualType value = storage->castAs<AtomicType>()->getValueType();
  const TY_IDX ty = _builder->TB().ConvertType(value);
  if (TY_size(ty) != _builder->Context()->getTypeSizeInChars(value).getQuantity()) {
    ErrMsg(EC_Unimplemented_Feature, "atomic load with unsupported type representation");
    return Result::nwNone();
  }
  WN *address = ConvertExpr(expr).GetLValue();
  ST *temp = Gen_Temp_Symbol(ty, ".atomic.load");
  WN *block = WN_CreateBlock();
  WN_INSERT_BlockLast(block, Gen_atomic_runtime_call(storage, PSCRT_ATOMIC_LOAD, address,
                                                     NULL, Atomic_temp_address(temp), NULL));
  WN *result = WN_Ldid(TY_mtype(ty), 0, temp, ty);
  return Result::nwNode(WGEN_CreateComma(WN_rtype(result), block, result), ty);
}

Result
WhirlExprBuilder::ConvertImplicitAtomicStore(const Expr *lhs, const Expr *rhs, BOOL retv) {
  const QualType storage = lhs->getType();
  const QualType value = storage->castAs<AtomicType>()->getValueType();
  const TY_IDX ty = _builder->TB().ConvertType(value);
  if (TY_size(ty) != _builder->Context()->getTypeSizeInChars(value).getQuantity()) {
    ErrMsg(EC_Unimplemented_Feature, "atomic store with unsupported type representation");
    return Result::nwNone();
  }
  if (const auto *cast = dyn_cast<ImplicitCastExpr>(rhs))
    if (cast->getCastKind() == CK_NonAtomicToAtomic) rhs = cast->getSubExpr();
  WN *address = ConvertExpr(lhs).GetLValue();
  WN *operand = ConvertToNode(rhs);
  ST *temp = Gen_Temp_Symbol(ty, ".atomic.store");
  WN *block = WN_CreateBlock();
  Append_atomic_stmt(block, WN_Stid(TY_mtype(ty), 0, temp, ty, operand), GetSrcPos());
  WN_INSERT_BlockLast(block, Gen_atomic_runtime_call(storage, PSCRT_ATOMIC_STORE, address,
                                                     Atomic_temp_address(temp), NULL, NULL));
  if (!retv) return Result::nwNode(block, 0);
  WN *result = WN_Ldid(TY_mtype(ty), 0, temp, ty);
  return Result::nwNode(WGEN_CreateComma(WN_rtype(result), block, result), ty);
}

Result
WhirlExprBuilder::ConvertImplicitAtomicUpdate(const Expr *lhs, const Expr *rhs,
                                              const CompoundAssignOperator *compound,
                                              bool increment, bool post, BOOL retv) {
  const QualType storage = lhs->getType();
  const QualType value = storage->castAs<AtomicType>()->getValueType();
  const TY_IDX ty = _builder->TB().ConvertType(value);
  if (TY_size(ty) != _builder->Context()->getTypeSizeInChars(value).getQuantity()) {
    ErrMsg(EC_Unimplemented_Feature, "atomic update with unsupported type representation");
    return Result::nwNone();
  }
  const TYPE_ID mt = TY_mtype(ty);
  WN *block = WN_CreateBlock();
  auto save = [&](TY_IDX type, WN *value, const char *name) {
    WN *temp = WGEN_StidTemp(type, value, name);
    Append_atomic_stmt(block, temp, GetSrcPos());
    return WN_Ldid(TY_mtype(type), WN_offset(temp), WN_st(temp), type);
  };
  const TY_IDX pointer_ty = Make_Pointer_Type(ty);
  WN *address = save(pointer_ty, ConvertExpr(lhs).GetLValue(), ".atomic.address");
  WN *operand = rhs ? save(_builder->TB().ConvertType(rhs->getType()), ConvertToNode(rhs),
                          ".atomic.operand") : NULL;
  ST *expected = Gen_Temp_Symbol(ty, ".atomic.old");
  ST *desired = Gen_Temp_Symbol(ty, ".atomic.new");
  WN_INSERT_BlockLast(block, Gen_atomic_runtime_call(storage, PSCRT_ATOMIC_LOAD,
                                                     WN_COPY_Tree(address), NULL,
                                                     Atomic_temp_address(expected), NULL));
  WN *old = WN_Ldid(mt, 0, expected, ty);
  WN *next;
  if (compound) {
    next = Gen_compound_value(compound, old, operand);
  } else if (Is_wide_integer(value)) {
    WN *one = Gen_wide_constant(ty, llvm::APInt(128, 1));
    next = Gen_wide_binary(increment ? BO_Add : BO_Sub, value, value, old, one);
  } else if (value->isBooleanType()) {
    // Increment saturates at true, decrement toggles after conversion.
    next = increment ? WN_Intconst(MTYPE_I4, 1)
                     : WN_EQ(MTYPE_I4, old, WN_Intconst(MTYPE_I4, 0));
  } else {
    WN *step;
    if (value->isPointerType()) {
      const QualType element = value->getPointeeType();
      step = element->isVariablyModifiedType()
        ? WN_Int_Type_Conversion(_builder->Emit_vla_size(element), mt)
        : WN_Intconst(mt, element->isVoidType() || element->isFunctionType() ? 1 :
                      _builder->Context()->getTypeSizeInChars(element).getQuantity());
    } else if (MTYPE_is_complex(mt)) {
      const TYPE_ID part = Mtype_complex_to_real(mt);
      step = WN_Binary(OPR_PAIR, mt, WN_Floatconst(part, 1.0), WN_Floatconst(part, 0.0));
    } else if (MTYPE_is_float(mt)) {
      step = WN_Floatconst(mt, 1.0);
    } else {
      step = WN_Intconst(Mtype_comparison(mt), 1);
    }
    next = increment ? WN_Add(Mtype_comparison(mt), old, step)
                     : WN_Sub(Mtype_comparison(mt), old, step);
  }
  WN *retry = WN_CreateBlock();
  Append_atomic_stmt(retry, WN_Stid(mt, 0, desired, ty, next), GetSrcPos());
  WN_INSERT_BlockLast(retry, Gen_atomic_runtime_call(storage, PSCRT_ATOMIC_COMPARE_EXCHANGE,
                                                    address, Atomic_temp_address(desired),
                                                    NULL, Atomic_temp_address(expected), true));
  const TY_IDX int_ty = MTYPE_To_TY(MTYPE_I4);
  WN *matched = WN_Ldid(MTYPE_I4, -1, Return_Val_Preg, int_ty);
  WN *failed = WN_EQ(MTYPE_I4, matched, WN_Intconst(MTYPE_I4, 0));
  Append_atomic_stmt(block, WN_CreateDoWhile(failed, retry), GetSrcPos());
  if (!retv) return Result::nwNode(block, 0);
  WN *result = WN_Ldid(mt, 0, post ? expected : desired, ty);
  return Result::nwNode(WGEN_CreateComma(WN_rtype(result), block, result), ty);
}
#endif

// Generate initialized st for local var
static ST_IDX Gen_local_var_st(TY_IDX ty_idx) {
  Is_True(ty_idx != (TY_IDX)0, ("invalid ty idx"));
  ST *st = New_ST(CURRENT_SYMTAB);
  ST_Init(st, Save_Unique_Str(".init"), CLASS_VAR, SCLASS_PSTATIC, EXPORT_LOCAL, ty_idx);
  return ST_st_idx(st);
}

Result
WhirlExprBuilder::ConvertCompoundLiteralExpr(const CompoundLiteralExpr *expr, Result dest) {
  TRACE_FUNC();
  TY_IDX ty = _builder->TB().ConvertType(expr->getType());

  bool need_tmp_dest = false;
  if (dest.isNone()) {
    need_tmp_dest = true;
  } else {
    Is_True(dest.isSym(), ("invalid dest"));
    if (dest.Ty() != ty)
      need_tmp_dest = true;
  }

  if (need_tmp_dest) {
    TY_IDX ty = _builder->TB().ConvertType(expr->getType());
    ST_IDX st_idx = Gen_local_var_st(ty);
    dest = Result::nwSym(st_idx, ty);
  }

  Result ret = ConvertExpr(expr->getInitializer(), dest);
  return need_tmp_dest && ret.isNone() ? dest : ret;
}

Result
WhirlExprBuilder::ConvertWideBitFieldConditional(const ConditionalOperator *expr, WN *condition) {
  const SRCPOS pos = GetSrcPos();
  const TY_IDX type = _builder->TB().ConvertType(expr->getType());
  const TY_IDX ptr = Make_Pointer_Type(type);
  ST *address = Gen_Temp_Symbol(ptr, ".bitfield.selected");
  WN *block = WN_CreateBlock();
  WN *save_condition = WGEN_StidTemp(MTYPE_To_TY(MTYPE_I4), condition, ".bitfield.condition");
  WN_Set_Linenum(save_condition, pos);
  WN_INSERT_BlockLast(block, save_condition);

  auto choice = std::make_shared<WideBitFieldChoice>();
  choice->condition = WN_Ldid(MTYPE_I4, WN_offset(save_condition), WN_st(save_condition),
                               MTYPE_To_TY(MTYPE_I4));
  WN *branches[2];
  const Expr *operands[] = {expr->getTrueExpr(), expr->getFalseExpr()};
  for (unsigned i = 0; i < 2; ++i) {
    // A reference-producing operand can construct a full-expression
    // temporary. Its cleanup runs only if this branch was entered.
    const TY_IDX int_ty = MTYPE_To_TY(MTYPE_I4);
    ST *reached = Create_tmp_sym(int_ty, ".bitfield.reached", pos);
    WN *init = WN_Stid(MTYPE_I4, 0, reached, int_ty, WN_Intconst(MTYPE_I4, 0));
    WN_Set_Linenum(init, pos);
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), init);
    Push_conditional_temporary_guard(ST_st_idx(reached));
    branches[i] = WhirlBlockUtil::nwBlock();
    WN *enter = WN_Stid(MTYPE_I4, 0, reached, int_ty, WN_Intconst(MTYPE_I4, 1));
    WN_Set_Linenum(enter, pos);
    WN_INSERT_BlockLast(branches[i], enter);

    Result operand = ConvertExpr(operands[i]);
    WideBitFieldLayout &layout = choice->operands[i];
    UINT64 offset = 0;
    FLD_HANDLE field = operand.WideBitField(offset);
    layout.choice = operand.BitFieldChoice();
    layout.field = field.Idx();
    layout.is_volatile = operands[i]->getType().isVolatileQualified() ||
                         (!field.Is_Null() && operand.BitFieldIsVolatile(field));
    WN *base = field.Is_Null() ? operand.GetLValue() : operand.BitFieldBase();
    if (offset && !field.Is_Null())
      base = WN_Add(Pointer_Mtype, base, WN_Intconst(Pointer_Mtype, offset));
    WN *save = WN_Stid(Pointer_Mtype, 0, address, ptr, base);
    WN_Set_Linenum(save, pos);
    WN_INSERT_BlockLast(branches[i], save);
    WhirlBlockUtil::popCurrentBlock();
    Pop_conditional_temporary_guard();
  }

  WN *selection = WN_CreateIf(WN_COPY_Tree(choice->condition), branches[0], branches[1]);
  WN_Set_Linenum(selection, pos);
  WN_INSERT_BlockLast(block, selection);
  WN *base = WGEN_CreateComma(Pointer_Mtype, block, WN_Ldid(Pointer_Mtype, 0, address, ptr));
  Result lvalue = Result::nwNode(base, ptr);
  lvalue.SetBitFieldChoice(choice);
  lvalue.SetLValue();
  return lvalue;
}

Result
WhirlExprBuilder::ConvertConditionalOperator(const ConditionalOperator *expr, Result dest, BOOL retv,
                                             BOOL load) {
  TRACE_FUNC();
  const Expr *cond_expr = expr->getCond();
  const Expr *true_expr = expr->getTrueExpr();
  const Expr *false_expr = expr->getFalseExpr();
  TY_IDX true_ty = _builder->TB().ConvertType(true_expr->getType());
  TY_IDX false_ty = _builder->TB().ConvertType(false_expr->getType());

  // convert cond
  WN *cond = ConvertToNode(cond_expr);
  cond = Handle_cond_wn(cond);
  Is_True(cond != NULL &&
          OPCODE_is_expression(WN_opcode(cond)) &&
          MTYPE_is_integral(WN_rtype(cond)), ("bad cond"));

  if (expr->getObjectKind() == OK_BitField && Is_wide_integer(expr->getType()))
    return ConvertWideBitFieldConditional(expr, cond);
  if (expr->getObjectKind() == OK_BitField && retv && !load) {
    // The address of the selected operand does not say which bits to use.
    ErrMsg(EC_Unimplemented_Feature, "conditional operator that selects a bit-field to store to");
    return Result::nwNone();
  }

  // A class prvalue constructs one result object in the selected branch.
  // Sharing its destination also keeps inactive branch temporaries out of
  // the full-expression cleanup stack.
  if (expr->isRValue() && (expr->getType()->isRecordType() ||
                           Is_wide_integer(expr->getType()))) {
    if (dest.isNone())
      dest = Result::nwSym(ST_st_idx(Create_tmp_sym(true_ty, ".conditional", GetSrcPos())),
                           true_ty);
    WN *branches[2];
    const Expr *values[2] = { true_expr, false_expr };
    for (unsigned i = 0; i < 2; ++i) {
      ConditionalArm arm(GetSrcPos());
      branches[i] = WhirlBlockUtil::getCurrentBlock();
      Result object = ConvertExpr(values[i], dest);
      WN *value = NULL;
      // (the destination itself comes back for an object built in place)
      if (object.isNode() && !(dest.isNode() && object.Node() == dest.Node()) &&
          OPERATOR_is_stmt(WN_operator(object.Node())))
        WN_INSERT_BlockLast(branches[i], object.Node());
      else if (!object.isNone() && !(object == dest) &&
               !(dest.isNode() && object.isNode() && object.Node() == dest.Node()))
        value = object.GetRValue();
      if (value) {
        WN *store = WN_Istore(TY_mtype(true_ty), 0, Make_Pointer_Type(true_ty),
                              dest.GetLValue(), value);
        WN_Set_Linenum(store, GetSrcPos());
        WN_INSERT_BlockLast(branches[i], store);
      }
      arm.Finish();
    }
    WN *selection = WN_CreateIf(cond, branches[0], branches[1]);
    WN_Set_Linenum(selection, GetSrcPos());
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), selection);
    return dest;
  }

  // convert true expr
  ConditionalArm true_arm(GetSrcPos());
  WN *true_wn = load ? ConvertLValueToRValue(true_expr).GetRValue() : ConvertToNode(true_expr);
  true_wn = Get_real_wn(true_wn, true_expr, true_ty);
  WN *true_blk = true_arm.Finish();

  // convert false expr
  ConditionalArm false_arm(GetSrcPos());
  WN *false_wn = load ? ConvertLValueToRValue(false_expr).GetRValue() : ConvertToNode(false_expr);
  false_wn = Get_real_wn(false_wn, false_expr, false_ty);
  WN *false_blk = false_arm.Finish();

  // convert type
  TY_IDX ty = _builder->TB().ConvertType(expr->getType());
  if (expr->isGLValue() && !load) {
    Is_True(TY_mtype(ty) != MTYPE_V, ("void as lvalue"));
    ty = Make_Pointer_Type(ty);
  }

  // check if true_wn return the same type as ty
  if (TY_mtype(ty) != MTYPE_V && true_wn != NULL) {
    if (!OPCODE_is_expression(WN_opcode(true_wn))) {
      WN_INSERT_BlockLast(true_blk, true_wn);
      WN *ret = Gen_null_const(ty);
      true_wn = WGEN_CreateComma(WN_rtype(ret), true_blk, ret);
    } else if (WN_first(true_blk) != NULL) {
      WN *comma = WGEN_CreateComma(Mtype_comparison(TY_mtype(ty)), true_blk, true_wn);
      true_wn = comma;
    }
  }

  // check if false_wn return the same type as ty
  if (TY_mtype(ty) != MTYPE_V && false_wn != NULL) {
    if (!OPCODE_is_expression(WN_opcode(false_wn))) {
      WN_INSERT_BlockLast(false_blk, false_wn);
      WN *ret = Gen_null_const(ty);
      false_wn = WGEN_CreateComma(WN_rtype(ret), false_blk, ret);
    } else if (WN_first(false_blk) != NULL) {
      WN *comma = WGEN_CreateComma(Mtype_comparison(TY_mtype(ty)), false_blk, false_wn);
      false_wn = comma;
    }
  }

  // a void arm can have both statements and an expression
  if (TY_mtype(ty) == MTYPE_V) {
    if (true_wn && WN_first(true_blk)) {
      if (OPERATOR_is_expression(WN_operator(true_wn))) {
        true_wn = WN_CreateEval(true_wn);
        WN_Set_Linenum(true_wn, SetSrcPos(getEndLocation(true_expr)));
      }
      WN_INSERT_BlockLast(true_blk, true_wn);
      true_wn = NULL;
    }
    if (false_wn && WN_first(false_blk)) {
      if (OPERATOR_is_expression(WN_operator(false_wn))) {
        false_wn = WN_CreateEval(false_wn);
        WN_Set_Linenum(false_wn, SetSrcPos(getEndLocation(false_expr)));
      }
      WN_INSERT_BlockLast(false_blk, false_wn);
      false_wn = NULL;
    }
  }
  true_wn = true_wn ? true_wn : true_blk;
  false_wn = false_wn ? false_wn : false_blk;

  Is_True(true_wn != NULL, ("invalid true wn"));
  Is_True(false_wn != NULL, ("invalid false wn"));

  WN *ret = NULL;
  // special handle of INTCONST
  if (WN_operator(cond) == OPR_INTCONST) {
    ret = WN_const_val(cond) ? true_wn : false_wn;
  }
  else if (TY_mtype(ty) != MTYPE_V) {
    // generate cselect
    ret = WGEN_CreateCselect(TY_mtype(ty), cond, true_wn, false_wn);
  }
  else {
    // generate if...then...else
    if (OPERATOR_is_expression(WN_operator(true_wn))) {
      true_wn = WN_CreateEval(true_wn);
      WN_Set_Linenum(true_wn, SetSrcPos(getEndLocation(true_expr)));
    }
    if (OPERATOR_is_expression(WN_operator(false_wn))) {
      false_wn = WN_CreateEval(false_wn);
      WN_Set_Linenum(false_wn, SetSrcPos(getEndLocation(false_expr)));
    }

    Is_True(!OPCODE_is_expression(WN_opcode(true_wn)) &&
            !OPCODE_is_expression(WN_opcode(false_wn)), ("bad stmt"));
    WN *then_blk = WN_CreateBlock();
    WN_INSERT_BlockLast(then_blk, true_wn);
    WN *else_blk = WN_CreateBlock();
    WN_INSERT_BlockLast(else_blk, false_wn);
    ret = WN_CreateIf(cond, then_blk, else_blk);
    WN_Set_Linenum(ret, SetSrcPos(getLocation(expr)));
  }
  Is_True(TY_mtype(ty) == MTYPE_V || !retv ||
          OPERATOR_is_expression(WN_operator(ret)),
          ("bad return expr"));

  if (!retv) {
    WN *blk = WhirlBlockUtil::getCurrentBlock();
    if (OPERATOR_is_expression(WN_operator(ret))) {
      ret = WN_CreateEval(ret);
      WN_Set_Linenum(ret, SetSrcPos(getLocation(expr)));
    }
    WN_INSERT_BlockLast(blk, ret);
    return Result::nwNone();
  }

  Result r = Result::nwNode(ret, ty);
  return r;
}

Result
WhirlExprBuilder::ConvertCStyleCastExpr(const CStyleCastExpr *expr, Result dest) {
  TRACE_FUNC();
  Result r = ConvertCastExpr(cast<CastExpr>(expr), dest);
  return r;
}

Result
WhirlExprBuilder::ConvertCXXBindTemporaryExpr(const CXXBindTemporaryExpr *expr, Result dest) {
  TRACE_FUNC();

  TY_IDX ty = _builder->TB().ConvertType(expr->getType());
  Is_True(TY_kind(ty) == KIND_STRUCT || TY_kind(ty) == KIND_ARRAY,
          ("not struct type"));
  TY_IDX pty = Make_Pointer_Type(ty);

  bool need_push_st_to_stack = false;
  BOOL is_dest_none = dest.isNone();
  if (is_dest_none) {
    SRCPOS spos = SetSrcPos(getLocation(expr));
    ST* st = Create_tmp_sym(ty, ".cxx.bind.", spos);
    dest = Result::nwSym(ST_st_idx(st), ty);
    if (expr->getType()->isRecordType()) {
      const CXXRecordDecl *record_decl = expr->getType()->getAsCXXRecordDecl();
      if (record_decl && !record_decl->hasTrivialDestructor())
        need_push_st_to_stack = true;
    }
  }

  Result ret = ConvertExpr(expr->getSubExpr(), dest);

  if (need_push_st_to_stack) {
    Push_dtor_for_copy_ctor(expr->getType(), dest.Sym());
    if (!ret.isNode())
      Note_temporary_construction(dest.Sym(), WN_last(WhirlBlockUtil::getCurrentBlock()));
  }

  if (ret.isNone() || ret.isSym()) {
    if (need_push_st_to_stack) Mark_conditional_temporary_constructed(dest.Sym());
    return ret;
  }
  Is_True(ret.isNode(), ("should be whirl node"));

  if (is_dest_none) {
    WN *tmp_wn = ret.Node();
    if (OPERATOR_is_expression(WN_operator(tmp_wn))) {
      tmp_wn = WN_Stid(TY_mtype(ty), 0, ST_ptr(dest.Sym()), ty, tmp_wn);
    } else {
      if (OPERATOR_is_call(WN_operator(tmp_wn))) {
        Is_True(WN_kid0(tmp_wn) != NULL &&
                WN_kid0(WN_kid0(tmp_wn)) != NULL &&
                WN_operator(WN_kid0(WN_kid0(tmp_wn))) == OPR_LDA &&
                WN_st_idx(WN_kid0(WN_kid0(tmp_wn))) == dest.Sym() &&
                WN_lda_offset(WN_kid0(WN_kid0(tmp_wn))) == 0,
                ("not call with tmp as this?"));
      } else if (OPERATOR_is_store(WN_operator(tmp_wn))) {
        Is_True(WN_kid1(tmp_wn) != NULL &&
                WN_operator(WN_kid1(tmp_wn)) == OPR_LDA &&
                WN_st_idx(WN_kid1(tmp_wn)) == dest.Sym() &&
                WN_lda_offset(WN_kid1(tmp_wn)) == 0,
                ("not store into tmp_st?"));
      }
    }
    // insert into current block
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), tmp_wn);
    WN_Set_Linenum(tmp_wn, GetSrcPos());
    if (need_push_st_to_stack) Note_temporary_construction(dest.Sym(), tmp_wn);
    if (need_push_st_to_stack) Mark_conditional_temporary_constructed(dest.Sym());
    return dest;
  }

  return ret;
}

// generate a loop to convert constant array
//  bound is the loop upper bound
//  stmt is the stmt inserted into loop body
//  parms are STIDs for pointers referenced in loop, which will be increased/decreased
//  inside the loop
// A negative stride walks backward from one past the end for destruction.
WN *
WhirlExprBuilder::ConvertConstantArray(TY_IDX ty_ele, WN *bound, WN* stmt, WN **parm, INT cnt,
                                      INT64 stride) {
  Is_True(bound && MTYPE_is_integral(WN_rtype(bound)), ("bad bound"));
  Is_True(stmt && !OPERATOR_is_expression(WN_operator(stmt)), ("bad body stmt"));
  INT i;
  for (i = 0; i < cnt; ++i) {
    Is_True(parm[i] &&
            WN_operator(parm[i]) == OPR_STID &&
            WN_desc(parm[i]) == Pointer_Mtype &&
            TY_kind(WN_ty(parm[i])) == KIND_POINTER, ("bad param"));
  }

  // create loop index
  TYPE_ID mtyp = WN_rtype(bound);
  TY_IDX idx_ty = MTYPE_To_TY(mtyp);
  ST *idx_st = MTYPE_To_PREG(mtyp);
  PREG_NUM idx_ofst = Create_Preg(mtyp, ".loop.idx");
  WN *block = WN_CreateBlock();
  WN *st_wn = WN_Stid(mtyp, idx_ofst, idx_st, idx_ty,
                      WN_Sub(mtyp, bound, WN_Intconst(mtyp, 1)));
  WN_INSERT_BlockLast(block, st_wn);
  WN_Set_Linenum(st_wn, GetSrcPos());

  // create loop body
  WN *body = WN_CreateBlock();
  if (stride >= 0)
    WN_INSERT_BlockLast(body, stmt);

  // increase parm
  TY_IDX ptr_ty = Make_Pointer_Type(ty_ele);
  if (!stride)
    stride = TY_size(ty_ele) ? TY_size(ty_ele) : 1;
  for (i = 0; i < cnt; ++i) {
    WN *ld_wn = WN_Ldid(Pointer_Mtype, WN_offset(parm[i]), WN_st(parm[i]), ptr_ty);
    WN *add_wn = WN_Add(Pointer_Mtype, ld_wn,
                        WN_Intconst(Pointer_Mtype, stride));
    st_wn = WN_Stid(Pointer_Mtype, WN_offset(parm[i]), WN_st(parm[i]), ptr_ty, add_wn);
    WN_INSERT_BlockLast(body, st_wn);
    WN_Set_Linenum(st_wn, GetSrcPos());
  }
  if (stride < 0)
    WN_INSERT_BlockLast(body, stmt);
  WN *sub_wn = WN_Sub(mtyp,
                      WN_Ldid(mtyp, idx_ofst, idx_st, idx_ty),
                      WN_Intconst(mtyp, 1));
  st_wn = WN_Stid(mtyp, idx_ofst, idx_st, idx_ty, sub_wn);
  WN_INSERT_BlockLast(body, st_wn);
  WN_Set_Linenum(st_wn, GetSrcPos());

  // create condition expr
  WN *cond_wn = WN_NE(mtyp,
                      WN_Ldid(mtyp, idx_ofst, idx_st, idx_ty),
                      WN_Intconst(mtyp, -1));

  // create loop
  WN *loop = WN_CreateWhileDo(cond_wn, body);
  WN_Set_Linenum(loop, GetSrcPos());
  WN_INSERT_BlockLast(block, loop);
  return block;
}

// Keep allocation and initialization side effects inside their selected branch,
// including full-expression cleanups registered while lowering that branch.
class NewExprBranch {
  WN *_test, *_failure, *_body;
  SRCPOS _spos;
public:
  NewExprBranch(WN *test, WN *failure, SRCPOS spos)
    : _test(test), _failure(failure), _body(NULL), _spos(spos) {
    if (!_test) return;
    ST *guard = Create_tmp_sym(MTYPE_To_TY(MTYPE_I4), ".new.reached", spos);
    WN *init = WN_Stid(MTYPE_I4, 0, guard, ST_type(guard), WN_Intconst(MTYPE_I4, 0));
    WN_Set_Linenum(init, spos);
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), init);
    Push_conditional_temporary_guard(ST_st_idx(guard));
    _body = WhirlBlockUtil::nwBlock();
    WN *reached = WN_Stid(MTYPE_I4, 0, guard, ST_type(guard), WN_Intconst(MTYPE_I4, 1));
    WN_Set_Linenum(reached, spos);
    WN_INSERT_BlockLast(_body, reached);
  }
  ~NewExprBranch() {
    if (!_test) return;
    WhirlBlockUtil::popCurrentBlock();
    Pop_conditional_temporary_guard();
    WN *branch = WN_CreateIf(_test, _failure, _body);
    WN_Set_Linenum(branch, _spos);
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), branch);
  }
private:
  NewExprBranch(const NewExprBranch&);
  NewExprBranch& operator=(const NewExprBranch&);
};

// Itanium ABI array cookies put the count just before the first element.
// Any additional padding precedes the count and preserves element alignment.
static INT64 ArrayCookiePrefix(ASTContext &context, QualType element) {
  const INT64 count_size = context.getTypeSizeInChars(context.getSizeType()).getQuantity();
  const INT64 element_align = context.getTypeAlignInChars(element).getQuantity();
  return element_align > count_size ? element_align : count_size;
}

void WhirlExprBuilder::EmitNullDataMemberArray(WN *block, QualType element,
                                              WN *address, WN *count, SRCPOS spos) {
  TY_IDX ty = _builder->TB().ConvertType(element);
  TY_IDX ptr_ty = Make_Pointer_Type(ty);
  ST *iter = Create_tmp_sym(ptr_ty, ".zero.iter", spos);
  WN *body = WN_CreateBlock();
  EmitNullDataMembers(body, element, WN_Ldid(Pointer_Mtype, 0, iter, ptr_ty), true, spos);
  if (WN_block_empty(body)) return;

  WN *start = WN_Stid(Pointer_Mtype, 0, iter, ptr_ty, address);
  WN_Set_Linenum(start, spos);
  WN_INSERT_BlockLast(block, start);
  WN *parms[] = {start};
  WN *loop = ConvertConstantArray(ty, count, body, parms, 1,
    _builder->Context()->getTypeSizeInChars(element).getQuantity());
  WN_INSERT_BlockLast(block, loop);
}

// Most null values are all-bits-zero on our targets. The Itanium C++ ABI
// represents a null pointer to a data member as a ptrdiff_t with value -1.
void WhirlExprBuilder::EmitNullDataMembers(WN *block, QualType type, WN *address,
                                          bool complete, SRCPOS spos) {
  ASTContext &context = *_builder->Context();
  if (const MemberPointerType *member = type->getAs<MemberPointerType>()) {
    if (member->isMemberDataPointer()) {
      const TYPE_ID word = _builder->TB().GetUIntPtrMType();
      WN *store = WN_Istore(word, 0, Make_Pointer_Type(MTYPE_To_TY(word)),
                            address, WN_Intconst(word, -1));
      WN_Set_Linenum(store, spos);
      WN_INSERT_BlockLast(block, store);
    }
  } else if (const ConstantArrayType *array = context.getAsConstantArrayType(type)) {
    const TYPE_ID count_type = _builder->TB().GetUIntPtrMType();
    EmitNullDataMemberArray(block, array->getElementType(), address,
                          WN_Intconst(count_type, array->getSize().getZExtValue()), spos);
  } else if (const CXXRecordDecl *record = type->getAsCXXRecordDecl()) {
    record = record->getDefinition();
    if (!record) return;
    const ASTRecordLayout &layout = context.getASTRecordLayout(record);
    for (const CXXBaseSpecifier &base : record->bases()) {
      if (base.isVirtual()) continue;
      INT64 offset = layout.getBaseClassOffset(base.getType()->getAsCXXRecordDecl()).getQuantity();
      WN *subobject = WN_Add(Pointer_Mtype, WN_COPY_Tree(address), WN_Intconst(Pointer_Mtype, offset));
      EmitNullDataMembers(block, base.getType(), subobject, false, spos);
    }
    if (complete) {
      for (const CXXBaseSpecifier &base : record->vbases()) {
        INT64 offset = layout.getVBaseClassOffset(base.getType()->getAsCXXRecordDecl()).getQuantity();
        WN *subobject = WN_Add(Pointer_Mtype, WN_COPY_Tree(address), WN_Intconst(Pointer_Mtype, offset));
        EmitNullDataMembers(block, base.getType(), subobject, false, spos);
      }
    }
    for (const FieldDecl *field : record->fields()) {
      if (record->isUnion() && !field->getIdentifier()) continue;
      if (!field->isBitField()) {
        INT64 offset = layout.getFieldOffset(field->getFieldIndex()) / context.getCharWidth();
        WN *subobject = WN_Add(Pointer_Mtype, WN_COPY_Tree(address), WN_Intconst(Pointer_Mtype, offset));
        EmitNullDataMembers(block, field->getType(), subobject, true, spos);
      }
      if (record->isUnion()) break;
    }
  }
}

void WhirlExprBuilder::EmitNewZeroInitialization(QualType element, WN *address,
                                                TY_IDX ptr_ty, WN *bytes, WN *count,
                                                SRCPOS spos) {
  WN *block = WhirlBlockUtil::getCurrentBlock();
  WN *clear = WN_CreateMstore(0, ptr_ty, WN_Intconst(MTYPE_I4, 0),
                             WN_COPY_Tree(address), bytes);
  WN_Set_Linenum(clear, spos);
  WN_INSERT_BlockLast(block, clear);
  if (count)
    EmitNullDataMemberArray(block, element, address, count, spos);
  else
    EmitNullDataMembers(block, element, address, true, spos);
}

// NEXT always points one past the completed elements, including when an
// initializer throws halfway through a multidimensional row.
// The temporaries of an initializer list live to the end of the full
// expression, those of EACH_ELEMENT in a loop as long as its iteration.
void WhirlExprBuilder::EmitNewArrayInitializer(const Expr *init, ST *next, SRCPOS spos,
                                              bool each_element) {
  ASTContext &context = *_builder->Context();
  if (const ConstantArrayType *row = context.getAsConstantArrayType(init->getType())) {
    if (const InitListExpr *list = dyn_cast<InitListExpr>(init)) {
      const TYPE_ID count_type = _builder->TB().GetUIntPtrMType();
      EmitNewArrayList(list, WN_Intconst(count_type, row->getSize().getZExtValue()), next, spos,
                       each_element);
      return;
    }
  }

  // The AST gives an unbraced constructor the array type. This loop body
  // initializes one innermost element.
  const CXXConstructExpr *ctor = dyn_cast<CXXConstructExpr>(init);
  const bool array_ctor = ctor && init->getType()->isArrayType();
  const QualType type = array_ctor ? context.getBaseElementType(init->getType())
                                   : init->getType();
  const INT64 stride = context.getTypeSizeInChars(type).getQuantity();
  const size_t depth = Temporary_cleanup_depth();
  EH_part eh_part;
  WN *part = WhirlBlockUtil::nwBlock();
  TY_IDX ty = _builder->TB().ConvertType(type);
  TY_IDX ptr_ty = Make_Pointer_Type(ty);
  Result dest = Result::nwNode(WN_Ldid(Pointer_Mtype, 0, next, ptr_ty), ptr_ty);
  if (ctor && ctor->requiresZeroInitialization())
    EmitNewZeroInitialization(type, dest.GetLValue(), ptr_ty,
      WN_Intconst(_builder->TB().GetUIntPtrMType(), stride), NULL, spos);
  Result value = Result::nwNone();
  if (!ctor || !ctor->requiresZeroInitialization() || !ctor->getConstructor()->isTrivial()) {
    const bool defer = _defer_constructor_regions;
    // Snapshot the regions in evaluation order, including constructor arguments.
    _defer_constructor_regions = true;
    value = array_ctor ? ConvertCXXConstructExpr(ctor, dest, Ctor_Complete, true)
                       : ConvertExpr(init, dest);
    _defer_constructor_regions = defer;
  }
  // In-place initialization may have marked the address node as used.
  if (!value.isNone() && !(value.isNode() && value.Node() == dest.Node())) {
    if (value.isNode() && OPERATOR_is_stmt(WN_operator(value.Node())))
      WN_INSERT_BlockLast(part, value.Node());
    else {
      Result store = EmitAssignNode(dest, value, ty, R_NVALUE);
      WN_INSERT_BlockLast(part, store.Node());
    }
  }
  WhirlBlockUtil::popCurrentBlock();
  WN *block = WhirlBlockUtil::getCurrentBlock();
  WhirlStmtBuilder stmt_builder(_builder);
  stmt_builder.Append_eh_statements(block, part);

  WN *advance = WN_Add(Pointer_Mtype, WN_Ldid(Pointer_Mtype, 0, next, ptr_ty),
                       WN_Intconst(Pointer_Mtype, stride));
  WN *save = WN_Stid(Pointer_Mtype, 0, next, ST_type(next), advance);
  WN_Set_Linenum(save, spos);
  WN_INSERT_BlockLast(block, save);
  if (each_element)
    stmt_builder.pop_dtor_for_copy_ctor_stack(block, QualType(), depth);
}

void WhirlExprBuilder::EmitNewArrayFill(const Expr *init, WN *count, ST *next,
                                       SRCPOS spos) {
  WN *body = WhirlBlockUtil::nwBlock();
  EmitNewArrayInitializer(init, next, spos, true);
  WhirlBlockUtil::popCurrentBlock();
  WN *loop = ConvertConstantArray(TY_pointed(ST_type(next)), count, body, NULL, 0);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), loop);
}

void WhirlExprBuilder::EmitNewArrayList(const InitListExpr *list, WN *count, ST *next,
                                       SRCPOS spos, bool each_element) {
  const unsigned explicit_count = list->getNumInits();
  for (unsigned i = 0; i < explicit_count; ++i)
    EmitNewArrayInitializer(list->getInit(i), next, spos, each_element);
  if (const Expr *filler = list->getArrayFiller()) {
    const TYPE_ID count_type = WN_rtype(count);
    WN *remaining = WN_Sub(count_type, count, WN_Intconst(count_type, explicit_count));
    EmitNewArrayFill(filler, remaining, next, spos);
  }
}

WN *WhirlExprBuilder::NewDeallocationCall(const CXXNewExpr *expr, ST *array,
                                           WN *allocation, INT64 cookie, INT64 stride,
                                           SRCPOS spos) {
  const FunctionDecl *deallocate = expr->getOperatorDelete();
  if (!deallocate) return NULL;
  const unsigned placement_args = expr->getNumPlacementArgs();
  const unsigned nargs = placement_args ? 1 + placement_args : deallocate->getNumParams();
  WN *call = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, nargs);
  WN_st_idx(call) = _builder->Get_func_st(deallocate);
  WN_Set_Call_Default_Flags(call);
  WN_Set_Linenum(call, spos);
  WN *raw = WN_Ldid(Pointer_Mtype, 0, array, ST_type(array));
  if (cookie)
    raw = WN_Sub(Pointer_Mtype, raw, WN_Intconst(Pointer_Mtype, cookie));
  TY_IDX parm_ty = _builder->TB().ConvertType(deallocate->getParamDecl(0)->getType());
  WN_kid0(call) = WGEN_CreateParm(Pointer_Mtype, raw, parm_ty);
  if (!placement_args && nargs == 2 && expr->isArray()) {
    const TYPE_ID count_type = _builder->TB().GetUIntPtrMType();
    const TY_IDX count_ty = MTYPE_To_TY(count_type);
    // Recover the request from the cookie rather than rely on the
    // allocation-size operand surviving in a register across unwinding.
    Is_True(cookie, ("sized array cleanup needs an array cookie"));
    WN *count = WN_Iload(count_type, -MTYPE_byte_size(count_type), count_ty,
                         WN_Ldid(Pointer_Mtype, 0, array, ST_type(array)));
    WN *size = WN_Add(count_type,
                      WN_Mpy(count_type, count, WN_Intconst(count_type, stride)),
                      WN_Intconst(count_type, cookie));
    WN_kid1(call) = WGEN_CreateParm(count_type, size, count_ty);
  } else if (!placement_args && nargs == 2) {
    WN_kid1(call) = WN_COPY_Tree(WN_kid0(allocation));
  } else {
    for (unsigned i = 1; i < nargs; ++i)
      WN_kid(call, i) = WN_COPY_Tree(WN_kid(allocation, i));
  }
  return call;
}

// Destroy COUNT objects during unwinding, the last one first.  Let the ABI
// helper terminate if a destructor throws.
WN *WhirlExprBuilder::ArrayCleanupCall(QualType element, WN *first, WN *count, SRCPOS spos) {
  static ST *vec_cleanup = Create_function("__cxa_vec_cleanup", MTYPE_To_TY(MTYPE_V), TY_IDX_ZERO);
  const TYPE_ID count_type = _builder->TB().GetUIntPtrMType();
  const TY_IDX count_ty = MTYPE_To_TY(count_type);
  const INT64 stride = _builder->Context()->getTypeSizeInChars(element).getQuantity();
  const CXXRecordDecl *record = element->getAsCXXRecordDecl();
  ST *destructor = ST_ptr(_builder->Get_func_st(GlobalDecl(record->getDestructor(), Dtor_Complete)));
  Set_ST_addr_saved(destructor);
  TY_IDX dtor_ptr_ty = Make_Pointer_Type(ST_type(destructor));
  TY_IDX ptr_ty = Make_Pointer_Type(_builder->TB().ConvertType(element));
  WN *destroy = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, 4);
  WN_st_idx(destroy) = ST_st_idx(vec_cleanup);
  WN_Set_Call_Default_Flags(destroy);
  WN_Set_Linenum(destroy, spos);
  WN_kid(destroy, 0) = WGEN_CreateParm(Pointer_Mtype, first, ptr_ty);
  WN_kid(destroy, 1) = WGEN_CreateParm(count_type, count, count_ty);
  WN_kid(destroy, 2) = WGEN_CreateParm(count_type, WN_Intconst(count_type, stride), count_ty);
  WN_kid(destroy, 3) = WGEN_CreateParm(Pointer_Mtype,
                                      WN_Lda(Pointer_Mtype, 0, destructor), dtor_ptr_ty);
  return destroy;
}

WN *WhirlExprBuilder::CleanupObject(QualType type, WN *address, SRCPOS spos) {
  if (type->isArrayType())
    return DestroyArray(type, address, true, spos);
  const CXXRecordDecl *record = type->getAsCXXRecordDecl();
  if (!record || !record->hasNonTrivialDestructor() || !record->getDestructor())
    return NULL;
  WN *call = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, 1);
  WN_st_idx(call) = _builder->Get_func_st(GlobalDecl(record->getDestructor(), Dtor_Complete));
  WN_Set_Call_Default_Flags(call);
  WN_Set_Linenum(call, spos);
  WN_kid0(call) = WGEN_CreateParm(Pointer_Mtype, address,
                                 Make_Pointer_Type(_builder->TB().ConvertType(type)));
  return call;
}

// The destruction of an array of class objects at ADDRESS; NULL if there is
// nothing to do.
WN *WhirlExprBuilder::DestroyArray(QualType array, WN *address, bool unwinding, SRCPOS spos) {
  ASTContext &context = *_builder->Context();
  const ConstantArrayType *cat = context.getAsConstantArrayType(array);
  const QualType element = context.getBaseElementType(array);
  const CXXRecordDecl *record = element->getAsCXXRecordDecl();
  if (!cat || !record || !record->hasNonTrivialDestructor() || !record->getDestructor())
    return NULL;
  const TYPE_ID count_type = _builder->TB().GetUIntPtrMType();
  const UINT64 elements = context.getConstantArrayElementCount(cat);
  if (elements == 0)
    return NULL;
  if (unwinding)
    return ArrayCleanupCall(element, address, WN_Intconst(count_type, elements), spos);

  const INT64 stride = context.getTypeSizeInChars(element).getQuantity();
  // The library destroys the other elements when a destructor throws.
  if (emit_exceptions && !_builder->DeclBuilder().Call_nothrow(record->getDestructor())) {
    static ST *vec_dtor = Create_function("__cxa_vec_dtor", MTYPE_To_TY(MTYPE_V), TY_IDX_ZERO);
    WN *call = ArrayCleanupCall(element, address, WN_Intconst(count_type, elements), spos);
    WN_st_idx(call) = ST_st_idx(vec_dtor);
    return WhirlStmtBuilder(_builder).Setup_eh_region(call, spos, false, true);
  }
  TY_IDX obj_ty = _builder->TB().ConvertType(element);
  TY_IDX ptr_ty = Make_Pointer_Type(obj_ty);
  WN *block = WN_CreateBlock();
  WN *iter = WGEN_StidTemp(ptr_ty, WN_Add(Pointer_Mtype, address,
                                         WN_Intconst(Pointer_Mtype, stride * elements)),
                           ".da.iter");
  WN_Set_Linenum(iter, spos);
  WN_INSERT_BlockLast(block, iter);
  ST_IDX st_idx = _builder->Get_func_st(GlobalDecl(record->getDestructor(), Dtor_Complete));
  WN *call = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, 1);
  WN_st_idx(call) = st_idx;
  WN_Set_Call_Default_Flags(call);
  WN_Set_Linenum(call, spos);
  WN_kid0(call) = WGEN_CreateParm(Pointer_Mtype,
    WN_Ldid(Pointer_Mtype, WN_offset(iter), WN_st(iter), ptr_ty), ptr_ty);
  WhirlStmtBuilder stmt_builder(_builder);
  if (emit_exceptions)
    call = stmt_builder.Setup_eh_region(call, spos, false, true);
  WN *parm[1] = { iter };
  WN_INSERT_BlockLast(block, ConvertConstantArray(obj_ty, WN_Intconst(count_type, elements),
                                                 call, parm, 1, -stride));
  return block;
}

// Construct an array of class objects at ADDRESS from INIT, a constructor
// call for every element or an initializer list.  When an element throws,
// the finished ones are destroyed.
void WhirlExprBuilder::EmitClassArray(const Expr *init, WN *address, SRCPOS spos) {
  ASTContext &context = *_builder->Context();
  const ConstantArrayType *cat = context.getAsConstantArrayType(init->getType());
  const QualType element = context.getBaseElementType(init->getType());
  const TYPE_ID count_type = _builder->TB().GetUIntPtrMType();
  TY_IDX ptr_ty = Make_Pointer_Type(_builder->TB().ConvertType(element));
  WN *block = WhirlBlockUtil::getCurrentBlock();
  ST *first = Create_tmp_sym(ptr_ty, ".array.first", spos);
  ST *next = Create_tmp_sym(ptr_ty, ".array.next", spos);
  WN *save = WN_Stid(Pointer_Mtype, 0, first, ptr_ty, address);
  WN_Set_Linenum(save, spos);
  WN_INSERT_BlockLast(block, save);
  save = WN_Stid(Pointer_Mtype, 0, next, ptr_ty, WN_Ldid(Pointer_Mtype, 0, first, ptr_ty));
  WN_Set_Linenum(save, spos);
  WN_INSERT_BlockLast(block, save);

  WN *cleanup = NULL;
  if (emit_exceptions && element->getAsCXXRecordDecl()->hasNonTrivialDestructor()) {
    WN *bytes = WN_Sub(count_type, WN_Ldid(Pointer_Mtype, 0, next, ptr_ty),
                       WN_Ldid(Pointer_Mtype, 0, first, ptr_ty));
    WN *done = WN_Div(count_type, bytes,
      WN_Intconst(count_type, context.getTypeSizeInChars(element).getQuantity()));
    cleanup = ArrayCleanupCall(element, WN_Ldid(Pointer_Mtype, 0, first, ptr_ty), done, spos);
  }
  ExpressionCleanupScope cleanup_scope(cleanup ? ST_st_idx(next) : ST_IDX_ZERO, cleanup);
  if (const InitListExpr *list = dyn_cast<InitListExpr>(init))
    EmitNewArrayList(list, WN_Intconst(count_type, cat->getSize().getZExtValue()), next, spos);
  else
    EmitNewArrayFill(init, WN_Intconst(count_type, context.getConstantArrayElementCount(cat)),
                     next, spos);
}

WN *WhirlExprBuilder::NewClassArrayCleanup(const CXXNewExpr *expr, QualType element,
                                          ST *array, ST *next, WN *allocation,
                                          INT64 cookie, SRCPOS spos) {
  const CXXRecordDecl *record = element->getAsCXXRecordDecl();
  const FunctionDecl *deallocate = expr->getOperatorDelete();
  if (record->hasTrivialDestructor() && !deallocate)
    return NULL;

  const TY_IDX ptr_ty = ST_type(next);
  const TYPE_ID count_type = _builder->TB().GetUIntPtrMType();
  const INT64 stride = _builder->Context()->getTypeSizeInChars(element).getQuantity();
  WN *cleanup = WN_CreateBlock();
  if (!record->hasTrivialDestructor()) {
    WN *first = WN_Ldid(Pointer_Mtype, 0, array, ST_type(array));
    WN *end = WN_Ldid(Pointer_Mtype, 0, next, ptr_ty);
    WN *bytes = WN_Sub(count_type, end, WN_COPY_Tree(first));
    WN *count = WN_Div(count_type, bytes, WN_Intconst(count_type, stride));
    WN *destroy = ArrayCleanupCall(element, first, count, spos);
    WN_INSERT_BlockLast(cleanup, destroy);
  }

  if (WN *release = NewDeallocationCall(expr, array, allocation, cookie, stride, spos))
    WN_INSERT_BlockLast(cleanup, release);
  return cleanup;
}

Result
WhirlExprBuilder::ConvertCXXNewExpr(const clang::CXXNewExpr *expr) {
  ASTContext &context = *_builder->Context();
  QualType type = expr->getAllocatedType();
  QualType base_element = expr->isArray() ? context.getBaseElementType(type) : type;
  TY_IDX arr_ty = _builder->TB().ConvertType(type);
  SRCPOS spos = SetSrcPos(getLocation(expr));

  FunctionDecl *nw_func = expr->getOperatorNew();
  const bool nonthrowing = _builder->DeclBuilder().Call_nothrow(nw_func);
  bool need_cookie = false;
  if (expr->isArray() && !nw_func->isReservedGlobalPlacementOperator()) {
    need_cookie = expr->doesUsualArrayDeleteWantSize() ||
                  base_element.isDestructedType() == QualType::DK_cxx_destructor;
  }
  const INT64 cookie_prefix = need_cookie ? ArrayCookiePrefix(context, base_element) : 0;
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  Is_True(TY_kind(ty_idx) == KIND_POINTER, ("not ptr type"));
  ST *tmp_st = Create_tmp_sym(Make_Pointer_Type(arr_ty), ".nwm.mptr", spos);
  WN *invalid = NULL;
  WN *outer_count = NULL;
  WN *elem_count = NULL;
  WN *size_wn = NULL;
  TYPE_ID machine_uint_ty = _builder->TB().GetUIntPtrMType();
  const INT64 element_size = context.getTypeSizeInChars(type).getQuantity();
  const Expr *init = expr->hasInitializer() ? expr->getInitializer() : NULL;
  const InitListExpr *array_init = expr->isArray() ? dyn_cast_or_null<InitListExpr>(init) : NULL;
  const CXXConstructExpr *array_ctor = expr->isArray() ? dyn_cast_or_null<CXXConstructExpr>(init) : NULL;
  const bool class_init = base_element->isRecordType() &&
    (array_init || (array_ctor && !array_ctor->getConstructor()->isTrivial()));
  const StringLiteral *string_init = array_init && array_init->isStringLiteralInit()
    ? dyn_cast<StringLiteral>(array_init->getInit(0)->IgnoreParens()) : NULL;
  if (!expr->isArray()) {
    size_wn = WN_Intconst(machine_uint_ty, element_size ? element_size : 1);
  } else {
    const Expr *bound = getArraySize(expr);
    // Preserve the original signedness and width before conversion to size_t.
    while (const ImplicitCastExpr *cast = dyn_cast<ImplicitCastExpr>(bound)) {
      if (cast->getCastKind() != CK_IntegralCast) break;
      bound = cast->getSubExpr();
    }
    WN *raw = ConvertToNode(bound);
    TYPE_ID raw_ty = WN_rtype(raw);
    WN *saved = WGEN_StidTemp(MTYPE_To_TY(raw_ty), raw, ".new.count");
    WN_Set_Linenum(saved, spos);
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), saved);
    raw = WN_Ldid(raw_ty, WN_offset(saved), WN_st(saved), MTYPE_To_TY(raw_ty));
    const INT64 stride = element_size ? element_size : 1;
    if (_builder->Context()->getLangOpts().CPlusPlus11) {
      TYPE_ID check_ty = MTYPE_byte_size(raw_ty) > MTYPE_byte_size(machine_uint_ty)
                           ? MTYPE_U8 : machine_uint_ty;
      const UINT64 maximum = (((UINT64)1 << (MTYPE_byte_size(machine_uint_ty) * 8 - 1)) - 1
                              - cookie_prefix) / stride;
      invalid = WN_GT(check_ty, WN_Type_Conversion(WN_COPY_Tree(raw), check_ty),
                       WN_Intconst(check_ty, maximum));
      if (array_init) {
        // A string initializes one array element per code unit, including NUL.
        const UINT64 minimum = string_init ? UINT64(string_init->getLength()) + 1
                                           : array_init->getNumInits();
        WN *too_short = WN_LT(check_ty,
          WN_Type_Conversion(WN_COPY_Tree(raw), check_ty),
          WN_Intconst(check_ty, minimum));
        invalid = WN_Binary(OPR_LIOR, MTYPE_I4, invalid, too_short);
      }
    }
    elem_count = WN_Type_Conversion(raw, machine_uint_ty);
    if (class_init && array_init)
      outer_count = WN_COPY_Tree(elem_count);
    size_wn = WN_Mpy(machine_uint_ty, WN_COPY_Tree(elem_count),
                      WN_Intconst(machine_uint_ty, stride));
    // A multidimensional allocation is sized by rows, but its cookie and
    // constructor loop count the innermost elements.
    if (const ConstantArrayType *row = context.getAsConstantArrayType(type))
      elem_count = WN_Mpy(machine_uint_ty, elem_count,
          WN_Intconst(machine_uint_ty, context.getConstantArrayElementCount(row)));
    WN *saved_size = WGEN_StidTemp(MTYPE_To_TY(machine_uint_ty), size_wn, ".new.bytes");
    WN_Set_Linenum(saved_size, spos);
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), saved_size);
    size_wn = WN_Ldid(machine_uint_ty, WN_offset(saved_size), WN_st(saved_size),
                       MTYPE_To_TY(machine_uint_ty));
  }
  WN *failure = WN_CreateBlock();
  if (invalid) {
    if (nonthrowing) {
      WN_INSERT_BlockLast(failure, WN_Stid(TY_mtype(ty_idx), 0, tmp_st, ty_idx,
                                          WN_Intconst(Pointer_Mtype, 0)));
    } else {
      static ST *bad_length;
      if (!bad_length)
        bad_length = Create_function("__cxa_throw_bad_array_new_length",
                                      MTYPE_To_TY(MTYPE_V), TY_IDX_ZERO);
      WN *call = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, 0);
      WN_st_idx(call) = ST_st_idx(bad_length);
      WN_Set_Call_Default_Flags(call);
      Mark_call_region(call);
      WN_Set_Linenum(call, spos);
      WN_INSERT_BlockLast(failure, call);
    }
  }
  NewExprBranch allocation_branch(invalid, failure, spos);

  // convert operator new
  ST_IDX func_sym_idx = _builder->Get_func_st(nw_func);
  Is_True(func_sym_idx, ("bad func st"));

  WN *call_blk = WN_CreateBlock();
  TY_IDX ret_ty_idx = _builder->TB().ConvertType(nw_func->getReturnType());

  // create wn to call new
  INT p_arg_n = expr->getNumPlacementArgs();
  WN *call_wn = WN_Create(OPR_CALL, TY_mtype(ret_ty_idx), MTYPE_V, 1 + p_arg_n);
  WN_Set_Linenum(call_wn, spos);
  WN_st_idx(call_wn) = func_sym_idx;
  WN_kid(call_wn, 0) = WGEN_CreateParm(machine_uint_ty, size_wn,
                                       MTYPE_To_TY(machine_uint_ty));
  if (!_builder->DeclBuilder().Call_nothrow(nw_func))
    Mark_call_region(call_wn);

  for (INT i = 0; i < p_arg_n; ++i) {
    const Expr *parg = expr->getPlacementArg(i);
    TY_IDX parg_ty = _builder->TB().ConvertType(parg->getType());
    WN *parg_wn = ConvertToNode(parg);
    if (parg->isGLValue())
      parg_ty = Make_Pointer_Type(parg_ty);
    if (emit_exceptions && expr->getOperatorDelete() && (class_init || (!expr->isArray() && init))) {
      // Landing pads can run after arbitrary constructor code. Keep the
      // original placement arguments available independently of registers.
      TY_IDX saved_ty = parg_ty;
      Set_TY_is_volatile(saved_ty);
      ST *saved = Create_tmp_sym(saved_ty, ".new.placement", spos);
      const TYPE_ID mtype = TY_mtype(saved_ty);
      WN *save = WN_Stid(mtype, 0, saved, saved_ty, parg_wn);
      WN_Set_Linenum(save, spos);
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), save);
      parg_wn = WN_Ldid(mtype, 0, saved, saved_ty);
    }
    WN_kid(call_wn, i + 1) = WGEN_CreateParm(WN_rtype(parg_wn), parg_wn, parg_ty);
  }
  WN_INSERT_BlockLast(call_blk, call_wn);
  WN_Set_Linenum(call_blk, spos);

  WN *ret = WN_Ldid(TY_mtype(ret_ty_idx), -1, Return_Val_Preg, ret_ty_idx);
  WN *comma = WGEN_CreateComma(WN_rtype(ret), call_blk, ret);

  WN *st_wn = WN_Stid(TY_mtype(ty_idx), 0, tmp_st, ty_idx, comma);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
  WN_Set_Linenum(st_wn, spos);

  // The array cookie (Itanium C++ ABI 2.7): the element count before the
  // array when delete[] must destroy the elements or pass the size;
  // never for placement new[]. delete[] reads it back.
  WN *is_null = nonthrowing ? WN_EQ(Pointer_Mtype,
    WN_Ldid(TY_mtype(ty_idx), 0, tmp_st, ty_idx), WN_Intconst(Pointer_Mtype, 0)) : NULL;
  NewExprBranch initialization_branch(is_null, WN_CreateBlock(), spos);
  if (need_cookie) {
    WN *blk = WhirlBlockUtil::getCurrentBlock();
    TYPE_ID rtype = WN_rtype(size_wn);
    WN *allocation_size = WN_Add(rtype, WN_COPY_Tree(size_wn),
                                 WN_Intconst(rtype, cookie_prefix));
    WN_kid(call_wn, 0) = WGEN_CreateParm(machine_uint_ty, allocation_size,
                                         MTYPE_To_TY(machine_uint_ty));
    WN *ldid = WN_Ldid(TY_mtype(ret_ty_idx), 0, tmp_st, ret_ty_idx);
    WN *add_wn = WN_Add(Pointer_Mtype, ldid,
                        WN_Intconst(Pointer_Mtype, cookie_prefix));
    WN *adj = WN_Stid(TY_mtype(ret_ty_idx), 0, tmp_st, ret_ty_idx, add_wn);
    WN_INSERT_BlockLast(blk, adj);
    WN_Set_Linenum(adj, spos);
    TY_IDX ptr_ty = Make_Pointer_Type(MTYPE_To_TY(machine_uint_ty));
    ldid = WN_Ldid(TY_mtype(ret_ty_idx), 0, tmp_st, ret_ty_idx);
    WN *istr_wn = WN_Istore(machine_uint_ty, -MTYPE_byte_size(machine_uint_ty), ptr_ty, ldid,
                            WN_COPY_Tree(elem_count), 0);
    WN_INSERT_BlockLast(blk, istr_wn);
    WN_Set_Linenum(istr_wn, spos);
  }

  if (!expr->hasInitializer()) {
    // done, return st contains the new result
    return Result::nwSym(ST_st_idx(tmp_st), ty_idx);
  }

  if (!expr->isArray()) {
    if (isa<ImplicitValueInitExpr>(init)) {
      EmitNewZeroInitialization(type, WN_Ldid(Pointer_Mtype, 0, tmp_st, ty_idx),
                                ty_idx, WN_COPY_Tree(size_wn), NULL, spos);
      return Result::nwSym(ST_st_idx(tmp_st), ty_idx);
    }
    WN *release = emit_exceptions
      ? NewDeallocationCall(expr, tmp_st, call_wn, 0, element_size, spos) : NULL;
    EH_part eh_part;
    WN *part = WhirlBlockUtil::nwBlock();
    ExpressionCleanupScope cleanup_scope(release ? ST_st_idx(tmp_st) : ST_IDX_ZERO, release);

    const CXXConstructExpr *ctor = dyn_cast<CXXConstructExpr>(init);
    if (ctor && ctor->requiresZeroInitialization())
      EmitNewZeroInitialization(type, WN_Ldid(Pointer_Mtype, 0, tmp_st, ty_idx),
                                ty_idx, WN_COPY_Tree(size_wn), NULL, spos);
    if (!ctor || !ctor->getConstructor()->isTrivial() ||
        ctor->getConstructor()->isCopyOrMoveConstructor()) {
      Result dest = Result::nwNode(WN_Ldid(Pointer_Mtype, 0, tmp_st, ty_idx), ty_idx);
      const bool defer = _defer_constructor_regions;
      _defer_constructor_regions = true;
      Result value = ConvertExpr(init, dest);
      _defer_constructor_regions = defer;
      if (!value.isNone() && !(value.isNode() && value.Node() == dest.Node())) {
        if (value.isNode() && OPERATOR_is_stmt(WN_operator(value.Node())))
          WN_INSERT_BlockLast(part, value.Node());
        else {
          Result store = EmitAssignNode(dest, value, arr_ty, R_NVALUE);
          WN_INSERT_BlockLast(part, store.Node());
        }
      }
    }
    WhirlBlockUtil::popCurrentBlock();
    WhirlStmtBuilder(_builder).Append_eh_statements(WhirlBlockUtil::getCurrentBlock(), part);
  }
  else {
    Is_True(elem_count != NULL && size_wn != NULL,
            ("elem count or size is null"));
    if (class_init) {
      const TY_IDX ptr_ty = Make_Pointer_Type(_builder->TB().ConvertType(base_element));
      ST *next = Create_tmp_sym(ptr_ty, ".new.next", spos);
      WN *start = WN_Stid(Pointer_Mtype, 0, next, ptr_ty,
                          WN_Ldid(Pointer_Mtype, 0, tmp_st, ty_idx));
      WN_Set_Linenum(start, spos);
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), start);
      WN *cleanup = emit_exceptions
        ? NewClassArrayCleanup(expr, base_element, tmp_st, next, call_wn, cookie_prefix, spos)
        : NULL;
      ExpressionCleanupScope cleanup_scope(cleanup ? ST_st_idx(next) : ST_IDX_ZERO, cleanup);
      if (array_init)
        EmitNewArrayList(array_init, outer_count, next, spos);
      else
        EmitNewArrayFill(array_ctor, elem_count, next, spos);
      return Result::nwSym(ST_st_idx(tmp_st), ty_idx);
    }
    if (array_init) {
      Result result = Result::nwSym(ST_st_idx(tmp_st), ty_idx);
      UINT64 bytes;
      if (string_init) {
        bytes = UINT64(string_init->getByteLength()) + element_size;
        TY_IDX literal_ty = _builder->TB().ConvertType(string_init->getType());
        WN *dest = WN_Ldid(Pointer_Mtype, 0, tmp_st, ty_idx);
        GenMstoreForString(dest, ConvertToNode(string_init), literal_ty,
                           string_init->getByteLength(), 0, spos);
      } else {
        if (array_init->getNumInits()) {
          Result dest = result;
          dest.SetRef();
          Result ret = ConvertInitListExpr(array_init, dest);
          Is_True(ret.isNone(), ("result is not none"));
          result = Result::nwNode(dest.GetLValue(), ty_idx);
        }
        // These value-initialized elements have an all-zero representation.
        const Expr *filler = array_init->getArrayFiller();
        if (!filler || !isa<ImplicitValueInitExpr>(filler) ||
            !(base_element->isArithmeticType() || base_element->isEnumeralType() ||
              base_element->isPointerType() || base_element->isNullPtrType()))
          return result;
        bytes = UINT64(array_init->getNumInits()) * element_size;
      }
      WN *tail_size = WN_Sub(machine_uint_ty, WN_COPY_Tree(size_wn),
                             WN_Intconst(machine_uint_ty, bytes));
      WN *tail = WN_CreateMstore(bytes, ty_idx, WN_Intconst(MTYPE_I4, 0),
                                WN_Ldid(Pointer_Mtype, 0, tmp_st, ty_idx), tail_size);
      WN_Set_Linenum(tail, spos);
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), tail);
      return result;
    }
    Is_True(isa<ImplicitValueInitExpr>(init) ||
            (array_ctor && array_ctor->getConstructor()->isTrivial()),
            ("unhandled array initializer"));
    if (!array_ctor || array_ctor->requiresZeroInitialization())
      EmitNewZeroInitialization(base_element, WN_Ldid(Pointer_Mtype, 0, tmp_st, ty_idx),
                                ty_idx, WN_COPY_Tree(size_wn), WN_COPY_Tree(elem_count), spos);
  }

  return Result::nwSym(ST_st_idx(tmp_st), ty_idx);
}

Result
WhirlExprBuilder::EmitCXXNewDeleteCall(const CallExpr *expr,
                                       bool is_delete) {
  const FunctionProtoType *pu_type =
    expr->getCallee()->getType()->castAs<FunctionProtoType>();

  ASTContext &Ctx = (*(_builder->Context()));
  DeclarationName Name = Ctx.DeclarationNames
    .getCXXOperatorName(is_delete? OO_Delete :OO_New);

  WN *size_wn;
  TYPE_ID machine_uint_ty = _builder->TB().GetUIntPtrMType();
  for (auto *Decl : Ctx.getTranslationUnitDecl()->lookup(Name))
    if (auto *func = dyn_cast<FunctionDecl>(Decl))
      if (Ctx.hasSameType(func->getType(), QualType(pu_type, 0))) {
        size_wn = WN_Intconst(machine_uint_ty, 1);
        ST_IDX func_sym_idx = _builder->Get_func_st(func);
        Is_True(func_sym_idx, ("bad func st"));
        TY_IDX ret_ty_idx = _builder->TB().ConvertType(func->getReturnType());
        TYPE_ID ret_mtype = TY_mtype(ret_ty_idx);

        WN *call_wn = WN_Create(OPR_CALL, ret_mtype, MTYPE_V, 1);
        WN_Set_Linenum(call_wn, SetSrcPos(getLocation(func)));
        WN_st_idx(call_wn) = func_sym_idx;
        if (!_builder->DeclBuilder().Call_nothrow(func))
          Mark_call_region(call_wn);

        WN_kid(call_wn, 0) = WGEN_CreateParm(machine_uint_ty, size_wn,
                                             MTYPE_To_TY(machine_uint_ty));
        if (ret_mtype == MTYPE_V)
          return Result::nwNode(call_wn, ret_ty_idx);

        WN *call_blk = WN_CreateBlock();
        WN_INSERT_BlockLast(call_blk, call_wn);
        WN *ret = WN_Ldid(ret_mtype, -1, Return_Val_Preg, ret_ty_idx);
        WN *comma = WGEN_CreateComma(ret_mtype, call_blk, ret);
        return Result::nwNode(comma, ret_ty_idx);
      }
  Is_True(false, ("no matching deallocation function"));
  return Result::nwNone();
}

Result
WhirlExprBuilder::ConvertCXXConstCastExpr(const CXXConstCastExpr *expr) {
  TRACE_FUNC();
  Result r = ConvertCastExpr(cast<CastExpr>(expr));
  return r;
}

Result
WhirlExprBuilder::ConvertCXXConstructExpr(const CXXConstructExpr *expr,
                                          Result dest, CXXCtorType ctor,
                                          bool array_element) {
  TRACE_FUNC();
  SRCPOS spos = SetSrcPos(getLocation(expr));
  const clang::CXXConstructorDecl *ctor_decl = expr->getConstructor();
  // Elide the constructor if we're constructing from a temporary.
  if (expr->isElidable()) {
    if (expr->getArg(0)->isTemporaryObject(*(_builder->Context()), ctor_decl->getParent())) {
      return ConvertExpr(expr->getArg(0), dest);
    }
  }

  ASTContext &context = *_builder->Context();
  const QualType type = array_element ? context.getBaseElementType(expr->getType())
                                     : expr->getType();
  TY_IDX ty_idx = _builder->TB().ConvertType(type);
  Is_True(TY_kind(ty_idx) == KIND_STRUCT ||
          TY_kind(ty_idx) == KIND_ARRAY, ("shoule be struct or struct array"));
  TY_IDX ty_ptr_idx = Make_Pointer_Type(ty_idx);

  // create the first parm for *`this'
  if (dest.isNone()) {
    // create tmp local st
    ST *tmp_st = Create_tmp_sym(ty_idx, "ctor.tmp", spos);
    dest = Result::nwSym(ST_st_idx(tmp_st), ty_idx);
  }

  // Each element evaluates the default arguments, and is destroyed if a later
  // one throws.
  if (!array_element && type->isArrayType() &&
      context.getAsConstantArrayType(type) &&
      context.getConstantArrayElementCount(context.getAsConstantArrayType(type)) != 0 &&
      (expr->getNumArgs() || ctor_decl->getParent()->hasNonTrivialDestructor()) &&
      !ctor_decl->isTrivial()) {
    EmitClassArray(expr, dest.GetLValue(), spos);
    return dest;
  }

  WN_VECTOR args;
  for (UINT i = 0; i < expr->getNumArgs(); ++i) {
    const Expr *arg = expr->getArg(i);
    QualType arg_type = arg->getType();
    TY_IDX arg_ty = _builder->TB().ConvertType(arg_type);
    const bool indirect = WhirlTypeBuilder::IsIndirectArgument(arg_type) && !arg->isGLValue();
    WN *arg_wn = indirect ? ConvertExpr(arg).GetLValue() : ConvertToNode(arg);
    if (arg->isGLValue() || indirect)
      arg_ty = Make_Pointer_Type(arg_ty);
    args.push_back(pair<WN *, TY_IDX>(arg_wn, arg_ty));
  }

  WN *call_wn = EmitCXXConstructCall(ctor_decl, dest, ctor, args);
  Is_True(call_wn != NULL &&
          OPERATOR_is_stmt(WN_operator(call_wn)), ("bad call"));
  WN_Set_Linenum(call_wn, SetSrcPos(getLocation(expr)));

  const ConstantArrayType *cat = context.getAsConstantArrayType(type);
  if (cat && OPERATOR_is_call(WN_operator(call_wn))) {
    Is_True(TY_kind(ty_idx) == KIND_ARRAY, ("invalid ty"));
    unsigned num_elem = cat->getSize().getZExtValue();
    while (cat->getElementType()->isConstantArrayType()) {
      cat = _builder->Context()->getAsConstantArrayType(cat->getElementType());
      num_elem *= cat->getSize().getZExtValue();
    }
    TY_IDX ele_ty = _builder->TB().ConvertType(cat->getElementType());
    Is_True(TY_kind(ele_ty) != KIND_ARRAY, ("bad elem type"));
    TY_IDX ptr_ty = Make_Pointer_Type(ele_ty);

    WN *targ_wn = WN_kid0(WN_kid0(call_wn));
    WN *st_wn = WGEN_StidTemp(ptr_ty, targ_wn, (".targ.iter"));
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
    WN_Set_Linenum(st_wn, spos);

    WN *ld_wn = WN_Ldid(Pointer_Mtype, WN_offset(st_wn), WN_st(st_wn), ptr_ty);
    WN_kid0(WN_kid0(call_wn)) = ld_wn;
    WN *elem_wn = WN_Intconst(num_elem > INT_MAX ? MTYPE_I8 : MTYPE_I4,
                              num_elem);
    WN *parm[1] = { st_wn };
    call_wn = ConvertConstantArray(ele_ty, elem_wn, call_wn, parm, 1);
  }

  // Capture the live argument temporaries before the destination object
  // enters the cleanup stack. Each constructor has its own unwind region.
  if (emit_exceptions && !_defer_constructor_regions && OPERATOR_is_call(WN_operator(call_wn)) &&
      !_builder->DeclBuilder().Call_nothrow(ctor_decl)) {
    WhirlStmtBuilder stmt_builder(_builder);
    call_wn = stmt_builder.Setup_eh_region(call_wn, spos, false);
  }

  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), call_wn);
  return dest;
}

Result
WhirlExprBuilder::ConvertCXXDeleteExpr(const clang::CXXDeleteExpr *expr) {
  FunctionDecl *del_decl = expr->getOperatorDelete();
  TY_IDX ret_ty_idx = _builder->TB().ConvertType(del_decl->getReturnType());
  TY_IDX parm_ty =
    _builder->TB().ConvertType(del_decl->getParamDecl(0)->getType());

  // get operator delete
  ST_IDX del_func_sym_idx = _builder->Get_func_st(del_decl);
  Is_True(del_func_sym_idx, ("bad del func st"));

  SRCPOS spos = SetSrcPos(getLocation(expr));
  // convert pointer to be deleted
  Result r = ConvertExpr(expr->getArgument());
  TY_IDX ptr_ty = r.Ty();
  Is_True(TY_kind(r.Ty()) == KIND_POINTER, ("not ptr type"));

  WN *ldid_wn = r.GetRValue();
  Is_True(OPERATOR_is_expression(WN_operator(ldid_wn)),
          ("not expr"));

  ldid_wn = Handle_expr_for_copy(WhirlBlockUtil::getCurrentBlock(),
                                 ldid_wn, ptr_ty, spos, ".dl.ptr");

  ASTContext &context = *_builder->Context();
  QualType element = expr->getDestroyedType();
  if (expr->isArrayForm())
    element = context.getBaseElementType(element);
  const CXXRecordDecl *record_decl = element->getAsCXXRecordDecl();

  // Nothing happens for a null pointer (no destructor, no operator
  // delete): the work below goes in an IF on the pointer.
  WN *null_test = WN_NE(Pointer_Mtype, WN_COPY_Tree(ldid_wn),
                        Gen_null_const(MTYPE_To_TY(Pointer_Mtype)));
  WN *body = WhirlBlockUtil::nwBlock();

  // delete p with a virtual destructor: the deleting destructor (D0) from
  // p's vtable destroys the complete object and frees it with the right
  // operator delete (Itanium C++ ABI 2.5).
  if (record_decl && !expr->isArrayForm() &&
      record_decl->getDestructor() &&
      record_decl->getDestructor()->isVirtual() &&
      !record_decl->hasAttr<FinalAttr>()) {
    const CXXDestructorDecl *dtor_decl = record_decl->getDestructor();
    ItaniumVTableContext *vt_ctx =
      cast<ItaniumVTableContext>(_builder->Context()->getVTableContext());
    UINT64 slot = vt_ctx->getMethodVTableIndex(
                    GlobalDecl(dtor_decl, CXXDtorType::Dtor_Deleting).getCanonicalDecl());
    TYPE_ID uintptr_ty = _builder->TB().GetUIntPtrMType();
    TY_IDX func_ty = _builder->TB().ConvertType(dtor_decl->getType());
    WN *icall = WN_Icall(MTYPE_V, MTYPE_V, 2, func_ty);
    WN_Set_Linenum(icall, spos);
    WN_Set_Call_Default_Flags(icall);
    WN_Set_Call_Is_Virtual(icall);
    if (!_builder->DeclBuilder().Call_nothrow(dtor_decl))
      Mark_call_region(icall);
    WN_kid(icall, 0) = WGEN_CreateParm(Pointer_Mtype, WN_COPY_Tree(ldid_wn),
                                       ptr_ty);
    WN *vptr = WN_Iload(uintptr_ty, 0, ptr_ty, WN_COPY_Tree(ldid_wn), 0);
    WN_kid(icall, 1) = WN_Iload(uintptr_ty, slot * MTYPE_byte_size(Pointer_Mtype),
                                Make_Pointer_Type(func_ty), vptr, 0);
    WN_INSERT_BlockLast(body, icall);
    WhirlBlockUtil::popCurrentBlock();
    WN *if_wn = WN_CreateIf(null_test, body, WN_CreateBlock());
    WN_Set_Linenum(if_wn, spos);
    return Result::nwNode(if_wn, 0);
  }

  // delete[] of an array with a cookie (see ConvertCXXNewExpr) that only
  // records the size for operator delete[]: free from the cookie.
  bool dtor_loop = record_decl && !record_decl->hasTrivialDestructor();
  bool cookie = expr->isArrayForm() &&
                (dtor_loop || expr->doesUsualArrayDeleteWantSize());
  const bool sized = del_decl->getNumParams() >= 2;
  const INT64 cookie_prefix = cookie ? ArrayCookiePrefix(context, element) : 0;
  const TYPE_ID count_mtype = _builder->TB().GetUIntPtrMType();
  const TY_IDX count_ty = MTYPE_To_TY(count_mtype);
  if (expr->isArrayForm() && dtor_loop && emit_exceptions &&
      !_builder->DeclBuilder().Call_nothrow(record_decl->getDestructor())) {
    static ST *vec_delete2 =
      Create_function("__cxa_vec_delete2", MTYPE_To_TY(MTYPE_V), TY_IDX_ZERO);
    static ST *vec_delete3 =
      Create_function("__cxa_vec_delete3", MTYPE_To_TY(MTYPE_V), TY_IDX_ZERO);
    ST *dtor = ST_ptr(_builder->Get_func_st(
      GlobalDecl(record_decl->getDestructor(), Dtor_Complete)));
    ST *dealloc = ST_ptr(del_func_sym_idx);
    Set_ST_addr_saved(dtor);
    Set_ST_addr_saved(dealloc);
    WN *call = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, 5);
    WN_st_idx(call) = ST_st_idx(sized ? vec_delete3 : vec_delete2);
    WN_Set_Call_Default_Flags(call);
    WN_Set_Linenum(call, spos);
    const INT64 stride = context.getTypeSizeInChars(element).getQuantity();
    WN_kid(call, 0) = WGEN_CreateParm(Pointer_Mtype, ldid_wn, ptr_ty);
    WN_kid(call, 1) = WGEN_CreateParm(count_mtype, WN_Intconst(count_mtype, stride), count_ty);
    WN_kid(call, 2) = WGEN_CreateParm(count_mtype, WN_Intconst(count_mtype, cookie_prefix), count_ty);
    WN_kid(call, 3) = WGEN_CreateParm(Pointer_Mtype, WN_Lda(Pointer_Mtype, 0, dtor),
                                      Make_Pointer_Type(ST_type(dtor)));
    WN_kid(call, 4) = WGEN_CreateParm(Pointer_Mtype, WN_Lda(Pointer_Mtype, 0, dealloc),
                                      Make_Pointer_Type(ST_type(dealloc)));
    Mark_call_region(call);
    WN_INSERT_BlockLast(body, call);
    WhirlBlockUtil::popCurrentBlock();
    WN *result = WN_CreateIf(null_test, body, WN_CreateBlock());
    WN_Set_Linenum(result, spos);
    return Result::nwNode(result, 0);
  }

  WN *count = NULL;
  if (cookie && (dtor_loop || sized)) {
    WN *load = WN_Iload(count_mtype, -MTYPE_byte_size(count_mtype), count_ty,
                        WN_COPY_Tree(ldid_wn));
    WN *save = WGEN_StidTemp(count_ty, load, ".da.size");
    WN_Set_Linenum(save, spos);
    WN_INSERT_BlockLast(body, save);
    count = WN_Ldid(count_mtype, WN_offset(save), WN_st(save), count_ty);
  }

  // call destructor before convert delete expr
  if (dtor_loop) {
    const CXXDestructorDecl *dtor_decl = record_decl->getDestructor();
    GlobalDecl gd(dtor_decl, CXXDtorType::Dtor_Complete);
    ST_IDX st_idx = _builder->Get_func_st(gd);
    Is_True(st_idx, ("bad dtor st"));

    // generate call to dtor
    WN *dtor_call = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, 1);
    WN_Set_Linenum(dtor_call, SetSrcPos(getLocation(expr)));
    WN_st_idx(dtor_call) = st_idx;
    WN_Set_Call_Default_Flags(dtor_call);
    if (!_builder->DeclBuilder().Call_nothrow(dtor_decl))
      Mark_call_region(dtor_call);

    // get destroyed obj type
    TY_IDX obj_ty = _builder->TB().ConvertType(record_decl->getTypeForDecl());
    Is_True(TY_kind(obj_ty) == KIND_STRUCT, ("not struct type"));
    TY_IDX obj_ptr_ty = Make_Pointer_Type(obj_ty);

    if (expr->isArrayForm()) {
      const INT64 stride = context.getTypeSizeInChars(element).getQuantity();
      WN *bytes = WN_Mpy(count_mtype, WN_COPY_Tree(count), WN_Intconst(count_mtype, stride));
      WN *end = WN_Add(Pointer_Mtype, WN_COPY_Tree(ldid_wn), bytes);
      WN *st_wn = WGEN_StidTemp(obj_ptr_ty, end, ".da.iter");
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
      WN_Set_Linenum(st_wn, spos);

      // generate a loop to destruct all elements
      WN *obj_wn = WN_Ldid(Pointer_Mtype, WN_offset(st_wn), WN_st(st_wn), obj_ptr_ty);
      WN_kid(dtor_call, 0) = WGEN_CreateParm(Pointer_Mtype, obj_wn, obj_ptr_ty);
      WN *parm[1] = { st_wn };
      WN *loop = ConvertConstantArray(obj_ty, WN_COPY_Tree(count), dtor_call, parm, 1, -stride);
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), loop);
    }
    else {
      // call dtor on this object
      WN_kid(dtor_call, 0) = WGEN_CreateParm(WN_rtype(ldid_wn),
                                             WN_COPY_Tree(ldid_wn),
                                             WN_ty(ldid_wn));
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), dtor_call);
    }
  }
  // call operator delete (with the size, for operator delete(void *,
  // size_t): the object's, or for an array the cookie's count times the
  // element's plus the cookie)
  UINT nparm = sized ? 2 : 1;
  WN *call_wn = WN_Create(OPR_CALL, TY_mtype(ret_ty_idx), MTYPE_V, nparm);
  WN_Set_Linenum(call_wn, SetSrcPos(getLocation(del_decl)));
  WN_st_idx(call_wn) = del_func_sym_idx;
  if (!_builder->DeclBuilder().Call_nothrow(del_decl))
    Mark_call_region(call_wn);

  if (sized) {
    TY_IDX size_ty = _builder->TB().ConvertType(del_decl->getParamDecl(1)->getType());
    TYPE_ID size_mtype = TY_mtype(size_ty);
    INT64 esz = context.getTypeSizeInChars(element).getQuantity();
    WN *sz;
    if (cookie)
      sz = WN_Add(size_mtype,
                  WN_Mpy(size_mtype, WN_Type_Conversion(count, size_mtype),
                         WN_Intconst(size_mtype, esz)),
                  WN_Intconst(size_mtype, cookie_prefix));
    else
      sz = WN_Intconst(size_mtype, esz);
    WN_kid(call_wn, 1) = WGEN_CreateParm(size_mtype, sz, size_ty);
  }
  if (cookie)
    ldid_wn = WN_Sub(Pointer_Mtype, ldid_wn, WN_Intconst(Pointer_Mtype, cookie_prefix));
  WN_kid(call_wn, 0) = WGEN_CreateParm(TY_mtype(parm_ty), ldid_wn, parm_ty);
  WN_INSERT_BlockLast(body, call_wn);
  WhirlBlockUtil::popCurrentBlock();
  WN *if_wn = WN_CreateIf(null_test, body, WN_CreateBlock());
  WN_Set_Linenum(if_wn, spos);
  return Result::nwNode(if_wn, 0);
}

Result
WhirlExprBuilder::ConvertCXXDefaultArgExpr(const CXXDefaultArgExpr *expr) {
  TRACE_FUNC();
  return ConvertExpr(expr->getExpr());
}

Result
WhirlExprBuilder::ConvertCXXDefaultInitExpr(const CXXDefaultInitExpr *expr, Result dest) {
  TRACE_FUNC();
  return ConvertExpr(expr->getExpr(), dest);
}

INT64
ComputeOffsetHind(ASTContext *ctx, const CXXRecordDecl *src, const CXXRecordDecl *dst) {
  if (src == NULL || dst == NULL)
    return -1;

  CXXBasePaths paths(true,    // FindAmbiguities
                     true,    // RecordPaths
                     false);  // DetectVirtual
  if (!dst->isDerivedFrom(src, paths))
    return -2;

  UINT  pub_paths = 0;
  INT64 ofst = 0;
  for (const CXXBasePath &p : paths) {
    if (p.Access != AS_public)  // ignore non-public inheritance
      continue;
    ++ pub_paths;

    for (const CXXBasePathElement& pe : p) {
      if (pe.Base->isVirtual())
        return -1;
      if (pub_paths > 1)
        continue;
      // accumulate the base class offset
      const ASTRecordLayout &l = ctx->getASTRecordLayout(pe.Class);
      const CXXRecordDecl *base = pe.Base->getType()->getAsCXXRecordDecl();
      ofst += l.getBaseClassOffset(base).getQuantity();
    }
  }

  if (pub_paths == 0)
    return -2;

  if (pub_paths > 1)
    return -3;

  return ofst;
}

Result
WhirlExprBuilder::ConvertBaseToDerivedMemberPointer(const CastExpr *expr) {
  const Expr *sub = expr->getSubExpr();
  const MemberPointerType *exp_mpt = expr->getType()->getAs<MemberPointerType>();
  const MemberPointerType *sub_mpt = sub->getType()->getAs<MemberPointerType>();
  Is_True(exp_mpt != NULL && sub_mpt != NULL,
          ("null expr mpt or sub mpt"));
  const CXXRecordDecl *to_decl = cast<CXXRecordDecl>(exp_mpt->getClass()->getAs<RecordType>()->getDecl());
  const CXXRecordDecl *from_decl = cast<CXXRecordDecl>(sub_mpt->getClass()->getAs<RecordType>()->getDecl());
  INT64 ofst = ComputeOffsetHind(_builder->Context(), from_decl, to_decl);
  Is_True(ofst >= 0, ("bad offset"));
  if (exp_mpt->isMemberDataPointer()) {
    Is_True(sub_mpt->isMemberDataPointer(), ("not member data"));
    Result sub_r = ConvertExpr(sub);
    if (ofst == 0)
      return sub_r;
    TY_IDX to_ty = _builder->TB().ConvertType(expr->getType());
    WN *sub_wn = sub_r.GetRValue();
    Is_True(OPERATOR_is_expression(WN_operator(sub_wn)) &&
            MTYPE_is_integral(WN_rtype(sub_wn)), ("bad sub wn"));
    WN *ret = WN_Add(WN_rtype(sub_wn), sub_wn, WN_Intconst(WN_rtype(sub_wn), ofst));
    return Result::nwNode(ret, to_ty);
  }
  else if (isa<UnaryOperator>(sub) &&
           cast<UnaryOperator>(sub)->getOpcode() == UO_AddrOf) {
    return ConvertCXXMFPFromFA(cast<UnaryOperator>(sub), ofst);
  }
  else {
    Result sub_r = ConvertExpr(sub);
    Is_True(!sub_r.isNone(), ("return none"));
    if (ofst == 0)
      return sub_r;
    WN *sub_wn = sub_r.GetRValue();
    // TODO: have a unique mfp ty_idx
    Is_True(OPERATOR_is_expression(WN_operator(sub_wn)) &&
            WN_rtype(sub_wn) == MTYPE_M &&
            TY_kind(sub_r.Ty()) == KIND_STRUCT &&
            TY_size(sub_r.Ty()) == 2 * MTYPE_byte_size(Pointer_Mtype),
            ("bad return whirl node"));
    return ConvertCXXMFPFromWhirl(sub_wn, sub_r.Ty(), ofst);
  }
}

Result
WhirlExprBuilder::ConvertCXXDynamicCastExpr(const CXXDynamicCastExpr *expr) {
  TRACE_FUNC();
  if (expr->isAlwaysNull()) {
    TY_IDX ty = MTYPE_To_TY(Pointer_Mtype);
    WN *ret = Gen_null_const(ty);
    return Result::nwNode(ret, ty);
  }
  QualType expr_ty = expr->getType();
  Is_True(expr->isGLValue() ||
          expr_ty->isPointerType() ||
          expr_ty->isReferenceType(),
          ("not pointer or reference type"));
  const Expr *sub = expr->getSubExpr();
  QualType sub_ty = sub->getType();
  Is_True(sub->isGLValue() ||
          sub_ty->isPointerType() ||
          sub_ty->isReferenceType(),
          ("not pointer or reference type"));

  // convert types
  TY_IDX to_ty   = _builder->TB().ConvertType(expr_ty);
  TY_IDX from_ty = _builder->TB().ConvertType(sub_ty);
  // canonical types
  if (expr->isGLValue() || expr_ty->isReferenceType())
    to_ty = Make_Pointer_Type(to_ty);
  else
    expr_ty = expr_ty->getPointeeType();
  if (sub->isGLValue() || sub_ty->isReferenceType())
    from_ty = Make_Pointer_Type(from_ty);
  else
    sub_ty = sub_ty->getPointeeType();
  Is_True(TY_kind(to_ty) == KIND_POINTER &&
          TY_kind(from_ty) == KIND_POINTER, ("not pointer type"));

  SRCPOS spos = SetSrcPos(getLocation(expr));
  // handle sub expr
  WN *sub_wn = ConvertToNode(sub);
  Is_True(sub_wn != NULL &&
          OPERATOR_is_expression(WN_operator(sub_wn)), ("not expr"));
  Is_True(WN_rtype(sub_wn) == Pointer_Mtype,
          ("not pointer mtype"));
  sub_wn = Handle_expr_for_copy(WhirlBlockUtil::getCurrentBlock(),
                                sub_wn, from_ty, GetSrcPos(), ".dyncast");

  WN *value = NULL;
  Is_True(sub_ty->isRecordType(), ("sub type of DynamicCast must be a record type"));
  if (expr_ty->isVoidType()) {
    value = EmitAdjustVirtualBase(sub_wn, from_ty, sub_ty->getAsCXXRecordDecl());
  } else {
    // create call to __dynamic_cast
    // TODO: improve __dynamic_cast st later
    static ST* dyncast_st;
    if (dyncast_st == NULL) {
      /*
       * extern "C"
       * void* __dynamic_cast ( const void *sub,
       *                        const abi::__class_type_info *src,
       *                        const abi::__class_type_info *dst,
       *                        std::ptrdiff_t src2dst_offset);
       * sub: source address to be adjusted; nonnull, and since the
       *      source object is polymorphic, *(void**)sub is a virtual
       *      pointer.
       * src: static type of the source object.
       * dst: destination type (the "T" in "dynamic_cast<T>(v)").
       * src2dst_offset: a static hint about the location of the
       *    source subobject with respect to the complete object;
       *    special negative values are:
       *       -1: no hint
       *       -2: src is not a public base of dst
       *       -3: src is a multiple public base type but never a
       *           virtual base type
       *    otherwise, the src type is a unique public nonvirtual
       *    base type of dst at offset src2dst_offset from the
       *    origin of dst.
       */
      TY_IDX ptr_ty = Make_Pointer_Type(MTYPE_To_TY(Pointer_Mtype));
      dyncast_st = Create_function("__dynamic_cast",
                                   ptr_ty,
                                   ptr_ty,
                                   ptr_ty,
                                   ptr_ty,
                                   MTYPE_To_TY(Pointer_Mtype),
                                   TY_IDX_ZERO);
    }
    WN *call_wn = WN_Create(OPR_CALL, Pointer_Mtype, MTYPE_V, 4);
    WN_st_idx(call_wn) = ST_st_idx(dyncast_st);
    WN_Set_Call_Default_Flags(call_wn);
    Mark_call_region(call_wn);

    // from ptr
    WN_kid(call_wn, 0) = WGEN_CreateParm(Pointer_Mtype,
                                         WN_COPY_Tree(sub_wn),
                                         from_ty);
    // from rtti
    ST_IDX from_rtti = _builder->TB().ConvertRTTIForType(sub_ty);
    WN *from_lda = WN_Lda(Pointer_Mtype, 0, ST_ptr(from_rtti));
    Set_ST_addr_saved(ST_ptr(from_rtti));
    Set_ST_addr_passed(ST_ptr(from_rtti));
    WN_kid(call_wn, 1) = WGEN_CreateParm(Pointer_Mtype,
                                         from_lda,
                                         WN_ty(from_lda));
    // to  rtti
    ST_IDX  to_rtti = _builder->TB().ConvertRTTIForType(expr_ty);
    WN *to_lda = WN_Lda(Pointer_Mtype, 0, ST_ptr(to_rtti));
    Set_ST_addr_saved(ST_ptr(to_rtti));
    Set_ST_addr_passed(ST_ptr(to_rtti));
    WN_kid(call_wn, 2) = WGEN_CreateParm(Pointer_Mtype,
                                         to_lda,
                                         WN_ty(to_lda));
    // offset hint
    const CXXRecordDecl *from_decl = sub_ty->getAsCXXRecordDecl();
    const CXXRecordDecl *to_decl = expr_ty->getAsCXXRecordDecl();
    INT64 ofst = ComputeOffsetHind(_builder->Context(), from_decl, to_decl);;
    WN_kid(call_wn, 3) = WGEN_CreateParm(MTYPE_I8,
                                         WN_Intconst(MTYPE_I4, ofst),
                                         MTYPE_To_TY(MTYPE_I4));

    // create comma for call
    WN *comma_blk = WN_CreateBlock();
    WN_INSERT_BlockLast(comma_blk, call_wn);
    WN_Set_Linenum(call_wn, spos);
    WN *call_ret = WN_Ldid(Pointer_Mtype, -1, Return_Val_Preg, to_ty);
    value = WGEN_CreateComma(Pointer_Mtype, comma_blk, call_ret);
  }

  if (expr->isGLValue() && !expr_ty->isVoidType()) {
    // dynamic_cast<T&>: the operand is not null; a failed cast throws
    // std::bad_cast (__cxa_bad_cast), as Clang's code generator does.
    static ST *bad_cast_st;
    if (bad_cast_st == NULL)
      bad_cast_st = Create_function("__cxa_bad_cast", MTYPE_To_TY(MTYPE_V),
                                    TY_IDX_ZERO);
    // (the call's block, with the return value read right after it)
    Is_True(WN_operator(value) == OPR_COMMA, ("dynamic_cast: no call"));
    WN *blk = WN_kid0(value);
    WN *stid = WGEN_StidTemp(to_ty, WN_kid1(value), ".dyncast.ref");
    WN_INSERT_BlockLast(blk, stid);
    WN_Set_Linenum(stid, spos);
    ST *tmp = WN_st(stid);
    WN *throw_blk = WN_CreateBlock();
    WN *call = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, 0);
    WN_st_idx(call) = ST_st_idx(bad_cast_st);
    WN_Set_Call_Default_Flags(call);
    Mark_call_region(call);
    WN_Set_Linenum(call, spos);
    WN_INSERT_BlockLast(throw_blk, call);
    WN *test = WN_EQ(Pointer_Mtype,
                     WN_Ldid(Pointer_Mtype, WN_offset(stid), tmp, to_ty),
                     Gen_null_const(MTYPE_To_TY(Pointer_Mtype)));
    WN *if_wn = WN_CreateIf(test, throw_blk, WN_CreateBlock());
    WN_Set_Linenum(if_wn, spos);
    WN_INSERT_BlockLast(blk, if_wn);
    WN *ret = WGEN_CreateComma(Pointer_Mtype, blk,
                               WN_Ldid(Pointer_Mtype, WN_offset(stid), tmp,
                                       to_ty));
    // the object's address, as for a call returning a reference
    Result r = Result::nwNode(ret, to_ty);
    r.SetRef();
    return r;
  }

  // create null for check fail
  WN *null_wn = Gen_null_const(MTYPE_To_TY(Pointer_Mtype));

  // create cond to check from ptr
  WN *cond = Handle_cond_wn(WN_COPY_Tree(sub_wn));

  // create CSELECT
  WN *cselect = WGEN_CreateCselect(Pointer_Mtype, cond, value, null_wn);
  return Result::nwNode(cselect, to_ty);
}

Result
WhirlExprBuilder::ConvertCXXFunctionalCastExpr(const CXXFunctionalCastExpr *expr, Result dest) {
  TRACE_FUNC();
  Result r = ConvertCastExpr(cast<CastExpr>(expr), dest);
  return r;
}

// gen INITO for MemberFunPointer
static ST_IDX
GenINITOForCXXMFP(TY_IDX ty, INT64 ofst) {
  ST *tmp_st = New_ST(CURRENT_SYMTAB);
  ST_Init(tmp_st, Save_Unique_Str(".init"), CLASS_VAR,
          SCLASS_PSTATIC, EXPORT_LOCAL, ty);
  Set_ST_is_initialized(tmp_st);

  INITV_IDX inv_blk = New_INITV();
  INITV_Init_Block(inv_blk, INITV_Next_Idx());
  INITV_IDX pfn_iv = New_INITV();
  INITV_Init_Integer(pfn_iv, MTYPE_I8, ofst);
  Set_INITV_next(0, pfn_iv);

  INITV_IDX delta_iv = New_INITV();
  INITV_Init_Integer(delta_iv, MTYPE_I8, 0);
  Set_INITV_next(pfn_iv, delta_iv);

  New_INITO(tmp_st, inv_blk);
  return ST_st_idx(tmp_st);
}

Result
WhirlExprBuilder::ConvertCXXMFPToINITV(const Expr *expr, TY_IDX ty) {
  Is_True(TY_kind(ty) == KIND_STRUCT &&
          TY_size(ty) == 2 * MTYPE_byte_size(Pointer_Mtype),
          ("not member function type"));
  const UnaryOperator *unary_expr = cast<UnaryOperator>(expr);
  const Decl *decl = cast<DeclRefExpr>(unary_expr->getSubExpr())->getDecl();
  Is_True(decl != NULL && isa<CXXMethodDecl>(decl),
          ("not cxx method decl"));
  const CXXMethodDecl *method = cast<CXXMethodDecl>(decl);
  // function address or offset in vtable
  if (method->isVirtual()) {
    UINT64 vofst;
    ItaniumVTableContext *vt_ctx
        = cast<ItaniumVTableContext>(_builder->Context()->getVTableContext());
    const clang::CXXDestructorDecl* dtor
        = dyn_cast<clang::CXXDestructorDecl>(method);
    if (dtor)
      vofst = vt_ctx->getMethodVTableIndex(GlobalDecl(dtor, CXXDtorType::Dtor_Complete).getCanonicalDecl());
    else
      vofst = vt_ctx->getMethodVTableIndex(GlobalDecl(method).getCanonicalDecl());
    vofst *= MTYPE_byte_size(Pointer_Mtype);
    // gen INITO for MemberFunPointer
    ST_IDX tmp_st = GenINITOForCXXMFP(ty, vofst + 1);
    return Result::nwSym(tmp_st, ty);
  } else {
    return ConvertCXXMFPFromFA(unary_expr, 0);
  }
}

Result
WhirlExprBuilder::EmitCXXMemberPointerCall(const CXXMemberCallExpr *expr, BOOL retv, Result dest) {
  const BinaryOperator *BO =
    cast<BinaryOperator>(expr->getCallee()->IgnoreParens());
  const Expr *BaseExpr = BO->getLHS();
  const Expr *MemFnExpr = BO->getRHS();

  const MemberPointerType *MPT =
    MemFnExpr->getType()->castAs<MemberPointerType>();

  const FunctionProtoType *FPT =
    MPT->getPointeeType()->castAs<FunctionProtoType>();
  const CXXRecordDecl *RD =
    cast<CXXRecordDecl>(MPT->getClass()->getAs<RecordType>()->getDecl());
  SRCPOS spos = SetSrcPos(getLocation(expr));

  Result base = ConvertExpr(BaseExpr);
  WN *addr = base.GetLValue();
  TY_IDX base_ty = _builder->TB().ConvertType(BaseExpr->getType());
  if (BaseExpr->isGLValue())
    base_ty = Make_Pointer_Type(base_ty);

  TY_IDX fty = _builder->TB().ConvertType(cast<FunctionType>(FPT), FALSE,
                                          RD->getTypeForDecl());

  TY_IDX ret_ty_idx = _builder->TB().ConvertType(expr->getType());
  if (expr->isGLValue())
    ret_ty_idx = Make_Pointer_Type(ret_ty_idx);

  const bool memory_result = !expr->isGLValue() && TY_return_in_mem(ret_ty_idx);
  Result result_object = dest;
  if (memory_result && result_object.isNone())
    result_object = Result::nwSym(ST_st_idx(Create_tmp_sym(ret_ty_idx, ".member_result", spos)), ret_ty_idx);

  // get the member function pointer
  WN *fun_idx, *fun_ptr;
  TY_IDX sub_ty = _builder->TB().ConvertType(MemFnExpr->getType());

  // Ignore parentheses and casts
  const Expr *sub = MemFnExpr->IgnoreParenCasts();
  Result ptr = Result::nwNone();
  if (!(MPT->isMemberFunctionPointer()) ||
      !(isa<UnaryOperator>(sub) &&
        cast<UnaryOperator>(sub)->getOpcode() == UO_AddrOf)) {
    ptr = ConvertExpr(sub);
  } else {
    ptr = ConvertCXXMFPToINITV(sub, sub_ty);
  }

  if (ptr.isNode() && !ptr.IsLValue()) {
    WN *node = ptr.GetRValue();
    // store init_wn into current block, get temp init st
    ST *temp_st = Gen_Temp_Symbol(sub_ty, ".init");
    WN *st_wn = WN_Stid(TY_mtype(sub_ty), 0,
                        temp_st, sub_ty, node);
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
    WN_Set_Linenum(st_wn, spos);
    ptr = Result::nwSym(ST_st_idx(temp_st), sub_ty);
  }

  // get field id
  UINT32 field_id = ptr.FieldId();

  // get field __pfn
  ptr.SetFieldId(field_id + 1);
  Result mem_fun_ptr = ptr.ConvertToRValue(Make_Pointer_Type(fty) /*sub_ty*/);
  Is_True(mem_fun_ptr.isNode(), ("invalid whirl node"));
  fun_ptr = mem_fun_ptr.Node();

  // get field __delta
  ptr.SetFieldId(field_id + 2);
  Result mem_fun_idx = ptr.ConvertToRValue(MTYPE_To_TY(Pointer_Mtype) /*sub_ty*/);
  Is_True(mem_fun_idx.isNode(), ("invalid whirl node"));
  fun_idx = mem_fun_idx.Node();

  WN *parm = WN_Add(WN_rtype(addr), addr, fun_idx);
  WN *icall_wn = WN_Icall(memory_result ? MTYPE_V : TY_mtype(ret_ty_idx), MTYPE_V,
                            expr->getNumArgs() + 2 + memory_result, fty);
  WN_Set_Linenum(icall_wn, spos);
  if (!_builder->DeclBuilder().Call_nothrow(expr->getMethodDecl()))
    Mark_call_region(icall_wn);

  WN *parm_first = WGEN_CreateParm(WN_rtype(parm), parm, base_ty);
  int parm_idx = 0;
  if (memory_result)
    WN_kid(icall_wn, parm_idx++) = WGEN_CreateParm(Pointer_Mtype,
        result_object.GetLValue(), Make_Pointer_Type(ret_ty_idx));
  WN_kid(icall_wn, parm_idx++) = parm_first;
  SetCallParm(expr, icall_wn, parm_idx);

  TYPE_ID mtyp = MTYPE_I8;
  WN *wn = WN_Binary(OPR_BAND, mtyp, fun_ptr,
                     WN_Intconst(mtyp, 1));
  wn = WN_CreateExp1(OPR_EXTRACT_BITS, MTYPE_U4, MTYPE_V, wn);
  WN_set_bit_offset_size(wn, 0, 1);

  TYPE_ID uintptr_ty = _builder->TB().GetUIntPtrMType();
  WN *ilod_vptr_wn = WN_Iload(uintptr_ty, 0, Make_Pointer_Type(fty),
                              WN_COPY_Tree(parm), 0);
  WN *tmp_wn = WN_Iload(uintptr_ty, 0, Make_Pointer_Type(fty),
                        WN_Add(uintptr_ty, ilod_vptr_wn,
                               WN_Sub(mtyp, WN_COPY_Tree(fun_ptr),
                                      WN_Intconst(mtyp, 1))));
  WN *parm3 = WGEN_CreateCselect(uintptr_ty, wn, tmp_wn,
                                 WN_COPY_Tree(fun_ptr));
  WN_kid(icall_wn, parm_idx++) = parm3;
  WN_Set_Call_Default_Flags(icall_wn);

  if (memory_result) {
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), icall_wn);
    return retv ? result_object : Result::nwNone();
  }

  if (retv && !expr->getType()->isVoidType()) {
    WN *blk = WN_CreateBlock();
    WN_INSERT_BlockLast(blk, icall_wn);
    WN *ret = WN_Ldid(TY_mtype(ret_ty_idx), -1, Return_Val_Preg, ret_ty_idx);
    WN *comma = WGEN_CreateComma(WN_rtype(ret), blk, ret);
    Result r = Result::nwNode(comma, ret_ty_idx);
    r.SetRValue();
    return r;
  }

  return Result::nwNode(icall_wn, ret_ty_idx);
}

WN *
WhirlExprBuilder::EmitAdjustVirtualBase(WN *wn, TY_IDX ty_idx, const CXXRecordDecl *decl) {
  Is_True(wn != NULL, ("invalid wn"));
  Is_True(TY_kind(ty_idx) == KIND_POINTER &&
          TY_kind(TY_pointed(ty_idx)) == KIND_STRUCT,
          ("should be pointer type"));

  ASTContext *ast_c = _builder->Context();
  ItaniumVTableContext *vtable_c =
      cast<ItaniumVTableContext>(ast_c->getVTableContext());
  const VTableLayout &layout = vtable_c->getVTableLayout(decl);

  size_t idx = 0;
  for (unsigned j = 0; j < layout.getVTableSize(0); j++) {
    idx++;
    if (layout.vtable_components()[j].getKind() == VTableComponent::CK_RTTI)
      break;
  }
  TYPE_ID machine_uint_ty = _builder->TB().GetUIntPtrMType();
  UINT64 ofst = idx * MTYPE_byte_size(machine_uint_ty);

  // get vptr
  WN *vptr_wn = WN_Iload(machine_uint_ty, 0, TY_pointed(ty_idx), wn, 1);
  // get vtable address
  WN *adjust_vptr_wn = WN_Iload(machine_uint_ty, -ofst,
                                MTYPE_To_TY(MTYPE_I8), vptr_wn);
  WN *ret = WN_Add(machine_uint_ty, WN_COPY_Tree(wn), adjust_vptr_wn);
  return ret;
}

Result
WhirlExprBuilder::ConvertCXXMemberCallExpr(const CXXMemberCallExpr *expr, BOOL retv, Result dest) {
  CXXMethodDecl *md = expr->getMethodDecl();
  const Expr *callee = expr->getCallee()->ignoreParenBaseCasts();
  if (isa<BinaryOperator>(callee)) {
    return EmitCXXMemberPointerCall(expr, retv, dest);
  }
  SRCPOS spos = SetSrcPos(getLocation(expr));

  const MemberExpr *member_expr = cast<MemberExpr>(callee);
  // Unqualified virtual calls dispatch through the object's vtable, including
  // references returned by calls, casts, and direct object expressions.
  if (md->isVirtual() && !member_expr->hasQualifier() &&
      !Is_direct_virtual_call(member_expr->getBase(), md)) {
    Expr *base = member_expr->getBase();
    Result base_r = ConvertExpr(base);
    TY_IDX base_ty_idx = _builder->TB().ConvertType(base->getType());
    if (TY_kind(base_ty_idx) != KIND_POINTER)
      base_ty_idx = Make_Pointer_Type(base_ty_idx);
    Is_True(TY_kind(base_ty_idx) == KIND_POINTER &&
            TY_kind(TY_pointed(base_ty_idx)) == KIND_STRUCT, ("wrong base type"));
#if 0
    // make sure vtable exists
    if (!TY_vtable(TY_pointed(base_ty_idx))) {
      Is_True(base->getType()->isPointerType(), ("not pointer type"));
      const CXXRecordDecl *decl = base->getType()->getPointeeCXXRecordDecl();
      Is_True(decl != NULL, ("null decl"));
      _builder->DeclBuilder().ConvertVTable(decl);
      Is_True(TY_vtable(TY_pointed(base_ty_idx)), ("no vtable for record"));
    }
#endif
    WN *ldid_base_wn = base_r.GetLValue();
    Is_True(OPERATOR_is_expression(WN_operator(ldid_base_wn)) &&
            WN_rtype(ldid_base_wn) == Pointer_Mtype,
            ("Virtual call object is not an address"));
    TY_IDX ret_ty_idx = _builder->TB().ConvertType(expr->getType());
    if (expr->isGLValue())
      ret_ty_idx = Make_Pointer_Type(ret_ty_idx);
    const bool memory_result = !expr->isGLValue() && TY_return_in_mem(ret_ty_idx);
    Result result_object = dest;
    if (memory_result && result_object.isNone())
      result_object = Result::nwSym(ST_st_idx(Create_tmp_sym(ret_ty_idx, ".virtual_result", spos)), ret_ty_idx);
    TY_IDX func_ty_idx = _builder->TB().ConvertType(md->getType().getTypePtr(), FALSE,
                                                       md->getParent()->getTypeForDecl());
    WN *icall_wn = WN_Icall(memory_result ? MTYPE_V : TY_mtype(ret_ty_idx), MTYPE_V,
                              expr->getNumArgs() + 2 + memory_result, func_ty_idx);
    WN_Set_Linenum(icall_wn, spos);
    WN_Set_Call_Default_Flags(icall_wn);
    WN_Set_Call_Is_Virtual(icall_wn);
    if (!_builder->DeclBuilder().Call_nothrow(md))
      Mark_call_region(icall_wn);

    // The implicit object is shared by the this argument and vtable lookup.
    // Save its address so side effects and volatile loads occur only once.
    WN *object_store = WGEN_StidTemp(base_ty_idx, ldid_base_wn, ".virtual_object");
    WN_Set_Linenum(object_store, spos);
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), object_store);
    ldid_base_wn = WN_Ldid(TY_mtype(base_ty_idx), WN_offset(object_store), WN_st(object_store), base_ty_idx);
    WN *parm_first = WGEN_CreateParm(TY_mtype(base_ty_idx), ldid_base_wn, base_ty_idx);
    int parm_idx = 0;
    if (memory_result)
      WN_kid(icall_wn, parm_idx++) = WGEN_CreateParm(Pointer_Mtype,
          result_object.GetLValue(), Make_Pointer_Type(ret_ty_idx));
    WN_kid(icall_wn, parm_idx++) = parm_first;
    SetCallParm(expr, icall_wn, parm_idx);
    WN *ldid_base_wn2 = WN_COPY_Tree(ldid_base_wn);
    ASTContext *ast_c = _builder->Context();
    ItaniumVTableContext *vtable_c = cast<ItaniumVTableContext>(ast_c->getVTableContext());
    TY_IDX vtable_ty = _builder->TB().ConvertVTableType(md->getParent());
    Is_True(TY_kind(vtable_ty) == KIND_ARRAY, ("Invalid ty for VTable"));
    uint64_t offset;
    const clang::CXXDestructorDecl* dtor = dyn_cast<clang::CXXDestructorDecl>(md);
    if (dtor) {
      offset = vtable_c->getMethodVTableIndex(GlobalDecl(dtor, CXXDtorType::Dtor_Complete).getCanonicalDecl());
    }
    else {
      offset = vtable_c->getMethodVTableIndex(GlobalDecl(md).getCanonicalDecl());
    }

    offset *= TY_size(TY_etype(vtable_ty));
    TYPE_ID uintptr_ty = _builder->TB().GetUIntPtrMType();
    WN *ilod_vptr_wn = WN_Iload(uintptr_ty, 0, base_ty_idx, ldid_base_wn2, 0);
    WN *ilod_func_ptr_wn = WN_Iload(uintptr_ty, offset, func_ty_idx, ilod_vptr_wn, 0);
    WN_kid(icall_wn, expr->getNumArgs() + 1 + memory_result) = ilod_func_ptr_wn;
    if (memory_result) {
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), icall_wn);
      return retv ? result_object : Result::nwNone();
    }
    if (retv && !expr->getType()->isVoidType()) {
      TYPE_ID ret_mty = TY_mtype(ret_ty_idx);
      WN *blk = WN_CreateBlock();
      WN_INSERT_BlockLast(blk, icall_wn);
      WN *ret = WN_Ldid(ret_mty, -1, Return_Val_Preg, ret_ty_idx);
      WN *comma = WGEN_CreateComma(WN_rtype(ret), blk, ret);
      Result r = Result::nwNode(comma, ret_ty_idx);
      if (expr->isGLValue())
        r.SetRef();
      else
        r.SetRValue();
      return r;
    }
    return Result::nwNode(icall_wn, 0);
  }
  else {
    return ConvertCallExpr(cast<CallExpr>(expr), retv, dest);
  }
}

Result
WhirlExprBuilder::ConvertEmptyAssignment(const Expr *lhs, const Expr *rhs, BOOL retv) {
  // Empty base subobjects share storage with derived members. Their trivial
  // assignment has no bytes to copy, even though sizeof the complete type is
  // nonzero. Preserve operand side effects and the returned lhs reference.
  TY_IDX pointer = Make_Pointer_Type(_builder->TB().ConvertType(lhs->getType()));
  WN *address = ConvertToNode(lhs);
  address = Handle_expr_for_copy(WhirlBlockUtil::getCurrentBlock(), address,
                                 pointer, GetSrcPos(), ".empty.lhs");
  ConvertToNode(rhs, Result::nwNone(), FALSE);
  return retv ? Result::nwNode(address, pointer)
              : Result::nwNode(WN_CreateEval(address), 0);
}

Result
WhirlExprBuilder::ConvertCXXOperatorCallExpr(const CXXOperatorCallExpr *expr, BOOL retv, Result dest) {
  TRACE_FUNC();
  const CXXMethodDecl *met_decl = dyn_cast_or_null<CXXMethodDecl>(expr->getCalleeDecl());
  // no need to convert for trivial operator call expression
  if (met_decl != NULL && met_decl->isTrivial()) {
    if (met_decl->getParent()->isEmpty() &&
        (met_decl->isCopyAssignmentOperator() || met_decl->isMoveAssignmentOperator()))
      return ConvertEmptyAssignment(expr->getArg(0), expr->getArg(1), retv);
    TY_IDX ty = _builder->TB().ConvertType(expr->getType());
    Result lhs = ConvertExpr(expr->getArg(0));
    Result rhs = ConvertExpr(expr->getArg(1));
    if (!expr->getArg(1)->isRValue())
      rhs = rhs.ConvertToRValue(ty);
    SetSrcPos(getLocation(expr));
    RV rv = GetRV(expr, retv);
    Result asgn = EmitAssignNode(lhs, rhs, ty, rv);
    return asgn;
  }
  return ConvertCallExpr(expr, retv, dest);
}

Result
WhirlExprBuilder::ConvertCXXReinterpretCastExpr(const CXXReinterpretCastExpr *expr) {
  TRACE_FUNC();
  Result r = ConvertCastExpr(cast<CastExpr>(expr));
  return r;
}

Result
WhirlExprBuilder::ConvertCXXStaticCastExpr(const CXXStaticCastExpr *expr) {
  TRACE_FUNC();
  Result r = ConvertCastExpr(cast<CastExpr>(expr));
  return r;
}

Result
WhirlExprBuilder::ConvertCXXStdInitializerListExpr(const CXXStdInitializerListExpr *expr, Result dest) {
  SRCPOS spos = SetSrcPos(getLocation(expr));
  // get initializerlist type and field info
  TY_IDX init_ty = _builder->TB().ConvertType(expr->getType());
  Is_True(TY_kind(init_ty) == KIND_STRUCT, ("not struct kind"));
  FLD_ITER fld_iter = Make_fld_iter(TY_fld(init_ty));
  Is_True(!FLD_last_field(fld_iter), ("last field?"));
  FLD_HANDLE addr_fld(fld_iter);
  Is_True(TY_kind(FLD_type(addr_fld)) == KIND_POINTER, ("not pointer type"));
  fld_iter++;
  Is_True(FLD_last_field(fld_iter), ("not last field"));
  FLD_HANDLE size_fld(fld_iter); 
  Is_True(MTYPE_is_integral(TY_mtype(FLD_type(size_fld))), ("not integer type"));

  ST *tmp_st = NULL;
  WN *tmp_lhs = NULL;
  TY_IDX init_ptr_ty = TY_IDX_ZERO;
  if (!dest.isNone()) {
    if (dest.isSym() && !dest.FieldId() && !dest.IsRef()) {
      Is_True(dest.Ty() == init_ty, ("ty mismatch"));
      tmp_st = ST_ptr(dest.Sym());
    }
    else {
      tmp_lhs = dest.GetLValue();
      init_ptr_ty = Make_Pointer_Type(init_ty);
      tmp_lhs = Handle_expr_for_copy(WhirlBlockUtil::getCurrentBlock(),
                                     tmp_lhs, init_ptr_ty, spos);
    }
  }
  else {
    tmp_st = Create_tmp_sym(init_ty, ".init.list", spos);
  }

  // Materialize the backing array separately from the initializer_list object.
  const Expr *sub_expr = expr->getSubExpr();
  Result sub_r = ConvertExpr(sub_expr);
  WN *sub_wn = sub_r.GetLValue();

  // get initializer size
  const ConstantArrayType *cat =
    _builder->Context()->getAsConstantArrayType(sub_expr->getType());
  Is_True(cat != NULL, ("not constant array type"));
  unsigned num_elem = cat->getSize().getZExtValue();

  // create temporary symbol
  WN *stid;
  TY_IDX addr_ty = FLD_type(addr_fld);
  if (tmp_st) {
    stid = WN_Stid(TY_mtype(addr_ty), FLD_ofst(addr_fld), tmp_st, init_ty,
                   sub_wn, 1);
  }
  else {
    Is_True(tmp_lhs != NULL, ("lhs is NULL"));
    stid = WN_Istore(TY_mtype(addr_ty), FLD_ofst(addr_fld), init_ptr_ty,
                     tmp_lhs, sub_wn, 1);
  }
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
  WN_Set_Linenum(stid, spos);
  TY_IDX size_ty = FLD_type(size_fld);
  if (tmp_st) {
    stid = WN_Stid(TY_mtype(size_ty), FLD_ofst(size_fld), tmp_st, init_ty,
                   WN_Intconst(TY_mtype(size_ty), num_elem), 2);
  }
  else {
    Is_True(tmp_lhs != NULL, ("lhs is NULL"));
    stid = WN_Istore(TY_mtype(size_ty), FLD_ofst(size_fld), init_ptr_ty,
                     WN_COPY_Tree(tmp_lhs), WN_Intconst(TY_mtype(size_ty), num_elem), 2);
  }
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
  WN_Set_Linenum(stid, spos);
  if (tmp_st)
    return Result::nwSym(ST_st_idx(tmp_st), init_ty);
  else
    return dest;
}

Result
WhirlExprBuilder::ConvertCXXTemporaryObjectExpr(const CXXTemporaryObjectExpr *expr, Result dest) {
  TRACE_FUNC();
  return ConvertCXXConstructExpr(expr, dest, CXXCtorType::Ctor_Complete);
}

Result
WhirlExprBuilder::EmitCXXFreeException(WN *wn) {
  static ST *cxa_free_exception =
    Create_function("__cxa_free_exception",
                    MTYPE_To_TY(MTYPE_V),
                    Make_Pointer_Type(MTYPE_To_TY(MTYPE_V)),
                    TY_IDX_ZERO);
  WN *call = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, 1);
  WN_Set_Linenum(call, GetSrcPos());
  WN_st_idx(call) = ST_st_idx(cxa_free_exception);
  WN_Set_Call_Default_Flags(call);
  Mark_call_region(call);

  WN_kid0(call) = WGEN_CreateParm(Pointer_Mtype,
                                  wn, Make_Pointer_Type(MTYPE_To_TY(MTYPE_V)));
  return Result::nwNode(call, 0);
}

Result
WhirlExprBuilder::EmitCXXAllocateException(QualType type, SRCPOS spos) {
  TRACE_FUNC();
  INT64 type_size =
      _builder->Context()->getTypeSizeInChars(type).getQuantity();
  WN *size_wn = WN_Intconst(Pointer_Mtype, type_size);

  static ST *cxa_allocate_exeption =
      Create_function("__cxa_allocate_exception",
                       Make_Pointer_Type(MTYPE_To_TY(MTYPE_V)),
                       MTYPE_To_TY(Pointer_Mtype),
                       TY_IDX_ZERO);
  WN *alloc_excep_call = WN_Create(OPR_CALL, Pointer_Mtype, MTYPE_V, 1);
  WN_st_idx(alloc_excep_call) = ST_st_idx(cxa_allocate_exeption);
  WN_Set_Call_Default_Flags(alloc_excep_call);
  WN_kid0(alloc_excep_call) = WGEN_CreateParm(Pointer_Mtype,
                                              size_wn,
                                              MTYPE_To_TY(Pointer_Mtype));
  WN_Set_Linenum(alloc_excep_call, spos);

  WN *blk = WN_CreateBlock();
  WN_INSERT_BlockLast(blk, alloc_excep_call);
  WN_Set_Linenum(blk, spos);
  TY_IDX void_ptr = Make_Pointer_Type(MTYPE_To_TY(MTYPE_V));
  WN *retv = WN_Ldid(Pointer_Mtype, -1, Return_Val_Preg, void_ptr);
  WN *comma = WGEN_CreateComma(Pointer_Mtype, blk, retv);

  ST *tmp_st = Gen_Temp_Symbol(void_ptr, ".anon");
  WN *st_wn = WN_Stid(Pointer_Mtype, 0, tmp_st, void_ptr, comma);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
  WN_Set_Linenum(st_wn, spos);
  return Result::nwSym(ST_st_idx(tmp_st), void_ptr);
}

WN *
WhirlExprBuilder::EmitCXXConstructCall(const CXXConstructorDecl *decl, Result dest,
                                       CXXCtorType ctor, const WN_VECTOR &args) {
  Is_True(!dest.isNone(), ("dest is none"));
  WN *targ_wn = dest.GetLValue();
  TY_IDX ty_idx = dest.Ty();
  TY_IDX ty_ptr_idx;
  if (TY_kind(ty_idx) == KIND_STRUCT || TY_kind(ty_idx) == KIND_ARRAY) {
    ty_ptr_idx = Make_Pointer_Type(ty_idx);
  }
  else {
    ty_ptr_idx = ty_idx;
    Is_True(ty_ptr_idx != TY_IDX_ZERO &&
            TY_kind(ty_ptr_idx) == KIND_POINTER &&
            (TY_kind(TY_pointed(ty_ptr_idx)) == KIND_STRUCT ||
             TY_kind(TY_pointed(ty_ptr_idx)) == KIND_ARRAY), ("bad dest ty"));
    ty_idx = TY_pointed(ty_ptr_idx);
  }

  // if constructor is trivial, constructor fun will not be called
  if (decl->isTrivial()) {
    // the object is of the constructor's class (dest may be the enclosing
    // object with the field id of a member: targ_wn is the member's address)
    if (dest.FieldId() || TY_kind(ty_idx) != KIND_ARRAY) {
      ty_idx = _builder->TB().ConvertType(
                 _builder->Context()->getRecordType(decl->getParent()));
      ty_ptr_idx = Make_Pointer_Type(ty_idx);
    }
    WN *ret;
    if (decl->getParent()->isEmpty()) {
      // an empty class has no data: nothing is stored (an empty base can
      // share its address with another subobject, which a 1-byte copy or
      // clear would overwrite); only the argument is evaluated
      ret = WN_CreateEval (args.size () == 1 ? args[0].first
                                             : WN_Intconst (MTYPE_I4, 0));
    }
    else if (decl->isDefaultConstructor()) {
      // default constructor
      // clear *this to 0
      Is_True(args.size() == 0, ("default constructor has argument"));
      ret = WN_CreateMstore(0, ty_ptr_idx, WN_Intconst(MTYPE_U4, 0),
                            targ_wn, WN_Intconst(MTYPE_U4, TY_size(ty_idx)));
    }
    else if (decl->isCopyConstructor() ||
             decl->isMoveConstructor()) {
      // copy constructor
      // copy *parm to *this
      Is_True(args.size() == 1, ("copy constructor has one argument"));
      Is_True(TY_kind(args[0].second) == KIND_POINTER &&
              TY_kind(TY_pointed(args[0].second)) == KIND_STRUCT, ("ty idx mismatch"));
      WN *rhs = WN_Iload(TY_mtype(ty_idx), 0, ty_idx, args[0].first);
      ret = WN_Istore(TY_mtype(ty_idx), 0, ty_ptr_idx, targ_wn, rhs);
    }
    else {
      Is_True(false, ("unsupport constructor in ConvertCXXConstructExpr"));
    }
    WN_Set_Linenum(ret, GetSrcPos());
    return ret;
  }

  // defer constructor if not exist
  GlobalDecl gd(decl, ctor);
  ST_IDX st_idx = _builder->Get_func_st(gd);
  Is_True(st_idx, ("bad ctor st"));

  UINT num_args = decl->getNumParams();
  Is_True(args.size() >= num_args, ("args less than params"));
  const bool has_vtt = ctor == CXXCtorType::Ctor_Base && decl->getParent()->getNumVBases();
  const unsigned extra = has_vtt ? 2 : 1;
  WN *call_wn = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, num_args + extra);
  WN_Set_Linenum(call_wn, GetSrcPos());
  WN_st_idx(call_wn) = st_idx;
  if (!_builder->DeclBuilder().Call_nothrow(gd.getDecl()))
    Mark_call_region(call_wn);

  // set `this' param
  WN_kid0(call_wn) = WGEN_CreateParm(Pointer_Mtype, targ_wn, ty_ptr_idx);

  if (has_vtt) {
    UINT32 field = 0;
    UINT64 offset = 0;
    if (dest.FieldId())
      get_fld_and_offset(ty_idx, dest.FieldId(), field, offset);
    WN *vtt = _builder->DeclBuilder().GetVTTArgument(decl->getParent(), offset);
    TY_IDX pointer = Make_Pointer_Type(MTYPE_To_TY(MTYPE_V));
    WN_kid(call_wn, 1) = WGEN_CreateParm(Pointer_Mtype, vtt, Make_Pointer_Type(pointer));
  }

  // set rest params
  for (UINT i = 0; i < num_args; ++i) {
    WN    *arg_wn = args[i].first;
    TY_IDX arg_ty = args[i].second;
    WN_kid(call_wn, i + extra) = WGEN_CreateParm(WN_rtype(arg_wn), arg_wn,
                                             arg_ty);
  }
  WN_set_kid_count(call_wn, num_args + extra);
  WN_Set_Call_Default_Flags(call_wn);

  return call_wn;
}

Result
WhirlExprBuilder::ConvertCXXThrowExpr(const CXXThrowExpr *expr) {
  TRACE_FUNC();
  const Expr *sub_expr = expr->getSubExpr();
  SRCPOS spos = SetSrcPos(getLocation(expr));

  // emit __cxa_rethrow
  if (!sub_expr) {
    ST *cxa_rethrow = Create_function("__cxa_rethrow", MTYPE_To_TY(MTYPE_V),
                                                       TY_IDX_ZERO);
    WN *call = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, 0);
    WN_Set_Linenum(call, spos);
    WN_st_idx(call) = ST_st_idx(cxa_rethrow);
    WN_Set_Call_Default_Flags(call);
    Mark_call_region(call);
    return Result::nwNode(call, 0);
  }

  QualType type = sub_expr->getType();
  TY_IDX ty_idx = _builder->TB().ConvertType(type);

  // allocate the exception object
  Result alloc = EmitCXXAllocateException(type, spos);
  Is_True(alloc.isSym(), ("invaid return type"));
  WN *alloc_wn = alloc.GetRValue();

  // convert sub_expr to WN Node
  WN *sub_wn = ConvertToNode(sub_expr);
  TY_IDX ptr_ty = Make_Pointer_Type(ty_idx);
  WN* store = WN_Istore(TY_mtype(ty_idx), 0, ptr_ty,
                        WN_COPY_Tree(alloc_wn), sub_wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), store);
  WN_Set_Linenum(store, spos);

  // get addr of RTTI descriptor
  ST_IDX rtti_st = _builder->TB().ConvertRTTIForType(type);
  Is_True(rtti_st != ST_IDX_ZERO, ("rtti st is zero"));
  WN *lda_wn = WN_Lda(Pointer_Mtype, 0, ST_ptr(rtti_st));
  Set_ST_addr_saved(ST_ptr(rtti_st));

  // pass the address of the destructor if the exception type
  // has non-trivial destructors, otherwise, pass a null value
  WN *addr_wn = NULL;
  TY_IDX addr_ty = TY_IDX_ZERO;
  const CXXRecordDecl *record_decl = type->getAsCXXRecordDecl();
  if (record_decl && !record_decl->hasTrivialDestructor()) {
    const CXXDestructorDecl *dtor_decl = record_decl->getDestructor();
    GlobalDecl gd(dtor_decl, CXXDtorType::Dtor_Complete);
    // defer destructor if not exist
    ST_IDX st_idx = _builder->Get_func_st(gd);
    Is_True(st_idx, ("bad dtor st"));

    addr_wn = WN_Lda(Pointer_Mtype, 0, ST_ptr(st_idx));
    Set_ST_addr_saved(ST_ptr(st_idx));
    addr_ty = WN_ty(addr_wn);
  } else {
    addr_wn = WN_Intconst(Pointer_Mtype, 0);
    addr_ty = MTYPE_To_TY(Pointer_Mtype);
  }

  static ST* cxa_throw;
  if (cxa_throw == NULL)
    cxa_throw = Create_function("__cxa_throw", MTYPE_To_TY(MTYPE_V),
                                               MTYPE_To_TY(Pointer_Mtype),
                                               MTYPE_To_TY(Pointer_Mtype),
                                               MTYPE_To_TY(Pointer_Mtype),
                                               TY_IDX_ZERO);
  WN *call = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, 3);
  WN_Set_Linenum(call, spos);
  WN_st_idx(call) = ST_st_idx(cxa_throw);
  WN_Set_Call_Default_Flags(call);
  Mark_call_region(call);

  WN_kid0(call) = WGEN_CreateParm(Pointer_Mtype,
                                  alloc_wn,
                                  WN_ty(alloc_wn));
  WN_kid1(call) = WGEN_CreateParm(Pointer_Mtype,
                                  lda_wn,
                                  WN_ty(lda_wn));
  WN_kid2(call) = WGEN_CreateParm(Pointer_Mtype,
                                  addr_wn,
                                  addr_ty);

  // TODO: call "__cxa_free_exception" if necessary
#if 0
  Result free = EmitCXXFreeException(WN_COPY_Tree(alloc_wn));
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), free.Node());
#endif

  return Result::nwNode(call, 0);
}

Result
WhirlExprBuilder::EmitLoadRTTIFromVTable(const Expr *expr, TY_IDX ptr_ty) {
  Result object = ConvertExpr(expr);
  const auto *unary = dyn_cast<UnaryOperator>(expr->IgnoreParens());
  const bool check_null = object.IsDeref() ||
                          (unary && unary->getOpcode() == UO_Deref);
  TY_IDX obj_ty = _builder->TB().ConvertType(expr->getType());
  Is_True(TY_kind(obj_ty) == KIND_STRUCT, ("not struct type"));
  WN *base_ptr = object.GetLValue();
  SRCPOS spos = SetSrcPos(getLocation(expr));
  if (check_null)
    base_ptr = Handle_expr_for_copy(WhirlBlockUtil::getCurrentBlock(), base_ptr,
                                    Make_Pointer_Type(obj_ty), spos, ".typeid");

  WN *vptr = WN_Iload(Pointer_Mtype, 0, obj_ty, base_ptr, 1);
  // The RTTI pointer precedes the vtable address point.
  const INT rtti_offset = -static_cast<INT>(MTYPE_byte_size(Pointer_Mtype));
  WN *rtti = WN_Iload(Pointer_Mtype, rtti_offset, ptr_ty, vptr, 0);
  if (check_null) {
    WN *nonnull = WN_NE(Pointer_Mtype, WN_COPY_Tree(base_ptr),
                        WN_Intconst(Pointer_Mtype, 0));
    static ST_IDX cxa_bad_typeid_st;  // TODO: improve later
    if (!cxa_bad_typeid_st)
      cxa_bad_typeid_st = ST_st_idx(Create_function("__cxa_bad_typeid",
                                                    MTYPE_To_TY(Pointer_Mtype),
                                                    TY_IDX_ZERO));
    WN *call = WN_Create(OPR_CALL, Pointer_Mtype, MTYPE_V, 0);
    WN_Set_Linenum(call, spos);
    WN_st_idx(call) = cxa_bad_typeid_st;
    WN_Set_Call_Default_Flags(call);
    Mark_call_region(call);

    WN *blk = WN_CreateBlock();
    WN_INSERT_BlockLast(blk, call);
    WN *retv = WN_Ldid(Pointer_Mtype, -1, Return_Val_Preg, ptr_ty);
    WN *comma = WGEN_CreateComma(Pointer_Mtype, blk, retv);
    rtti = WGEN_CreateCselect(Pointer_Mtype, nonnull, rtti, comma);
  }
  Result ret = Result::nwNode(rtti, ptr_ty);
  ret.SetRValue();
  return ret;
}

Result
WhirlExprBuilder::ConvertCXXTypeidExpr(const CXXTypeidExpr *expr) {
  TRACE_FUNC();
  TY_IDX ptr_ty =
    Make_Pointer_Type(_builder->TB().ConvertType(expr->getType()));

  if (expr->isTypeOperand()) {
    QualType type = expr->getTypeOperand(*(_builder->Context()));
    ST_IDX st = _builder->TB().ConvertRTTIForType(type);
    Is_True(st != ST_IDX_ZERO, ("rtti st is zero"));
    Result rtti = Result::nwSym(st, TY_IDX_ZERO);
    rtti.SetAddrOf();
    return Result::nwNode(rtti.GetRValue(), ptr_ty);
  }

  if (expr->isPotentiallyEvaluated())
    return EmitLoadRTTIFromVTable(expr->getExprOperand(), ptr_ty);

  QualType OperandTy = expr->getExprOperand()->getType().getUnqualifiedType();
  ST_IDX st = _builder->TB().ConvertRTTIForType(OperandTy);
  Result rtti = Result::nwSym(st, TY_IDX_ZERO);
  rtti.SetAddrOf();
  return Result::nwNode(rtti.GetRValue(), ptr_ty);
}

Result
WhirlExprBuilder::ConvertCXXUuidofExpr(const CXXUuidofExpr *expr) {
  TRACE_FUNC();
  Is_True(false, ("TODO: unsupported ConvertCXXUuidofExpr"));
  return Result::nwNone();
}

Result
WhirlExprBuilder::ConvertLambdaFieldRefExpr(const DeclRefExpr *expr) {
  TRACE_FUNC();

  const ValueDecl *value = expr->getDecl();
  const auto *var_decl = dyn_cast<VarDecl>(value->getCanonicalDecl());
  const FieldDecl *fld = var_decl ? _builder->LambdaHelper().GetCapFld(var_decl) : NULL;
  if(fld) {
    const CXXMethodDecl *decl = dyn_cast<CXXMethodDecl>(_builder->Scope().CurrentDecl());
    Is_True(decl != NULL, ("current scope should be lambda operator() fun"));
    ST_IDX this_st = _builder->Scope().Get_this();
    Is_True(this_st, ("unable to find lambda function this"));
    TY_IDX this_ty = ST_type(this_st);
    UINT32 fld_id = fld->getFieldIndex() + 1;
    WN *load_addr = WN_Ldid(Pointer_Mtype, 0, this_st, ST_type(this_st));
    if (isa<ReferenceType>(fld->getType())) {
      TY_IDX ty_idx = _builder->TB().ConvertType(value->getType());
      UINT32 cur_field_id = 0;
      UINT64 off = 0;
      FLD_HANDLE fh = get_fld_and_offset(this_ty, fld_id, cur_field_id, off);
      Is_True(!fh.Is_Null(), ("not find the field"));
      TY_IDX obj_ty = FLD_type(fh);
      WN *ilod = WN_Iload(TY_mtype(obj_ty), off, TY_pointed(this_ty), load_addr, fld_id);
      Result ret = Result::nwNode(ilod, obj_ty);
      ret.SetRef();
      return ret;
    }
    else {
      TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
      Result ret = Result::nwNode(load_addr, this_ty);
      ret.AddFieldId(fld_id);
      ret.SetRef();
      return ret;
    }
  }
  return Result::nwNone();
}

Result
WhirlExprBuilder::ConvertDeclRefExpr(const DeclRefExpr *expr) {
  TRACE_FUNC();

  // convert declref in lambda
  if(_builder->LambdaHelper().IsInLambda()) {
    Result lambda_node = ConvertLambdaFieldRefExpr(expr);
    if(!lambda_node.isNone()) {
      return lambda_node;
    }
  }

  const ValueDecl *value = expr->getDecl();
  // get the canonical decl
  value = cast<ValueDecl>(value->getCanonicalDecl());

  // get field offset for FieldDecl
  if (isa<FieldDecl>(value)) {
    const FieldDecl *fld = cast<FieldDecl>(value);
    ASTContext *ast_c = _builder->Context();
    const ASTRecordLayout &layout = ast_c->getASTRecordLayout(fld->getParent());
    UINT64 ofst = layout.getFieldOffset(fld->getFieldIndex());
    ofst = ofst ? ofst / MTYPE_byte_size(Pointer_Mtype) : 0;
    return Result::nwNode(WN_Intconst(MTYPE_I4, ofst),
                          MTYPE_To_TY(MTYPE_I4));
  }

  // convert init expr for an enum constant
  if (isa<EnumConstantDecl>(value)) {
    const EnumConstantDecl *decl = dyn_cast<EnumConstantDecl>(value);
    llvm::APSInt val = decl->getInitVal();
    TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
    if (Is_wide_integer(expr->getType()))
      return Result::nwNode(Gen_wide_constant(ty_idx, val), ty_idx);
    WN *ret = WN_Intconst(Mtype_comparison(TY_mtype(ty_idx)),
                          val.isSigned()? val.getSExtValue() : val.getZExtValue());
    return Result::nwNode(ret, ty_idx);
  }

  // handle IndirectFieldDecl
  if (isa<IndirectFieldDecl>(value)) {
    const IndirectFieldDecl *IFD = cast<IndirectFieldDecl>(value);
    UINT64 OffsetInBits = 0;
    ASTContext *ast_c = _builder->Context();
    for (const NamedDecl *ND : IFD->chain())
      OffsetInBits += ast_c->getFieldOffset(cast<FieldDecl>(ND));
    WN *ret = WN_Intconst(MTYPE_I8, OffsetInBits >> 3);
    return Result::nwNode(ret, MTYPE_To_TY(MTYPE_I8));
  }

  ST_IDX st_idx = _builder->Get_decl_st(value);
  Is_True(st_idx != ST_IDX_ZERO, ("bad st"));

  // Path64: a local variable-length array lives in alloca'd storage; its
  // symbol is based on the pointer to it (WhirlBuilder::Emit_vla_alloca),
  // and, as in wgen, a reference to it is that pointer's value.
  if (value->getType()->isVariableArrayType() &&
      ST_base_idx(ST_ptr(st_idx)) != st_idx) {
    ST *base = ST_base(ST_ptr(st_idx));
    Result r = Result::nwNode(WN_Ldid(Pointer_Mtype, 0, base, ST_type(base)),
                              ST_type(base));
    r.SetArray();
    return r;
  }

  TY_IDX ty_idx = _builder->TB().ConvertType(value->getType());
  if (isa<ParmVarDecl>(value) && WhirlTypeBuilder::IsIndirectArgument(value->getType())) {
    Result r = Result::nwSym(st_idx, ST_type(st_idx));
    r.SetRef();
    return r;
  }
  Result r = Result::nwSym(st_idx, ty_idx);
  if (value->getType()->isReferenceType())
    r.SetRef();
  return r;
#if 0
  if(_builder->LambdaHelper().IsInLambda()) {
    Result lambda_node = ConvertLambdaFieldRefExpr(expr);
    if(lambda_node.isNode()) {
      return lambda_node;
    }
  }
  WN *ret = NULL;
  TY_IDX field_ty_idx;
  bool is_struct_ptr = false;
  const ValueDecl *value = expr->getDecl();
  // get the canonical decl
  value = cast<ValueDecl>(value->getCanonicalDecl());

  // gen null const for FieldDecl
  if (isa<FieldDecl>(value)) {
    TY_IDX ty_idx = _builder->TB().ConvertType(value->getType());
    if (TY_kind(ty_idx) == KIND_STRUCT)
      return Result::nwNode(WN_Intconst(MTYPE_I8, 0), 0);

    WN *ret = Gen_null_const(ty_idx);
    return Result::nwNode(ret, ty_idx);
  }

  // convert init expr for an enum constant
  if (isa<EnumConstantDecl>(value)) {
    const EnumConstantDecl *decl = dyn_cast<EnumConstantDecl>(value);
    llvm::APSInt val = decl->getInitVal();
    TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
    return Result::nwNode(WN_Intconst(Mtype_comparison(TY_mtype(ty_idx)),
                                 val.isSigned()? val.getSExtValue() : val.getZExtValue()));
  }

  TY_IDX ty_idx = _builder->TB().ConvertType(value->getType());
  ST_IDX st_idx = _builder->SB().ConvertSymbol(value);

  UINT32 cur_field_id = 0;
  UINT64 offset = 0;
  if (field_id) {
    if (TY_kind(ty_idx) == KIND_POINTER &&
        TY_kind(TY_pointed(ty_idx)) == KIND_STRUCT) {
      is_struct_ptr = true;
      ty_idx = TY_pointed(ty_idx);
    }
    Is_True(TY_kind(ty_idx) == KIND_STRUCT, ("invalid ty, should be KIND_STRUCT"));
    FLD_HANDLE fld = get_fld_and_offset(ty_idx, field_id, cur_field_id, offset);
    Is_True (!fld.Is_Null(), ("Invalid field id %d for type 0x%x",
                              field_id, ty_idx));
    field_ty_idx = FLD_type(fld);
  }

  TY_IDX load_ty = field_id != 0 ? field_ty_idx : ty_idx;
  if (ST_base(ST_ptr(st_idx)) != ST_ptr(st_idx) || is_struct_ptr) {
    ST *base_st = ST_base(ST_ptr(st_idx));
    WN *load_addr = WN_Ldid(Pointer_Mtype, 0, base_st, ST_type(base_st));
    if (is_struct_ptr)
      ret = WN_Iload(TY_mtype(load_ty), offset, ty_idx, load_addr, field_id);
    else
      ret = WN_Iload(TY_mtype(load_ty), offset, load_ty, load_addr, field_id);
  } else {
    bool gen_lda = false;
    bool gen_iload = false;
    const Type *valueType = NULL;
    const Type *type = _builder->Context()->getCanonicalType(value->getType()).getTypePtr();
    const RecordType *recd_ty = dyn_cast_or_null<RecordType>(type);
    // generate lda for: lambda class var, array var, function
    if(recd_ty && recd_ty->getDecl()->isLambda() ||
       type->isArrayType() || TY_kind(load_ty) == KIND_ARRAY ||
       type->isFunctionType()) {
      gen_lda = true;
    } else if(isa<ReferenceType>(value->getType())) {
      gen_iload = true;
    }
    
    if (gen_iload) {
      // generate ILOAD if declaration is a ref type
      TY_IDX pointed_type = _builder->TB().ConvertType(expr->getType());
      WN *ld_value = WN_Ldid(TY_mtype(load_ty), offset, ST_ptr(st_idx), ty_idx, 0);
      ret = WN_Iload(TY_mtype(pointed_type), 0, pointed_type, ld_value, field_id);
    } else if (gen_lda){
      // generate lda for lambda class var, lambda field reference, and array var
      ret = WN_Lda(Pointer_Mtype, offset, ST_ptr(st_idx), field_id);
    } else {
      ret = WN_Ldid(TY_mtype(load_ty), offset, ST_ptr(st_idx), ty_idx, field_id);
    }
  }
  return Result::nwNode(ret);
#endif
}

Result
WhirlExprBuilder::ConvertExprWithCleanups(const ExprWithCleanups *expr, Result dest) {
  TRACE_FUNC();
  return ConvertExpr(expr->getSubExpr(), dest);
}

Result
WhirlExprBuilder::ConvertExtVectorElementExpr(const ExtVectorElementExpr *expr) {
  TRACE_FUNC();
  Is_True(false, ("TODO: unsupported ConvertExtVectorElementExpr"));
  return Result::nwNone();
}

Result
WhirlExprBuilder::ConvertGenericSelectionExpr(const GenericSelectionExpr *expr) {
  TRACE_FUNC();
  return ConvertExpr(expr->getResultExpr());
}

Result
WhirlExprBuilder::ConvertGNUNullExpr(const clang::GNUNullExpr *expr) {
  WN* zero = WN_Intconst(Pointer_Mtype, 0);
  return Result::nwNode(zero, MTYPE_To_TY(Pointer_Mtype));
}

static inline bool isTypeConvert(const ImplicitCastExpr *expr) {
  CastKind k = expr->getCastKind();
  bool c = false;
  switch (k) {
    case CK_IntegralToPointer:
    case CK_PointerToIntegral:
    case CK_IntegralCast:
    case CK_IntegralToFloating:
    case CK_FloatingToIntegral:
    case CK_FloatingCast:
      c = true;
      break;
    default:
      break;
  }
  return c;
}

static const Expr*
Find_non_derived_to_base(const CastExpr* expr) {
  Is_True(expr->getCastKind() == CK_UncheckedDerivedToBase ||
          expr->getCastKind() == CK_DerivedToBase, ("invalid expr"));
  const Expr *sub = expr->getSubExpr();
  while (sub->getStmtClass() == Expr::ImplicitCastExprClass &&
         (cast<CastExpr>(sub)->getCastKind() == CK_UncheckedDerivedToBase ||
          cast<CastExpr>(sub)->getCastKind() == CK_DerivedToBase)) {
    sub = cast<CastExpr>(sub)->getSubExpr();
  }
  return sub;
}

Result
WhirlExprBuilder::ConvertCastExpr(const CastExpr *expr, Result dest) {
  TRACE_FUNC();
  const Expr *sub = expr->getSubExpr();
  TY_IDX from_ty = _builder->TB().ConvertType(sub->getType());
  TY_IDX to_ty = _builder->TB().ConvertType(expr->getType());
  SRCPOS spos = SetSrcPos(getLocation(expr));
  WN *from_wn = NULL, *to_wn = NULL;

  CastKind kind = expr->getCastKind();
  switch (kind) {
  case CK_ToVoid: {
    Result sub_expr = ConvertExpr(sub);
    // A class returned in memory: the call is already in the block.
    if (isa<CallExpr>(sub) && !sub_expr.isNode())
      return Result::nwNone();
    if (!isa<CallExpr>(sub))
      return sub_expr;

#if 0
    WN *ret_wn;
    if (sub_expr.isSym()) {
      // for non-void return type
      WN *cur_blk = WhirlBlockUtil::getCurrentBlock();
      WN *wn = WN_last(cur_blk);
      WN *call_blk = WN_kid0(WN_kid0(wn));
      Is_True(WN_operator(call_blk) == OPR_BLOCK, ("unexpected whirl node"));
      ret_wn = WN_COPY_Tree(WN_last(call_blk));
      WN_DELETE_FromBlock(cur_blk, wn);
    } else if (sub_expr.isNode()) {
      ret_wn = sub_expr.Node();
    } else {
      Is_True(false, ("can't got to here"));
    }
#endif
    Is_True(sub_expr.isNode(), ("sub expr is not whirl node"));
    WN* ret_wn = sub_expr.Node();
    WN* call_wn = ret_wn;
    if (WN_operator(ret_wn) == OPR_COMMA) {
      ret_wn = WN_kid0(ret_wn);
      Is_True(WN_operator(ret_wn) == OPR_BLOCK, ("not block"));
      call_wn = WN_last(ret_wn);
    }
    // only set void rtype for call
    if (WN_operator(call_wn) == OPR_ICALL ||
        WN_operator(call_wn) == OPR_INTRINSIC_CALL ||
        WN_operator(call_wn) == OPR_CALL) {
      // set return type to void
      WN_set_rtype(call_wn, MTYPE_V);
    }
#if 0
    WN *ret_blk = WN_CreateBlock();
    WN_INSERT_BlockLast(ret_blk, ret_wn);
    return Result::nwNode(ret_blk);
#else
    return Result::nwNode(ret_wn, 0);
#endif
  }
  case CK_BitCast:
    from_wn = ConvertToNode(sub);
    Is_True(from_wn && OPERATOR_is_expression(WN_operator(from_wn)),
            ("invalid wn"));
    if (WN_operator(from_wn) == OPR_COMMA) {
      // apply TAS on comma kid1
      if (WN_operator(WN_kid1(from_wn)) == OPR_LDID)
        WN_set_ty(WN_kid1(from_wn), to_ty);
      else
        WN_kid1(from_wn) = WN_Tas(TY_mtype(to_ty), to_ty, WN_kid1(from_wn));
      to_wn = from_wn;
    }
    else {
      to_wn = WN_Tas(TY_mtype(to_ty), to_ty, from_wn);
    }

#if 0
    //This code is not right, should be improved later
    // need to reset some pointer type
    if (WN_operator(to_wn) != OPR_TAS &&
        WN_ty(to_wn) != to_ty &&
        (TY_kind(from_ty) == KIND_POINTER &&
         TY_kind(to_ty) == KIND_POINTER &&
         TY_pointed(from_ty) != TY_pointed(to_ty)))
      WN_set_ty(to_wn, to_ty);
#endif

    return Result::nwNode(to_wn, to_ty);

  case CK_ArrayToPointerDecay:
  case CK_FunctionToPointerDecay:
#if 0
    if (sub->getStmtClass() == Expr::DeclRefExprClass) {
      const DeclRefExpr *decl = cast<DeclRefExpr>(sub);
      const ValueDecl *value = decl->getDecl();
      TY_IDX ty_idx = _builder->TB().ConvertType(value->getType());
      ST_IDX st_idx = _builder->SB().ConvertSymbol(value);
      UINT64 offset = 0;
      if (field_id) {
        UINT32 cur_field_id = 0;
        FLD_HANDLE fh = get_fld_and_offset(ty_idx, field_id, cur_field_id, offset);
        Is_True(!fh.Is_Null(), ("not find the field"));
      }
      to_wn = WN_Lda(Pointer_Mtype, offset, ST_ptr(st_idx), field_id);
      return Result::nwNode(to_wn);
    } else
    if (sub->getStmtClass() == Expr::StringLiteralClass ||
               sub->getStmtClass() == Expr::CompoundLiteralExprClass) {
      return _builder->ConstBuilder().ConvertConst(expr);
    }
    else if (sub->getStmtClass() == Expr::MemberExprClass) {
       WN *sub_wn = ConvertToNode(sub, dest);
       if (WN_operator(sub_wn) == OPR_ILOAD) {
         to_wn = WN_Ilda(Pointer_Mtype, WN_offset(sub_wn), WN_kid0(sub_wn), WN_field_id(sub_wn));
       } else
         to_wn = sub_wn;
       return Result::nwNode(to_wn);
    }
#endif
  {
    Result ret = ConvertExpr(sub, dest);
    if (sub->getStmtClass() == Expr::ArraySubscriptExprClass ||
        TY_kind(ret.Ty()) == KIND_ARRAY)
      return ret;
    if (kind == CK_ArrayToPointerDecay) {
      Is_True(TY_kind(from_ty) == KIND_ARRAY, ("invalid sub ty"));
      if (sub->getStmtClass() == Expr::MemberExprClass &&
          ret.Ty() != from_ty)
      return Result::nwNode(ret.GetLValue(), from_ty);
    }
    return Result::nwNode(ret.GetLValue(), to_ty);
  }

  case CK_NullToPointer:
  {
    Result ret = Result::nwNode(WN_Intconst(TY_mtype(to_ty), 0), to_ty);
    return ret;
  }

  case CK_NullToMemberPointer:
  {
    const MemberPointerType *mpt =
      expr->getType()->getAs<MemberPointerType>();

    // a NULL pointer is represented as -1
    if (mpt->isMemberDataPointer())
      return Result::nwNode(WN_Intconst(MTYPE_I8, -1),
                       MTYPE_To_TY(MTYPE_I8));
    else if (mpt->isMemberFunctionPointer()) {
      // gen INITO for MemberFunPointer
      ST_IDX tmp_st = GenINITOForCXXMFP(to_ty, 0);
      Result sym = Result::nwSym(tmp_st, to_ty);
      return Result::nwNode(sym.GetRValue(), to_ty);
    } else
     Is_True(FALSE,
             ("unsupported for CK_NullToMemberPointer"));
  }

  case CK_PointerToBoolean:
  case CK_IntegralToBoolean:
  case CK_FloatingToBoolean:
    from_wn = ConvertToNode(sub);
    if (Is_wide_integer(sub->getType()))
      return Result::nwNode(Gen_wide_conversion(kind, sub->getType(), expr->getType(),
                                                from_wn), to_ty);
    to_wn = WN_NE(WN_rtype(from_wn), from_wn, Gen_null_const(from_ty));
    return Result::nwNode(to_wn, to_ty);

  case CK_VectorSplat:
  {
    // TODO: fix me
    const Expr *args[1] = { sub };
    return GenerateCall("__vector_splat", to_ty, 1, args, TRUE);
  }

  case CK_IntegralToPointer:
  case CK_PointerToIntegral:
  case CK_IntegralCast:
  case CK_BooleanToSignedIntegral:
  case CK_IntegralToFloating:
  case CK_FloatingToIntegral:
  case CK_FloatingCast:
    from_wn = ConvertToNode(sub);
    if (Is_wide_integer(sub->getType()) || Is_wide_integer(expr->getType()))
      return Result::nwNode(Gen_wide_conversion(kind, sub->getType(), expr->getType(),
                                                from_wn), to_ty);
    {
      // A cast between int and unsigned generates no code, so the node can
      // still have the other signedness: (long)(int)(u + 1) is a sign
      // extension of a U4ADD. Convert from the type that the source has.
      TYPE_ID from_mtyp = TY_mtype(from_ty);
      TYPE_ID node_mtyp = WN_rtype(from_wn);
      TYPE_ID to_mtyp = TY_mtype(to_ty);
      if ((from_mtyp == MTYPE_I4 && node_mtyp == MTYPE_U4 ||
           from_mtyp == MTYPE_U4 && node_mtyp == MTYPE_I4) &&
          (MTYPE_is_float(to_mtyp) || MTYPE_byte_size(to_mtyp) == 8))
        to_wn = WN_Cvt(from_mtyp, to_mtyp, from_wn);
      else
        to_wn = WN_Type_Conversion(from_wn, to_mtyp);
    }
    // Signed to wider unsigned (int -> unsigned long): sign-extend to the
    // signed type (I8I4CVT), which is what wgen gives the back end; WOPT
    // turns a U8I4CVT of an expression into a zero extension.
    if (WN_operator(to_wn) == OPR_CVT &&
        MTYPE_is_integral(WN_desc(to_wn)) && MTYPE_signed(WN_desc(to_wn)) &&
        MTYPE_is_integral(WN_rtype(to_wn)) && !MTYPE_signed(WN_rtype(to_wn)) &&
        MTYPE_bit_size(WN_rtype(to_wn)) > MTYPE_bit_size(WN_desc(to_wn)))
      WN_set_rtype(to_wn, Mtype_TransferSign(WN_desc(to_wn), WN_rtype(to_wn)));
    if (WN_operator(to_wn) == OPR_INTCONST) {
      WN_set_rtype(to_wn, Mtype_comparison(TY_mtype(to_ty)));
    } else if (OPCODE_is_load(WN_opcode(to_wn)) &&
      WN_rtype(to_wn) != Mtype_comparison(TY_mtype(to_ty))) {
      to_wn = WN_Cvt(WN_rtype(to_wn), Mtype_comparison(TY_mtype(to_ty)), to_wn);
    }
    return Result::nwNode(to_wn, to_ty);

  case CK_FloatingComplexToReal:
  case CK_IntegralComplexToReal:
  {
    from_wn = ConvertToNode(sub);
    // convert complex to real part
    TYPE_ID from_mtyp = Mtype_complex_to_real(TY_mtype(from_ty));
    to_wn = WN_Unary(OPR_FIRSTPART, from_mtyp, WN_COPY_Tree(from_wn));
    return Result::nwNode(to_wn, to_ty);
  }

  case CK_FloatingComplexToBoolean:
  case CK_IntegralComplexToBoolean:
  case CK_IntegralRealToComplex:
  case CK_FloatingRealToComplex:
  case CK_FloatingComplexCast:
  case CK_FloatingComplexToIntegralComplex:
  case CK_IntegralComplexCast:
  case CK_IntegralComplexToFloatingComplex:
  {
    from_wn = ConvertToNode(sub);
    if (WN_operator(from_wn) != OPR_CONST &&
        !OPCODE_is_load(WN_opcode(from_wn))) {
      ST *tmp_st = Gen_Temp_Symbol(from_ty, "__save_expr");
      WN *st_wn = WN_Stid(TY_mtype(from_ty), 0,
                          tmp_st, from_ty, from_wn);
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
      WN_Set_Linenum(st_wn, spos);

      from_wn = WN_Ldid(TY_mtype(from_ty), 0, tmp_st, from_ty);
    }

    WN *real, *imag;
    // handle CK_IntegralRealToComplex & CK_FloatingRealToComplex
    if (!MTYPE_is_complex(TY_mtype(from_ty))) {
      to_wn = WN_Binary(OPR_PAIR, TY_mtype(to_ty), from_wn,
                        Gen_null_const(from_ty));
    } else {
      TYPE_ID from_mtyp = Mtype_complex_to_real(TY_mtype(from_ty));
      real = WN_Unary(OPR_FIRSTPART, from_mtyp, WN_COPY_Tree(from_wn));
      imag = WN_Unary(OPR_SECONDPART, from_mtyp, WN_COPY_Tree(from_wn));

      if (!MTYPE_is_complex(TY_mtype(to_ty))) {
        // handle CK_FloatingComplexToBoolean & CK_IntegralComplexToBoolean
        to_wn = WN_CIOR(Handle_cond_wn(real), Handle_cond_wn(imag));
      } else {
        TYPE_ID to_mtyp = Mtype_complex_to_real(TY_mtype(to_ty));
        to_wn = WN_Binary(OPR_PAIR, TY_mtype(to_ty),
                          WN_Type_Conversion(real, to_mtyp),
                          WN_Type_Conversion(imag, to_mtyp));
      }
    }
    return Result::nwNode(to_wn, to_ty);
  }

  case CK_ReinterpretMemberPointer:
  case CK_DerivedToBaseMemberPointer:
  case CK_AnyPointerToBlockPointerCast:
  case CK_ARCProduceObject:
  case CK_ARCConsumeObject:
  case CK_ARCReclaimReturnedObject:
  case CK_ARCExtendBlockObject:
  case CK_CopyAndAutoreleaseBlockObject:
  case CK_AddressSpaceConversion:
  case CK_IntToOCLSampler:
    // TODO
    return ConvertExpr(sub);

  case CK_BaseToDerivedMemberPointer:
    return ConvertBaseToDerivedMemberPointer(expr);

  case CK_MemberPointerToBoolean:
  {
    const MemberPointerType *mpt =
      sub->getType()->getAs<MemberPointerType>();

    if (mpt->isMemberDataPointer()) {
      // for member data pointers, emit a check against -1
      Result mem_ptr = ConvertExpr(sub);
      Is_True(mem_ptr.isNode(), ("invalid return type"));
      WN *wn = mem_ptr.Node();
      return Result::nwNode(WN_NE(WN_rtype(wn), wn,
                       WN_Intconst(WN_rtype(wn), -1)), to_ty);
    } else if (mpt->isMemberFunctionPointer()) {
      // just check __pfn for Member function pointers
      TY_IDX sub_ty = _builder->TB().ConvertType(sub->getType());
      Is_True(TY_kind(sub_ty) == KIND_STRUCT, ("invalid ty"));
      TY_IDX pfn_ty = FLD_type(TY_fld(sub_ty));
      WN *node = ConvertToNode(sub);

      if (WN_operator(node) == OPR_COMMA) {
        WN *blk = WN_kid0(node);
        WN *ldid = WN_kid1(node);
        Is_True(WN_operator(ldid) == OPR_LDID, ("not ldid"));

        ST *temp = Gen_Temp_Symbol(sub_ty, ".temp_save");
        WN *stid = WN_Stid(TY_mtype(sub_ty), 0, temp, sub_ty, ldid);
        WN_INSERT_BlockLast(blk, stid);
        WN_Set_Linenum(stid, spos);

        ldid = WN_Ldid(TY_mtype(pfn_ty), 0, temp,
                       sub_ty, WN_field_id(node) + 1);
        WN_kid1(node) = ldid;
        WN_set_rtype(node, Pointer_Mtype);
      } else if (WN_operator(node) == OPR_LDID ||
                 WN_operator(node) == OPR_ILOAD) {
        WN_set_rtype(node, Pointer_Mtype);
        WN_set_desc(node, Pointer_Mtype);
        WN_set_field_id(node, WN_field_id(node) + 1);
      } else
        Is_True(false, ("invalid return type"));

      return Result::nwNode(WN_NE(WN_rtype(node), node,
                                  WN_Intconst(TY_mtype(pfn_ty), 0)),
                            to_ty);
    } else
     Is_True(FALSE,
             ("unsupported for CK_MemberPointerToBoolean"));
  }

  case CK_Dependent:
  case CK_BuiltinFnToFnPtr:
    // TODO
    Is_True(FALSE, ("unsupported CK_Dependent or CK_BuiltinFnToFnPtr"));

  case CK_NonAtomicToAtomic:
  case CK_AtomicToNonAtomic:
    // The lvalue conversion performs the atomic access. These casts only
    // change the type of the resulting value.
    from_wn = ConvertToNode(sub);
#ifdef TARG_X8664
    if (kind == CK_NonAtomicToAtomic && TY_size(to_ty) > TY_size(from_ty)) {
      WN *block = WN_CreateBlock();
      ST *source = Gen_Temp_Symbol(from_ty, ".atomic.initializer");
      ST *storage = Gen_Temp_Symbol(to_ty, ".atomic.storage");
      Append_atomic_stmt(block, WN_Stid(TY_mtype(from_ty), 0, source, from_ty, from_wn),
                         GetSrcPos());
      WN_INSERT_BlockLast(block, Gen_atomic_runtime_call(expr->getType(), PSCRT_ATOMIC_INIT,
                           Atomic_temp_address(storage), Atomic_temp_address(source), NULL, NULL));
      WN *value = WN_Ldid(TY_mtype(to_ty), 0, storage, to_ty);
      return Result::nwNode(WGEN_CreateComma(WN_rtype(value), block, value), to_ty);
    }
#endif
    to_wn = TY_mtype(to_ty) == MTYPE_M ? from_wn :
            WN_Type_Conversion(from_wn, TY_mtype(to_ty));
    return Result::nwNode(to_wn, to_ty);

  case CK_Dynamic:
    // TODO
    Is_True(FALSE, ("unsupported CK_Dynamic"));

  case CK_ConstructorConversion:
  case CK_UserDefinedConversion:
  case CK_CPointerToObjCPointerCast:
  case CK_BlockPointerToObjCPointerCast:
  case CK_LValueBitCast:
  case CK_NoOp:
    return ConvertExpr(sub, dest);

  case CK_LValueToRValue: {
    const Expr *operand = sub->IgnoreParens();
    const MemberExpr *member = dyn_cast<MemberExpr>(operand);
    const ValueDecl *decl = member ? member->getMemberDecl() : nullptr;
    if (const DeclRefExpr *ref = dyn_cast<DeclRefExpr>(operand))
      decl = ref->getDecl();
    if (const VarDecl *var = dyn_cast_or_null<VarDecl>(decl)) {
      const QualType value_type = expr->getType();
      const bool static_value = var->isStaticDataMember() &&
          var->isUsableInConstantExpressions(*_builder->Context()) &&
          (value_type->isIntegralOrEnumerationType() ||
           value_type->isRealFloatingType() || value_type->isPointerType());
      // C++14 can omit a read of an enclosing integral constant from the
      // capture list. Keep genuine lvalues and captured fields on the load path.
      const FunctionDecl *current = dyn_cast<FunctionDecl>(_builder->Scope().CurrentDecl());
      const bool uncaptured_value = !member && _builder->LambdaHelper().IsInLambdaBody() &&
          current && var->hasLocalStorage() && var->getDeclContext() != current &&
          !_builder->LambdaHelper().GetCapFld(var) && value_type->isIntegralOrEnumerationType() &&
          var->isUsableInConstantExpressions(*_builder->Context());
      if (static_value || uncaptured_value) {
        Expr::EvalResult folded;
        if (expr->EvaluateAsRValue(folded, *_builder->Context()) &&
            (member || !folded.HasSideEffects)) {
          const APValue &value = folded.Val;
          Result result = Result::nwNone();
          if (value.isInt()) {
            const llvm::APSInt &bits = value.getInt();
            TY_IDX type = _builder->TB().ConvertType(value_type);
            if (Is_wide_integer(value_type) && !uncaptured_value)
              result = Result::nwNode(Gen_wide_constant(type, bits), type);
            else if (bits.getBitWidth() <= 64)
              result = Result::nwIntConst(bits.isSigned() ? bits.getSExtValue()
                                                           : (INT64)bits.getZExtValue(), type);
          } else if (value.isFloat()) {
            TY_IDX type = _builder->TB().ConvertType(value_type);
            result = Result::nwTcon(Convert_float_to_tcon(type, value.getFloat()), type);
          } else if (value.isLValue() && value_type->isPointerType()) {
            const APValue::LValueBase base = value.getLValueBase();
            const INT64 offset = value.getLValueOffset().getQuantity();
            TY_IDX type = _builder->TB().ConvertType(value_type);
            if (!base) {
              result = Result::nwIntConst(offset, type);
            } else {
              ST_IDX symbol = ST_IDX_ZERO;
              if (const ValueDecl *target = base.dyn_cast<const ValueDecl *>()) {
                if (isa<FunctionDecl>(target) || isa<VarDecl>(target))
                  symbol = _builder->Get_decl_st(target);
              } else if (const StringLiteral *literal =
                             dyn_cast_or_null<StringLiteral>(base.dyn_cast<const Expr *>())) {
                symbol = WN_st_idx(ConvertStringLiteral(literal).Node());
              }
              if (symbol != ST_IDX_ZERO) {
                Set_ST_addr_saved(ST_ptr(symbol));
                WN *address = WN_CreateLda(OPR_LDA, Pointer_Mtype, MTYPE_V,
                                          offset, type, symbol);
                result = Result::nwNode(address, type);
              }
            }
          }
          if (!result.isNone()) {
            // Even when the member value is constant, evaluate its object.
            if (member)
              ConvertToNode(member->getBase(), Result::nwNone(), FALSE);
            return result;
          }
        }
      }
    }
    return ConvertLValueToRValue(sub);
  }

  case CK_UncheckedDerivedToBase:
  case CK_DerivedToBase:
  {
    QualType source_type = sub->getType();
    const bool pointer_source = source_type->isPointerType();
    if (pointer_source || source_type->isReferenceType())
      source_type = source_type->getPointeeType();
    const CXXRecordDecl *record = source_type->getAsCXXRecordDecl();
    Is_True(record && expr->path_begin() != expr->path_end(), ("missing base cast path"));
    Result source = ConvertExpr(sub);
    WN *address = pointer_source ? source.GetRValue() : source.GetLValue();
    if (WN_rtype(address) == MTYPE_M) {
      TY_IDX object_type = _builder->TB().ConvertType(source_type);
      WN *store = WGEN_StidTemp(object_type, address, ".base_object");
      WN_Set_Linenum(store, spos);
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), store);
      address = WN_Lda(Pointer_Mtype, 0, WN_st(store));
    }
    TY_IDX source_pointer = Make_Pointer_Type(_builder->TB().ConvertType(source_type));
    address = Handle_expr_for_copy(WhirlBlockUtil::getCurrentBlock(), address,
                                   source_pointer, spos, ".base_cast");
    WN *original = WN_COPY_Tree(address);
    ItaniumVTableContext *vtables =
      cast<ItaniumVTableContext>(_builder->Context()->getVTableContext());
    TY_IDX word = MTYPE_To_TY(Pointer_Mtype);
    for (auto position = expr->path_begin(); position != expr->path_end(); ++position) {
      const CXXBaseSpecifier *base = *position;
      const CXXRecordDecl *target = base->getType()->getAsCXXRecordDecl();
      if (base->isVirtual()) {
        WN *vptr = WN_Iload(Pointer_Mtype, 0, word, WN_COPY_Tree(address));
        INT64 slot = vtables->getVirtualBaseOffsetOffset(record, target).getQuantity();
        TYPE_ID offset_type = Mtype_TransferSign(MTYPE_I4, Pointer_Mtype);
        WN *offset = WN_Iload(offset_type, slot, MTYPE_To_TY(offset_type), vptr);
        address = WN_Add(Pointer_Mtype, address, offset);
      } else {
        INT64 offset = _builder->Context()->getASTRecordLayout(record)
                         .getBaseClassOffset(target).getQuantity();
        if (offset)
          address = WN_Add(Pointer_Mtype, address, WN_Intconst(Pointer_Mtype, offset));
      }
      record = target;
    }
    if (pointer_source) {
      WN *nonnull = WN_NE(Pointer_Mtype, original, WN_Intconst(Pointer_Mtype, 0));
      address = WGEN_CreateCselect(Pointer_Mtype, nonnull, address,
                                   WN_Intconst(Pointer_Mtype, 0));
    }
    TY_IDX target_pointer = Make_Pointer_Type(_builder->TB().ConvertType(record->getTypeForDecl()));
    return Result::nwNode(address, target_pointer);
  }

  case CK_ToUnion:
    // TODO
    return ConvertExpr(sub);

  case CK_BaseToDerived:
  {
    WN *wn = ConvertToNode(sub);
    Is_True(wn != NULL, ("bad wn"));
    if (WN_operator(wn) == OPR_ILOAD) {
      WN *stid = WGEN_StidTemp(to_ty, wn, ".cast.btod");
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
      WN_Set_Linenum(stid, spos);
      wn = WN_Ldid(TY_mtype(to_ty), WN_offset(stid), WN_st(stid), to_ty);
    }
    if (expr->isGLValue())
      to_ty = Make_Pointer_Type(to_ty);
    // back from the base's place in the derived class to its start; the
    // path leads from the derived class to the base, without virtual bases
    QualType derived = expr->getType();
    const bool pointer = derived->isPointerType();
    if (pointer)
      derived = derived->getPointeeType();
    const CXXRecordDecl *record = derived->getAsCXXRecordDecl();
    INT64 offset = 0;
    for (auto position = expr->path_begin(); position != expr->path_end(); ++position) {
      const CXXRecordDecl *target = (*position)->getType()->getAsCXXRecordDecl();
      offset += _builder->Context()->getASTRecordLayout(record)
                  .getBaseClassOffset(target).getQuantity();
      record = target;
    }
    if (offset != 0) {
      if (pointer)
        wn = Handle_expr_for_copy(WhirlBlockUtil::getCurrentBlock(), wn,
                                  to_ty, spos, ".cast.btod");
      // a constant is folded, and freed, by WN_Sub: copy it first
      WN *original = pointer ? WN_COPY_Tree(wn) : NULL;
      WN *address = WN_Sub(Pointer_Mtype, wn, WN_Intconst(Pointer_Mtype, offset));
      if (pointer) {
        WN *nonnull = WN_NE(Pointer_Mtype, original, WN_Intconst(Pointer_Mtype, 0));
        address = WGEN_CreateCselect(Pointer_Mtype, nonnull, address,
                                     WN_Intconst(Pointer_Mtype, 0));
      }
      wn = address;
    }
    return Result::nwNode(wn, to_ty);
  }

#if 0
  case CK_LValueBitCast:
    // TODO
    Is_True(FALSE, ("unsupported CK_LValueBitCast"));
  case CK_ObjCObjectLValueCast:
  case CK_ZeroToOCLQueue:
    // TODO
    Is_True(FALSE, ("unsupported CK_LValueBitCast"));
#endif

  default:
    Is_True(FALSE, ("New cast kind?"));
  }
  return Result::nwNone();
}


Result
WhirlExprBuilder::ConvertImplicitCastExpr(const ImplicitCastExpr *expr, Result dest) {
  TRACE_FUNC();
  return ConvertCastExpr(cast<CastExpr>(expr), dest);
}

// For the specified symbol, generate a sequence of stores
static void
Emit_store_for_pad(WN *addr_wn, UINT pad, UINT current_offset, SRCPOS spos) {
  Is_True(addr_wn != NULL, ("invalid addr"));
  WN *zero_wn = WN_Intconst(MTYPE_U4, 0);
  WN *pad_wn = WN_Intconst(MTYPE_U4, pad);

  TY_IDX mstore_ty = Make_Pointer_Type(MTYPE_To_TY(MTYPE_U1)); // char *
  WN *ret = WN_CreateMstore(current_offset, mstore_ty, zero_wn, addr_wn, pad_wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), ret);
  WN_Set_Linenum(ret, spos); 
}

// Emit array initialization
Result
WhirlExprBuilder::EmitArrayInitialization(const clang::InitListExpr *expr, Result dest, UINT current_offset) {
  Is_True(!dest.isNone(), ("no dest for array init"));
  TY_IDX ty_arr = _builder->TB().ConvertType(expr->getType());
  const ConstantArrayType *cat = _builder->Context()->getAsConstantArrayType(expr->getType());
  Is_True(cat != NULL, ("InitListExpr is not ConstantArrayType"));
  unsigned num_init = expr->getNumInits();
  unsigned num_element = cat->getSize().getZExtValue();
  TY_IDX ty_ele = _builder->TB().ConvertType(cat->getElementType());
  unsigned num_set = std::min(num_init, num_element);
  UINT pad = 0;
  UINT i;

  SRCPOS spos = SetSrcPos(getLocation(expr));

  TYPE_ID idx_mty = num_element > INT_MAX ? MTYPE_I8 : MTYPE_I4;
  WN *num_wn = WN_Intconst(idx_mty, num_element);
  Is_True(!dest.isNone(), ("dest is none"));
  WN *lda_wn = dest.GetLValue();

  // handle constant array that has non trivial initializer
  int element = 0;
  if (const CXXRecordDecl *record =
        _builder->DeclBuilder().ConvertConstantArrayType(expr->getType(),
                                                           element)) {
    std::vector<const Expr*> elems;
    elems.reserve(num_element);
    _builder->DeclBuilder().CollectInitListItems(expr, elems);

    if (record->hasNonTrivialDestructor()) {
      EmitClassArray(expr, lda_wn, spos);
      return Result::nwNone();
    }

    // only handle non trivial initializer here
    if (isa<CXXConstructExpr>(elems[0]) &&
        _builder->DeclBuilder().GetNonTrivialInitializer(elems[0])) {

      TY_IDX ele_pty = Make_Pointer_Type(ty_ele);
      ST *fst = Gen_Temp_Symbol(ele_pty, ".init.ptr");
      WN *st_wn = WN_Stid(MTYPE_U8, 0, fst, ele_pty, lda_wn);
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
      WN_Set_Linenum(st_wn, spos);
  
      TY_IDX num_ty = MTYPE_To_TY(idx_mty);
      ST *num_st = MTYPE_To_PREG(idx_mty);
      PREG_NUM num_ofst = Create_Preg(idx_mty, ".init.idx");
      st_wn = WN_Stid(idx_mty, num_ofst, num_st, num_ty,
                      WN_Intconst(idx_mty, num_element -1));
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
      WN_Set_Linenum(st_wn, spos);
  
      const Expr *init_expr;
      for (UINT i = 0; i < elems.size(); ++i) {
        init_expr = elems[i];
        if (init_expr == NULL) {
          Is_True(FALSE, ("TODO")); // generate mstore with 0 to dest
          continue;
        }
  
        // convert init whirl node
        Result tmp = Result::nwSym(ST_st_idx(fst), ele_pty);
        tmp.SetDeref();
        WN *init_wn = ConvertToNode(init_expr, tmp);
        if (init_wn && !OPERATOR_is_expression(WN_operator(init_wn))) {
          WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), init_wn);
          WN_Set_Linenum(init_wn, spos);
        }
  
        // adjust offset for next initialize
        WN *ld = WN_Ldid(MTYPE_U8, 0, fst, ele_pty);
        WN *add_wn = WN_Add(WN_rtype(ld), ld,
                            WN_Intconst(MTYPE_U8,
                                        TY_size(ty_arr) / elems.size()));
        WN *st_wn = WN_Stid(WN_rtype(add_wn), 0, fst, ele_pty, add_wn);
        WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
        WN_Set_Linenum(st_wn, spos);
      }
      return Result::nwNone();

    }
  }

  // no need to create zero initialized for CXXConstructExpr 
  bool need_zero_initd = true;

  for (i = 0; i < num_element; ++i) {
    if (i >= num_init && !expr->hasArrayFiller())
      break;
    const Expr *init = i < num_init ? expr->getInit(i)
                                    : expr->getArrayFiller();

    // generate padding for ImplicitValueInitExpr
    if (isa<ImplicitValueInitExpr>(init)) {
      pad += TY_size(ty_ele);
      continue;
    }
    if (pad > 0) {
      Emit_store_for_pad(WN_COPY_Tree(lda_wn),
                         pad, i * TY_size(ty_ele) - pad,
                         spos);
      pad = 0;
    }

    // handle StringLiteral
    // such as: char fname[3][5] = {"f1", "f2", "f3");
    if (isa<StringLiteral>(init)) {
      TY_IDX ty = _builder->TB().ConvertType(init->getType());
      Is_True(TY_kind(ty) == KIND_ARRAY, ("invalid ty"));
      WN *ret_wn = ConvertToNode(init);
      UINT len = cast<StringLiteral>(init)->getByteLength();
      GenMstoreForString(lda_wn, ret_wn, ty, len,
                         i * TY_size(ty_ele), spos);
      need_zero_initd = false;
      continue;
    }

    WN *array_wn = WN_Ternary(OPR_ARRAY, Pointer_Mtype,
                              WN_COPY_Tree(lda_wn), WN_COPY_Tree(num_wn),
                              WN_Intconst(MTYPE_U4, i));
    WN_element_size(array_wn) = TY_size(ty_ele);

    if (isa<InitListExpr>(init)) {
      Result tmp = Result::nwNode(array_wn, ty_arr);
      tmp.SetArray();
      ConvertInitListExpr(cast<InitListExpr>(init),
                          tmp,
                          i * TY_size(ty_ele));
    } else if (isa<CXXConstructExpr>(init)) {
      // CXXConstructExpr have dafaul ctor
      // no need to be zero initialized
      need_zero_initd = false;

      // adjust offset
      TY_IDX pty = Make_Pointer_Type(ty_ele);
      ST *tmp_st = Gen_Temp_Symbol(pty, ".init.ptr");
      WN *ldid_wn = WN_Ldid(MTYPE_U8, 0, tmp_st, pty);
      WN *adjust_wn = WN_Add(MTYPE_U8, WN_COPY_Tree(lda_wn),
                       WN_Intconst(MTYPE_U8, i * TY_size(ty_ele)));
      WN *stid_wn = WN_Stid(MTYPE_U8, 0, tmp_st, pty, adjust_wn);
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid_wn);
      WN_Set_Linenum(stid_wn, spos);

      Result tmp = Result::nwNode(ldid_wn, pty);
      WN *ret_wn = ConvertToNode(init, tmp);
      if (!OPERATOR_is_expression(WN_operator(ret_wn))) {
        WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), ret_wn);
        WN_Set_Linenum(ret_wn, spos);
      }
    } else {
      WN *ret_wn = ConvertToNode(init);
      Is_True(ret_wn != NULL, ("invaid return type"));

      if (OPERATOR_is_expression(WN_operator(ret_wn))) {
        ret_wn = WN_Istore(TY_mtype(ty_ele), 0,
                           Make_Pointer_Type(ty_ele),
                           array_wn, ret_wn);
        WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), ret_wn);
        WN_Set_Linenum(ret_wn, spos);
      }
    }
  }

  if (need_zero_initd && num_set < num_element) {
    unsigned pad_num = num_element - num_set;
    Emit_store_for_pad(WN_COPY_Tree(lda_wn),
                       pad_num * TY_size(ty_ele),
                       num_set * TY_size(ty_ele),
                       spos);
  }

  return Result::nwNone();
}

// Emit record initialization
// The members of an aggregate that are finished while a later one is built.
class AggregateCleanups {
  std::vector<ExpressionCleanupScope *> _scopes;
public:
  void Add(ST_IDX key, WN *cleanup) {
    _scopes.push_back(new ExpressionCleanupScope(key, cleanup));
  }
  ~AggregateCleanups() {
    while (!_scopes.empty()) {
      delete _scopes.back();
      _scopes.pop_back();
    }
  }
};

// The initialization of one member: its calls get their EH regions before
// the member itself needs a cleanup.
class AggregateMember {
  WhirlBuilder *_builder;
  AggregateCleanups &_cleanups;
  WN *_part, *_address;
  EH_part *_eh_part;
  bool &_defer;
  bool _active, _saved_defer;
  QualType _type;
  SRCPOS _spos;
public:
  AggregateMember(WhirlBuilder *builder, AggregateCleanups &cleanups, bool active,
                  bool &defer, QualType type, WN *address, SRCPOS spos)
    : _builder(builder), _cleanups(cleanups), _part(NULL), _address(address), _eh_part(NULL), _defer(defer),
      _active(active), _saved_defer(defer), _type(type), _spos(spos) {
    if (!_active) return;
    _defer = true;
    _eh_part = new EH_part;
    _part = WhirlBlockUtil::nwBlock();
  }
  ~AggregateMember() {
    if (!_active) return;
    _defer = _saved_defer;
    WhirlBlockUtil::popCurrentBlock();
    WhirlStmtBuilder(_builder).Append_eh_statements(WhirlBlockUtil::getCurrentBlock(), _part);
    delete _eh_part;
    if (WN *cleanup = WhirlExprBuilder(_builder).CleanupObject(_type, _address, _spos)) {
      ST *key = Create_tmp_sym(MTYPE_To_TY(MTYPE_I4), ".member.cleanup", _spos);
      _cleanups.Add(ST_st_idx(key), cleanup);
    }
  }
};

Result
WhirlExprBuilder::EmitRecordInitialization(const clang::InitListExpr *expr, Result dest, UINT current_offset) {
  Is_True(!dest.isNone(), ("no dest for record init"));
  TY_IDX ty = _builder->TB().ConvertType(expr->getType());
  TY_IDX pty = Make_Pointer_Type(ty);
  RecordDecl *record = expr->getType()->getAs<RecordType>()->getDecl();
  TY_IDX fld_ty;
  FLD_HANDLE fld = TY_fld(ty);
  INT pad = 0;
  INT emitted_bytes = 0;
  UINT field_num = 0;
  UINT elem_num = 0;
  SRCPOS spos = SetSrcPos(getLocation(expr));

  // make a new dest based on current address
  dest = Result::nwNode(dest.GetLValue(), pty);
  dest.SetRef();
  WN *targ_wn = dest.GetLValue();

  // Unwinding out of a later initializer destroys the finished members.
  AggregateCleanups finished;
  const bool protect = emit_exceptions && !record->isUnion() && expr->getNumInits() > 1 &&
                       expr->getType().isDestructedType() == QualType::DK_cxx_destructor;

  for (RecordDecl::field_iterator field = record->field_begin(),
       fieldEnd = record->field_end();
       field != fieldEnd; ++field, ++field_num) {
    Is_True(!fld.Is_Null(), ("Invalid field id %d for type 0x%x",
                              field_num, ty));
    if (elem_num >= expr->getNumInits())
      break;

    if (record->isUnion() && expr->getInitializedFieldInUnion() != *field) {
      fld = FLD_next(fld);
      continue;
    }
    if (field->isUnnamedBitfield()) {
      fld = FLD_next(fld);
      continue;
    }

    pad = FLD_ofst(fld) - emitted_bytes;
    if (pad > 0) {
      Emit_store_for_pad(WN_COPY_Tree(targ_wn),
                         pad,
                         FLD_ofst(fld) - pad,
                         spos);
      emitted_bytes += pad;
    }

    const Expr *init = expr->getInit(elem_num++);
    AggregateMember member(_builder, finished, protect, _defer_constructor_regions, field->getType(),
      protect ? WN_Add(Pointer_Mtype, WN_COPY_Tree(targ_wn),
                       WN_Intconst(Pointer_Mtype, FLD_ofst(fld))) : NULL, spos);
    BOOL is_bit_field = field->isBitField();
    if (Is_wide_bitfield(fld)) {
      const TY_IDX type = FLD_type(fld);
      WN *value = isa<ImplicitValueInitExpr>(init) ? Gen_null_const(type) : ConvertToNode(init);
      const unsigned offset = FLD_ofst(fld);
      Store_wide_bitfield(WhirlBlockUtil::getCurrentBlock(), WN_COPY_Tree(targ_wn),
                          offset, fld, value, TY_is_volatile(type), spos, false,
                          emitted_bytes - offset);
      emitted_bytes = offset + (FLD_bofst(fld) + FLD_bsize(fld) + 7) / 8;
      fld = FLD_next(fld);
      continue;
    }
    fld_ty = is_bit_field ? MTYPE_To_TY(MTYPE_BS) : FLD_type(fld);

    // generate padding for ImplicitValueInitExpr
    if (isa<ImplicitValueInitExpr>(init)) {
      if (FLD_next(fld).Is_Null())
        break;
      if (elem_num < expr->getNumInits() &&
          !isa<ImplicitValueInitExpr>(expr->getInit(elem_num))) {
        fld = FLD_next(fld);
        Emit_store_for_pad(WN_COPY_Tree(targ_wn),
                           FLD_ofst(fld) - emitted_bytes,
                           FLD_ofst(fld),
                           spos);
        emitted_bytes += pad;
      } else {
        fld = FLD_next(fld);
      }
      continue;
    }

     // set field id
     UINT field_id = _builder->TB().GetFieldIDFromDecl(*field);
     Is_True(field_id != 0, ("failed to get field id"));
     dest.SetFieldId(field_id);

     if (isa<InitListExpr>(init)) {
       Result ret = ConvertInitListExpr(cast<InitListExpr>(init),
                                   dest,
                                   current_offset + emitted_bytes); 
       if (!ret.isNone()) {
         WN *st_wn = WN_Istore(TY_mtype(fld_ty), FLD_ofst(fld), pty,
                               WN_COPY_Tree(targ_wn), ret.GetRValue(),
                               field_id);
         WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
         WN_Set_Linenum(st_wn, spos);
       }

       emitted_bytes += TY_size(fld_ty);
       fld = FLD_next(fld);
       continue; 
     } else if (init->getType()->isMemberPointerType()) {
       // a member pointer's value (for a member function, the {ptr, adj}
       // pair) comes from ConvertToNode
       WN *val = ConvertToNode(init);
       WN *st_wn = WN_Istore(TY_mtype(fld_ty), FLD_ofst(fld), pty,
                             WN_COPY_Tree(targ_wn), val, field_id);
       WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
       WN_Set_Linenum(st_wn, spos);
       emitted_bytes += TY_size(fld_ty);
       fld = FLD_next(fld);
       continue;
     } else {
       // a reference member gets the address of a temporary of its own
       Result ret = ConvertExpr(init, field->getType()->isReferenceType() ? Result::nwNone()
                                                                          : dest);
       INT size = TY_size(fld_ty);
       if (ret.isNone() || ret == dest) {
         emitted_bytes += size;
         fld = FLD_next(fld);
         continue;
       }

       WN *ret_wn = init->isGLValue() ? ret.GetLValue() : ret.GetRValue();
       Is_True(ret_wn != NULL, ("invalid return type"));
       
       if (isa<StringLiteral>(init) && TY_kind(fld_ty) == KIND_ARRAY) {
         UINT len = cast<StringLiteral>(init)->getByteLength();
         GenMstoreForString(targ_wn, ret_wn, fld_ty, len,
                            FLD_ofst(fld), spos);
         emitted_bytes += TY_size(fld_ty);
         fld = FLD_next(fld);
         continue;
       }

       WN *st_wn = WN_Istore(TY_mtype(fld_ty), is_bit_field ? 0 : FLD_ofst(fld),
                             pty, WN_COPY_Tree(targ_wn), ret_wn, field_id);
       WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
       WN_Set_Linenum(st_wn, spos);
   
       if (is_bit_field) {
         // find number of bytes to output
         INT num_of_bytes = ((FLD_bofst(fld) + FLD_bsize(fld) - 1) >> 3) + 1;
         // find number of bytes that have been output with previous bitfields
         INT bytes_out = emitted_bytes - FLD_ofst(fld);
         emitted_bytes += num_of_bytes - bytes_out;
       } else {
         emitted_bytes += size;
       }
       fld = FLD_next(fld);
     }
  }

  pad = TY_size(ty) - emitted_bytes;
  if (pad > 0)
    Emit_store_for_pad(WN_COPY_Tree(targ_wn),
                       pad,
                       emitted_bytes,
                       spos);

  return Result::nwNone();
}

Result
WhirlExprBuilder::EmitVectorInitialization(const InitListExpr *expr, Result dest, UINT current_offset) {
  TRACE_FUNC();
  Is_True(!dest.isNone(), ("no dest for vector init"));
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());

  const VectorType *VT = expr->getType()->getAs<VectorType> ();
  TY_IDX ty_ele = _builder->TB().ConvertType(VT->getElementType());

  unsigned num_init = expr->getNumInits();
  unsigned num_element = VT->getNumElements();
  unsigned num_set = std::min(num_init, num_element);

  SRCPOS spos = SetSrcPos(getLocation(expr));
  WN *targ_wn = dest.GetLValue();

  for (UINT i = 0; i != num_set; ++i) {
    const Expr *init = expr->getInit(i);
    Result ret = ConvertExpr(init);
    Is_True(!ret.isNone(), ("invalid init"));
    WN *wn = ret.GetRValue();
    INT offset = i * TY_size(ty_ele);
    WN *st_wn = WN_Istore(TY_mtype(ty_ele), offset,
                          Make_Pointer_Type(ty_ele),
                          WN_COPY_Tree(targ_wn), wn);
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
    WN_Set_Linenum(st_wn, spos);
    continue;
  }

  if (num_set < num_element) {
    unsigned pad = num_element - num_set;
    Emit_store_for_pad(WN_COPY_Tree(targ_wn),
                       pad * TY_size(ty_ele),
                       num_set * TY_size(ty_ele),
                       spos);
  }

  return Result::nwNone();
}

Result
WhirlExprBuilder::EmitComplexInitialization(const clang::InitListExpr *expr, Result dest, UINT current_offset) {
  TRACE_FUNC();
  Is_True(expr->getType()->isComplexType(), ("not complex type"));
  Is_True(expr->getNumInits() == 2, ("not 2 inits"));
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());

  WN *real = ConvertToNode(expr->getInit(0));
  Is_True(real != NULL, ("real wn is null"));
  WN *imag = ConvertToNode(expr->getInit(1));
  Is_True(imag != NULL, ("imag wn is null"));
  WN *pair = WN_Binary(OPR_PAIR, TY_mtype(ty_idx), real, imag);

  Result rhs = Result::nwNode(pair, ty_idx);
  if (dest.isNone())
    return rhs;

  EmitAssignNode(dest, rhs, ty_idx, R_NVALUE);
  return Result::nwNone();
}

Result
WhirlExprBuilder::ConvertInitListExpr(const InitListExpr *expr, Result dest, UINT current_offset) {
  TRACE_FUNC();
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  SRCPOS spos = SetSrcPos(getLocation(expr));
  BOOL is_dest_none = dest.isNone();
  if (is_dest_none)
    dest = Result::nwSym(ST_st_idx(Create_tmp_sym(ty_idx, ".init", spos)), ty_idx);

  Result ret = Result::nwNone();
  if (expr->getType()->isArrayType()) {
    ret = EmitArrayInitialization(expr, dest, current_offset);
  }
  else if (expr->getType()->isRecordType()) {
    ret = EmitRecordInitialization(expr, dest, current_offset);
  }
  else if (expr->getType()->isVectorType()) {
    ret = EmitVectorInitialization(expr, dest, current_offset);
  }
  else if (expr->getType()->isComplexType()) {
    ret = EmitComplexInitialization(expr, dest, current_offset);
  }
  else if (expr->isTransparent()) {
    ret = ConvertExpr(expr->getInit(0), dest);
  }
  else if (expr->getNumInits() == 0) {
    ret = Result::nwNode(Gen_null_const(ty_idx), ty_idx);
    if (is_dest_none) {
      EmitAssignNode(dest, ret, ty_idx, R_NVALUE);
    }
  }
  else {
    Is_True(false, ("Can't go to here."));
  }
  return is_dest_none ? dest : ret;
}

Result
WhirlExprBuilder::ConvertIntegerLiteral(const IntegerLiteral *expr) {
  TRACE_FUNC();
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  if (Is_wide_integer(expr->getType()))
    return Result::nwNode(Gen_wide_constant(ty_idx, expr->getValue()), ty_idx);
  return Result::nwIntConst(MTYPE_is_unsigned(TY_mtype(ty_idx)) ?
                       expr->getValue().getZExtValue() : expr->getValue().getSExtValue(),
                       ty_idx);
}

Result
WhirlExprBuilder::ConvertFloatingLiteral(const FloatingLiteral *expr) {
  TRACE_FUNC();
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  TCON_IDX tcon = Convert_float_to_tcon(ty_idx, expr->getValue());
  Result r = Result::nwTcon(tcon, ty_idx);
  r.SetType(ty_idx);
  return r;
}

Result
WhirlExprBuilder::ConvertLambdaExpr(const LambdaExpr *expr, Result dest) {
  TRACE_FUNC();
  LambdaPhase phase = _builder->LambdaHelper().SetLambdaPhase(IN_LAMBDA_CONSTRUCTOR);
  CXXRecordDecl *cxx_decl = expr->getLambdaClass();
  CXXRecordDecl::field_iterator cur_fld = cxx_decl->field_begin();
  int idx = 1;

  const VarDecl *lambda_var = _builder->LambdaHelper().GetLambdaVar(expr);
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  ST_IDX lambda_st = (dest.isSym() && dest.FieldId() == 0) ? dest.Sym() : (ST_IDX)0;
  SRCPOS spos = SetSrcPos(getLocation(expr));

  if(!lambda_var && lambda_st == (ST_IDX)0) {
    lambda_st = ST_st_idx(Create_tmp_sym(ty_idx, "lambda_var", spos));
  }
  if(expr->capture_size() > 0) {
    for (LambdaExpr::const_capture_init_iterator i = expr->capture_init_begin(),
                                                e = expr->capture_init_end();
        i != e; ++i, ++cur_fld, ++idx) {
      Result dest = Result::nwSym(lambda_st, ty_idx);
      dest.SetDot();
      dest.SetFieldId(idx);
      WN *init_wn = ConvertToNode(*i, dest);
      if (init_wn && OPERATOR_is_expression(WN_operator(init_wn)) &&
          !(WN_has_sym(init_wn) && ST_st_idx(WN_st(init_wn)) == lambda_st)) {
        TY_IDX fld_ty = _builder->TB().ConvertType(cur_fld->getType());
        UINT32 cur_field_id = 0;
        UINT64 ofst_value = 0;
        FLD_HANDLE fld = get_fld_and_offset(ty_idx, idx, cur_field_id, ofst_value);
        Is_True(!fld.Is_Null(), ("not find the field"));
        init_wn = WN_Stid(TY_mtype(fld_ty), ofst_value, ST_ptr(lambda_st), ty_idx, init_wn, idx);
        WN_Set_Linenum(init_wn, spos);
      }
      if (init_wn && !OPERATOR_is_expression(WN_operator(init_wn)))
        WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), init_wn);
    }
    Is_True(cur_fld == cxx_decl->field_end(), ("Lambda Fld/Var mismatch"));
  }

  _builder->LambdaHelper().SetLambdaPhase(phase);
  return Result::nwSym(lambda_st, ty_idx);
}

Result
WhirlExprBuilder::ConvertLValueToRValue(const clang::Expr* expr) {
#ifdef TARG_X8664
  if (!_builder->Context()->getLangOpts().CPlusPlus && expr->getType()->isAtomicType())
    return ConvertImplicitAtomicLoad(expr);
#endif
  // Load from the operand that is selected, instead of selecting an address: a
  // bit-field has none, and a variable without one can stay in a register.
  if (const ConditionalOperator *cond = dyn_cast<ConditionalOperator>(expr->IgnoreParens())) {
    const QualType type = cond->getType();
    if (!Is_wide_integer(type) && (type->isIntegralOrEnumerationType() ||
                                   type->isRealFloatingType() || type->isPointerType()))
      return ConvertConditionalOperator(cond, Result::nwNone(), TRUE, TRUE);
  }
  // The value of ++i is at hand, there is no need for the address of i.
  if (const UnaryOperator *inc = dyn_cast<UnaryOperator>(expr->IgnoreParens()))
    if (inc->isIncrementDecrementOp() && !Is_wide_integer(inc->getType()))
      return ConvertUnaryOperator(inc, TRUE, TRUE);
  Result r = ConvertExpr(expr);
  Is_True(r.isNode() || r.isSym() || r.isIntConst(),
          ("invalid lvalue to rvalue convert"));

  TY_IDX rty = _builder->TB().ConvertType(expr->getType());
  return r.ConvertToRValue(rty);
}

// The value to store in a temporary of type TY. An array has no value of its
// own: f().a gives the array's address inside the returned object, while the
// temporary holds its elements.
static WN *
Temporary_value(WN *value, TY_IDX ty) {
  if (TY_kind(ty) == KIND_ARRAY && WN_operator(value) == OPR_LDA)
    return WN_Iload(MTYPE_M, 0, ty, value);
  return value;
}

Result
WhirlExprBuilder::ConvertMaterializeTemporaryExpr(const MaterializeTemporaryExpr *expr, Result dest) {
  TRACE_FUNC();
  BOOL is_ref = FALSE;
  const ValueDecl *decl = expr->getExtendingDecl();
  Is_True(decl == NULL || isa<VarDecl>(decl), ("not var decl"));
  // A temporary bound to a reference variable (T&& or const T&) lives
  // as long as the reference, in a temp of its own the reference points to.
  if (decl && isa<VarDecl>(decl) && decl->getType()->isReferenceType() &&
      dest.isSym() && dest.IsRef()) {
    is_ref = TRUE;
  }

  TY_IDX ty = _builder->TB().ConvertType(expr->getType());
  TY_IDX pty = Make_Pointer_Type(ty);
  BOOL is_dest_none = dest.isNone();
  SRCPOS spos = SetSrcPos(getLocation(expr));

  bool needs_cleanup = false;
  Result tmp_dest = dest;
  if (is_dest_none || is_ref) {
    // generate a temp in memory is dest is NULL or dest is a ref
    static int matl_temp_index;
    char tmp_name[256];
    snprintf(tmp_name, sizeof(tmp_name), ".material.%d", matl_temp_index++);
    SYMTAB_IDX symtab = CURRENT_SYMTAB;
    if (decl && isa<VarDecl>(decl) &&
        dyn_cast<VarDecl>(decl)->hasGlobalStorage())
      symtab = GLOBAL_SYMTAB;
    // one made up front, with its __tcf (see the global var init)
    ST_IDX pre_st = symtab == GLOBAL_SYMTAB
                      ? _builder->DeclBuilder().GetGlobalTempST(expr)
                      : ST_IDX_ZERO;
    ST *tmp_st;
    if (pre_st)
      tmp_st = ST_ptr(pre_st);
    else {
      tmp_st = New_ST(symtab);
      ST_Init(tmp_st, Save_Str(tmp_name), CLASS_VAR,
              symtab == GLOBAL_SYMTAB ? SCLASS_FSTATIC : SCLASS_AUTO,
              EXPORT_LOCAL, ty);
    }
    tmp_dest = Result::nwSym(ST_st_idx(tmp_st), ty);
    // Register only after construction; a throwing constructor must not
    // destroy its own incomplete result object.
    if (!pre_st)
      needs_cleanup = expr->getType().isDestructedType() == QualType::DK_cxx_destructor;
  }

  if (expr->getType()->isMemberPointerType() && tmp_dest.isSym()) {
    // a member pointer temporary: its value from ConvertToNode
    WN *val = ConvertToNode(getSubExpr(expr));
    WN *stid = WN_Stid(TY_mtype(ty), 0, ST_ptr(tmp_dest.Sym()), ty, val);
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
    WN_Set_Linenum(stid, spos);
    if (is_ref) {
      ST *dest_st = ST_ptr(dest.Sym());
      WN *ref = WN_Stid(Pointer_Mtype, 0, dest_st, ST_type(dest_st),
                        tmp_dest.GetLValue());
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), ref);
      WN_Set_Linenum(ref, spos);
      return dest;
    }
    return tmp_dest;
  }

  Result ret = ConvertExpr(getSubExpr(expr), tmp_dest);
  if (needs_cleanup) {
    if (decl && cast<VarDecl>(decl)->hasGlobalStorage()) {
      // it lives to the exit
      WN *exit_call = Emit_dtor_call(_builder->DeclBuilder().GetStaticDtor(expr->getType(),
                                                                         tmp_dest.Sym()));
      WN_Set_Linenum(exit_call, spos);
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), exit_call);
    }
    else if (decl)
      Push_dtor_call_stack(expr->getType(), tmp_dest.Sym());
    else
      Push_dtor_for_copy_ctor(expr->getType(), tmp_dest.Sym());
    if (!decl || !cast<VarDecl>(decl)->hasGlobalStorage())
      Note_temporary_construction(tmp_dest.Sym(), ret.isNode() ? ret.Node()
                                : WN_last(WhirlBlockUtil::getCurrentBlock()));
  }
  if ((expr->getType()->isRecordType() || needs_cleanup) && tmp_dest.isSym())
    Mark_conditional_temporary_constructed(tmp_dest.Sym());

  if (is_dest_none) {
    if (!ret.isNone() && ret != tmp_dest) {
      WN *rhs = Temporary_value(ret.GetRValue(), ty);
      WN *stid = WN_Stid(TY_mtype(ty), 0,
                         ST_ptr(tmp_dest.Sym()), ty, rhs);
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
      WN_Set_Linenum(stid, spos);
      if (needs_cleanup) Note_temporary_construction(tmp_dest.Sym(), stid);
    }
    return tmp_dest;
  }

  // constructed in place (an elided move into an aggregate member, whose
  // destination is an address): nothing to store
  if (!is_ref && ret.isNode() && ret == dest)
    return dest;

  if (ret.isSym()) {
    Is_True(dest.isSym(), ("invalid ret R"));
    if (dest.Sym() != ret.Sym()) {
      if (is_ref) {
        // The value is in the temp (copied there if it is elsewhere);
        // the reference gets the temp's address.
        if (ret.Sym() != tmp_dest.Sym()) {
          WN *val = WN_Stid(TY_mtype(ty), 0, ST_ptr(tmp_dest.Sym()), ty,
                            Temporary_value(ret.GetRValue(), ty));
          WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), val);
          WN_Set_Linenum(val, spos);
        }
        ST *dest_st = ST_ptr(dest.Sym());
        WN *stid = WN_Stid(Pointer_Mtype, 0, dest_st, ST_type(dest_st),
                           tmp_dest.GetLValue());
        WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
        WN_Set_Linenum(stid, spos);
        return dest;
      }
      return ret;
    }
    else {
      Is_True(dest.FieldId() == ret.FieldId(),
              ("invalid ret R"));
    }
  }
  else if (ret.isNode()) {
    WN *tmp_wn = ret.Node();
    if (OPERATOR_is_stmt(WN_operator(tmp_wn))) {
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), tmp_wn);
    }
    else if (dest.isNode() && tmp_wn == dest.Node()) {
      // built in place
    }
    else if (OPERATOR_is_expression(WN_operator(tmp_wn))) {
      WN *lhs = dest.GetLValue();
      if (is_ref) {
        // the value goes in the temp; the reference gets its address
        // (also for a value with a symbol, such as a floating CONST)
        WN *tmp_stid = WN_Stid(TY_mtype(ty), 0, ST_ptr(tmp_dest.Sym()), ty,
                               Temporary_value(tmp_wn, ty));
        WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), tmp_stid);
        WN_Set_Linenum(tmp_stid, spos);
        if (needs_cleanup) Note_temporary_construction(tmp_dest.Sym(), tmp_stid);
        ST *dest_st = ST_ptr(dest.Sym());
        WN *stid = WN_Stid(Pointer_Mtype, 0, dest_st, ST_type(dest_st),
                           tmp_dest.GetLValue());
        WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
        WN_Set_Linenum(stid, spos);
      }
      else {
        // A member destination can be an address expression (this + offset),
        // not a symbol. Always evaluate and store the returned value there;
        // testing WN_has_sym on both sides discarded calls in initializers.
        WN *store = WN_Istore(TY_mtype(ty), 0, pty, lhs, tmp_wn);
        WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), store);
        WN_Set_Linenum(store, spos);
      }
    }
    else {
      Is_True(FALSE, ("not expr or stmt"));
    }
  }
  else if (!ret.isNone()) {
    WN *rhs = ret.GetRValue();
    WN *lhs = dest.GetLValue();
    if (is_ref) {
      WN *stid = WN_Stid(TY_mtype(ty), 0, ST_ptr(tmp_dest.Sym()), ty,
                         Temporary_value(rhs, ty));
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
      WN_Set_Linenum(stid, spos);

      Is_True(dest.isSym(), ("invalid ret R"));
      ST_IDX dest_st = dest.Sym();
      rhs = tmp_dest.GetLValue();
      stid = WN_Stid(WN_rtype(rhs), 0, ST_ptr(dest_st),
                     ST_type(dest_st), rhs);
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
      WN_Set_Linenum(stid, spos);
      return dest;
    }
    // TODO: not use istore
    WN *store = WN_Istore(TY_mtype(ty), 0, pty, lhs, rhs, 0);
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), store);
    WN_Set_Linenum(store, spos);
  }
  else if (is_ref) {
    // an initializer list has filled the temporary
    ST *dest_st = ST_ptr(dest.Sym());
    WN *stid = WN_Stid(Pointer_Mtype, 0, dest_st, ST_type(dest_st), tmp_dest.GetLValue());
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
    WN_Set_Linenum(stid, spos);
  }

  return dest;
}

Result
WhirlExprBuilder::ConvertMemberExpr(const MemberExpr *expr, BOOL retv) {
  TRACE_FUNC();

  ValueDecl *decl = expr->getMemberDecl();
  const Expr *base = expr->getBase();

  EnumConstantDecl *enum_decl = dyn_cast<EnumConstantDecl>(decl);
  if (enum_decl) {
    ConvertToNode(base, Result::nwNone(), FALSE);
    llvm::APSInt val = enum_decl->getInitVal();
    TY_IDX ty = _builder->TB().ConvertType(expr->getType());
    WN *ret = WN_Intconst(Mtype_comparison(TY_mtype(ty)),
                          val.isSigned()? val.getSExtValue() : val.getZExtValue());
    return Result::nwNode(ret, ty);
  }

  VarDecl *var_decl = dyn_cast<VarDecl>(decl);
  if (var_decl) {
    ConvertToNode(base, Result::nwNone(), FALSE);
    TY_IDX mem_ty = _builder->TB().ConvertType(decl->getType());
    ST_IDX st = _builder->Get_var_st(var_decl);
    Is_True(st != ST_IDX_ZERO, ("bad st"));
    return Result::nwSym(st, mem_ty);
  }

  Result r = ConvertExpr(base);

  if (!retv)
    return r;

  if (expr->isArrow()) {
    // make sure record type is converted
    Is_True(base->getType()->isPointerType(), ("not ptr type"));
    _builder->TB().ConvertType(base->getType()->getPointeeType());
  } else
    _builder->TB().ConvertType(base->getType());


  if (r.isNode() && !r.IsRef() &&
      WN_operator(r.Node()) == OPR_COMMA) {
    WN* comma = r.Node();
    TY_IDX ty = _builder->TB().ConvertType(base->getType());
    ST *temp;
    if (!expr->isArrow() && !base->isGLValue()) {
      Is_True(WN_rtype(comma) == MTYPE_M &&
              TY_kind(ty) == KIND_STRUCT,
              ("not return M for field access"));
    }
    else if (base->isGLValue()) {
      Is_True(WN_rtype(comma) == Pointer_Mtype &&
              TY_kind(ty) == KIND_STRUCT,
              ("not return M& for field access"));
    }
    else {
      Is_True(WN_rtype(comma) == Pointer_Mtype &&
              TY_kind(ty) == KIND_POINTER &&
              TY_kind(TY_pointed(ty)) == KIND_STRUCT,
              ("not return M* for field access"));
    }
    // for (*p++).f the value is the address of the object, not the object
    const bool is_address = !expr->isArrow() && base->isGLValue();
    if (is_address)
      ty = Make_Pointer_Type(ty);
    temp = Gen_Temp_Symbol(ty, ".mcall.");
    WN *stid = WN_Stid(TY_mtype(ty), 0, temp, ty, comma);
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), stid);
    WN_Set_Linenum(stid, SetSrcPos(getLocation(expr)));
    r = is_address ? Result::nwNode(WN_Ldid(Pointer_Mtype, 0, temp, ty), ty)
                   : Result::nwSym(ST_st_idx(temp), ty);
  }

  UINT32 fld_id = 0;
  BOOL   fld_ref = FALSE;
  if (isa<FieldDecl>(decl)) {
    FieldDecl *field = dyn_cast<FieldDecl>(decl);
    Is_True(field, ("FieldDecl should not be NULL"));
    fld_id = _builder->TB().GetFieldIDFromDecl(field);
    fld_ref = field->getType()->isReferenceType();
    // reset complete type
    TY_IDX base_ty = r.Ty();
    QualType qtype = base->getType();
    if (isa<DeclRefExpr>(base))
      qtype = cast<DeclRefExpr>(base)->getDecl()->getType();
    Update_pointee_ty(qtype, base_ty);
    r.SetType(base_ty);
  }

  if (expr->isArrow()) {
    if (r.IsAddrOf()) {
      r.ResetAddrOf();
      r.AddFieldId(fld_id);
    }
    else if (r.isSym()) {
      Is_True(!r.IsArrow() && !r.IsDeref() && !r.IsAddrOf(), ("TODO: arrow"));
      WN* ret = r.GetRValue();
      TY_IDX mem_ty = _builder->TB().ConvertType(base->getType());
      r = Result::nwNode(ret, mem_ty);
      r.AddFieldId(fld_id);
      r.SetArrow();
    }
    else if (r.isNode()) {
      Is_True(!r.IsDeref() && !r.IsAddrOf(), ("TODO: arrow"));
      if (r.FieldId() == 0) {
        TY_IDX mem_ty = _builder->TB().ConvertType(base->getType());
        // may be pointer to base/derived
        // or an array that decayed: its node is the address already
        Is_True(TY_kind(mem_ty) == TY_kind(r.Ty()) ||
                TY_kind(r.Ty()) == KIND_ARRAY, ("ty mismatch?"));
        r.SetType(mem_ty);
      }
      r.AddFieldId(fld_id);
      r.SetArrow();
    }
  }
  else {
    r.AddFieldId(fld_id);
  }

  if (fld_ref) {
    TY_IDX ty = _builder->TB().ConvertType(expr->getType());
    TY_IDX pty = Make_Pointer_Type(ty);
    r = r.ConvertToRValue(pty);
    r.SetRef();
  }

  if (expr->isGLValue())
    r.SetLValue();

  return r;
}

#ifdef C2W_ENABLE_OBJC
Result
WhirlExprBuilder::ConvertObjCBridgedCastExpr(const ObjCBridgedCastExpr *expr)
{
    TRACE_FUNC();
    Is_True(false, ("unsupported ConvertObjCBridgedCastExpr"));
    return Result::nwNone();
}

Result
WhirlExprBuilder::ConvertObjCEncodeExpr(const ObjCEncodeExpr *expr)
{
    TRACE_FUNC();
    Is_True(false, ("unsupported ConvertObjCEncodeExpr"));
    return Result::nwNone();
}

Result
WhirlExprBuilder::ConvertObjCIsaExpr(const ObjCIsaExpr *expr)
{
    TRACE_FUNC();
    Is_True(false, ("unsupported ConvertObjCIsaExpr"));
    return Result::nwNone();
}

Result
WhirlExprBuilder::ConvertObjCIvarRefExpr(const ObjCIvarRefExpr *expr)
{
    TRACE_FUNC();
    Is_True(false, ("unsupported ConvertObjCIvarRefExpr"));
    return Result::nwNone();
}

Result
WhirlExprBuilder::ConvertObjCMessageExpr(const ObjCMessageExpr *expr)
{
    TRACE_FUNC();
    Is_True(false, ("unsupported ConvertObjCMessageExpr"));
    return Result::nwNone();
}

Result
WhirlExprBuilder::ConvertObjCPropertyRefExpr(const ObjCPropertyRefExpr *expr)
{
    TRACE_FUNC();
    Is_True(false, ("unsupported ConvertObjCPropertyRefExpr"));
    return Result::nwNone();
}

Result
WhirlExprBuilder::ConvertObjCSelectorExpr(const ObjCSelectorExpr *expr)
{
    TRACE_FUNC();
    Is_True(false, ("unsupported ConvertObjCSelectorExpr"));
    return Result::nwNone();
}
#endif

Result
WhirlExprBuilder::ConvertOpaqueValueExpr(const OpaqueValueExpr *expr) {
  TRACE_FUNC();
  TY_IDX ty = _builder->TB().ConvertType(expr->getType());

  if (ST_IDX st_idx = _builder->DeclBuilder().FindOpaqueValue(expr))
    return Result::nwSym(st_idx, ty);

  Result ret = ConvertExpr(expr->getSourceExpr());
  if (ret.isSym()) {
    return ret;
  } else if (ret.isNode()) {
    ST *tmp_st = Gen_Temp_Symbol(ty, "__save_expr");
    WN *st_wn = WN_Stid(TY_mtype(ty), 0, tmp_st, ty, ret.GetRValue());
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
    WN_Set_Linenum(st_wn, GetSrcPos());
    _builder->DeclBuilder().AddOpaqueValue(expr, ST_st_idx(tmp_st));
    return Result::nwSym(ST_st_idx(tmp_st), ty);
  } else {
    Is_True(FALSE, ("invalid return for OpaqueValueExpr"));
  }
}

Result
WhirlExprBuilder::ConvertParenExpr(const ParenExpr *expr, Result dest, BOOL retv) {
  TRACE_FUNC();
  return ConvertExpr(expr->getSubExpr(), dest, retv);
}

#if LLVM_VERSION_MAJOR == 11
Result
WhirlExprBuilder::ConvertConstantExpr(const ConstantExpr *expr, Result dest, BOOL retv) {
  TRACE_FUNC();
  return ConvertExpr(expr->getSubExpr(), dest, retv);
}
#endif

Result
WhirlExprBuilder::ConvertPredefinedExpr(const PredefinedExpr *expr) {
  TRACE_FUNC();
  const StringLiteral *str = expr->getFunctionName();
  Is_True(str != nullptr, ("no StringLiteral name in PredefinedExpr"));
  return ConvertStringLiteral(str);
}

Result
WhirlExprBuilder::ConvertPseudoObjectExpr(const PseudoObjectExpr *expr) {
  TRACE_FUNC();
  Is_True(false, ("TODO: unsupported ConvertPseudoObjectExpr"));
  return Result::nwNone();
}

#ifdef TARG_X8664
// A shuffle that is one SSE instruction: SHUFPS, SHUFPD, PSHUFD, PSHUFLW,
// PSHUFHW, the unpacks, MOVHLPS and MOVLHPS (the forms Clang's intrinsic
// headers write with __builtin_shufflevector). Returns INTRINSIC_NONE and
// leaves the operands alone otherwise.
static INTRINSIC
Shuffle_Intrinsic(TYPE_ID vmt, const std::vector<INT> &m, INT n,
                  bool &two_args, bool &swapped, INT &imm) {
  INT r = m.size();
  if (r != n)
    return INTRINSIC_NONE;
  for (INT i = 0; i < r; i++)
    if (m[i] < 0)
      return INTRINSIC_NONE;
  imm = -1;
  two_args = true;
  swapped = false;
#define C2W_MASK(...) (m == std::vector<INT>({__VA_ARGS__}))
  switch (vmt) {
  case MTYPE_V16F4:
    if (C2W_MASK(0, 4, 1, 5)) return INTRN_UNPCKLPS;
    if (C2W_MASK(2, 6, 3, 7)) return INTRN_UNPCKHPS;
    // (not INTRN_MOVHLPS/MOVLHPS: they give wrong results; both are a
    // SHUFPS too)
    if (m[0] < 4 && m[1] < 4 && m[2] >= 4 && m[3] >= 4) {
      imm = m[0] | m[1] << 2 | (m[2] - 4) << 4 | (m[3] - 4) << 6;
      return INTRN_SHUFPS;
    }
    if (m[0] >= 4 && m[1] >= 4 && m[2] < 4 && m[3] < 4) {
      // the first two from b: SHUFPS with the operands swapped
      swapped = true;
      imm = (m[0] - 4) | (m[1] - 4) << 2 | m[2] << 4 | m[3] << 6;
      return INTRN_SHUFPS;
    }
    break;
  case MTYPE_V16F8:
    if (m[0] < 2 && m[1] >= 2) {
      imm = m[0] | (m[1] - 2) << 1;
      return INTRN_SHUFPD;
    }
    break;
  case MTYPE_V16I4:
    if (C2W_MASK(0, 4, 1, 5)) return INTRN_PUNPCKLDQ128;
    if (C2W_MASK(2, 6, 3, 7)) return INTRN_PUNPCKHDQ128;
    if (m[0] < 4 && m[1] < 4 && m[2] < 4 && m[3] < 4) {
      two_args = false;
      imm = m[0] | m[1] << 2 | m[2] << 4 | m[3] << 6;
      return INTRN_PSHUFD;
    }
    break;
  case MTYPE_V16I8:
    if (C2W_MASK(0, 2)) return INTRN_PUNPCKLQDQ;
    if (C2W_MASK(1, 3)) return INTRN_PUNPCKHQDQ;
    break;
  case MTYPE_V16I2:
    if (C2W_MASK(0, 8, 1, 9, 2, 10, 3, 11)) return INTRN_PUNPCKLWD128;
    if (C2W_MASK(4, 12, 5, 13, 6, 14, 7, 15)) return INTRN_PUNPCKHWD128;
    if (m[0] < 4 && m[1] < 4 && m[2] < 4 && m[3] < 4 &&
        C2W_MASK(m[0], m[1], m[2], m[3], 4, 5, 6, 7)) {
      two_args = false;
      imm = m[0] | m[1] << 2 | m[2] << 4 | m[3] << 6;
      return INTRN_PSHUFLW;
    }
    if (m[4] >= 4 && m[5] >= 4 && m[6] >= 4 && m[7] >= 4 &&
        m[4] < 8 && m[5] < 8 && m[6] < 8 && m[7] < 8 &&
        C2W_MASK(0, 1, 2, 3, m[4], m[5], m[6], m[7])) {
      two_args = false;
      imm = (m[4] - 4) | (m[5] - 4) << 2 | (m[6] - 4) << 4 | (m[7] - 4) << 6;
      return INTRN_PSHUFHW;
    }
    break;
  case MTYPE_V16I1:
    if (C2W_MASK(0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23))
      return INTRN_PUNPCKLBW128;
    if (C2W_MASK(8, 24, 9, 25, 10, 26, 11, 27, 12, 28, 13, 29, 14, 30, 15, 31))
      return INTRN_PUNPCKHBW128;
    break;
  default:
    break;
  }
#undef C2W_MASK
  return INTRINSIC_NONE;
}
#endif

Result
WhirlExprBuilder::ConvertShuffleVectorExpr(const ShuffleVectorExpr *expr) {
  // __builtin_shufflevector(a, b, i0, i1, ...): element k of the result is
  // element i_k of a's elements followed by b's; -1 leaves it undefined.
  ASTContext *ctx = _builder->Context();
  TY_IDX rty = _builder->TB().ConvertType(expr->getType());
  QualType src_qt = expr->getExpr(0)->getType();
  const VectorType *svt = src_qt->getAs<VectorType>();
  Is_True(svt, ("shufflevector of a non-vector"));
  INT n = svt->getNumElements();
  TY_IDX sty = _builder->TB().ConvertType(src_qt);
  TY_IDX ety = _builder->TB().ConvertType(svt->getElementType());
  std::vector<INT> mask;
  for (unsigned k = 0; k + 2 < expr->getNumSubExprs(); k++)
    mask.push_back((INT) expr->getShuffleMaskIdx(*ctx, k).getSExtValue());

  WN *a = ConvertToNode(expr->getExpr(0));
  WN *b = ConvertToNode(expr->getExpr(1));
#ifdef TARG_X8664
  bool two_args, swapped;
  INT imm;
  INTRINSIC iopc = Shuffle_Intrinsic(TY_mtype(rty), mask, n, two_args,
                                     swapped, imm);
  if (iopc != INTRINSIC_NONE && TY_mtype(rty) == TY_mtype(sty)) {
    if (swapped) {
      WN *t = a;
      a = b;
      b = t;
    }
    WN *kids[3];
    INT nk = 0;
    kids[nk++] = WGEN_CreateParm(TY_mtype(sty), a, sty);
    if (two_args)
      kids[nk++] = WGEN_CreateParm(TY_mtype(sty), b, sty);
    if (imm >= 0)
      kids[nk++] = WGEN_CreateParm(MTYPE_I4, WN_Intconst(MTYPE_I4, imm),
                                   MTYPE_To_TY(MTYPE_I4));
    WN *wn = WN_Create_Intrinsic(OPR_INTRINSIC_OP, TY_mtype(rty), MTYPE_V,
                                 iopc, nk, kids);
    return Result::nwNode(wn, rty);
  }
#endif
  // otherwise element by element
  WN *blk = WN_CreateBlock();
  SRCPOS pos = GetSrcPos();
  ST *sa = C2W_Vector_Temp(blk, sty, a, pos);
  ST *sb = C2W_Vector_Temp(blk, sty, b, pos);
  ST *res = C2W_Vector_Temp(blk, rty, NULL, pos);
  for (INT k = 0; k < (INT) mask.size(); k++) {
    INT idx = mask[k] < 0 ? 0 : mask[k];
    C2W_Vector_Set_Elt(blk, res, ety, k,
                       C2W_Vector_Elt(idx < n ? sa : sb, ety, idx % n), pos);
  }
  WN *val = WN_Ldid(TY_mtype(rty), 0, res, rty);
  return Result::nwNode(WGEN_CreateComma(TY_mtype(rty), blk, val), rty);
}

Result
WhirlExprBuilder::ConvertStmtExpr(const StmtExpr *expr) {
  TRACE_FUNC();
  const CompoundStmt *stmt = expr->getSubStmt();
  QualType qtype = expr->getType();
  Statement_expression_part part;

  if (qtype->isVoidType()) {
    WhirlStmtBuilder stmt_bldr(_builder);
    WN *ret = stmt_bldr.ConvertStmt(stmt);
    if (ret)
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), ret);
    return Result::nwNone();
  } else {
    // create tmp st
    TY_IDX ty_idx = _builder->TB().ConvertType(qtype);
    ST *tmp_st = Create_tmp_sym(ty_idx, ".anon", 0);
    Is_True(isa<CompoundStmt>(stmt), ("should be CompoundStmt"));

    WhirlStmtBuilder stmt_bldr(_builder);
    WN *ret = stmt_bldr.ConvertCompoundStmt(stmt, ST_st_idx(tmp_st));
    if (ret)
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), ret);
    return Result::nwSym(ST_st_idx(tmp_st), ty_idx);
  }
}

Result
WhirlExprBuilder::ConvertStringLiteral(const StringLiteral *expr) {
  TRACE_FUNC();
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  TCON_IDX tcon = Convert_string_to_tcon(expr, ty_idx);
  ST *st = New_Const_Sym(tcon, ty_idx);
  WN *wn = WN_Lda(Pointer_Mtype, ST_ofst(st), st);
  Set_ST_addr_saved(st);
  return Result::nwNode(wn, ty_idx);
}

Result
WhirlExprBuilder::ConvertSubstNonTypeTemplateParmExpr(const SubstNonTypeTemplateParmExpr *expr) {
  TRACE_FUNC();
  return ConvertExpr(expr->getReplacement());
}

Result
WhirlExprBuilder::ConvertTypeTraitExpr(const TypeTraitExpr *expr) {
  TRACE_FUNC();
  bool val = expr->getValue();
  WN *ret = WN_Intconst(MTYPE_I4, val);
  return Result::nwNode(ret, MTYPE_To_TY(MTYPE_I4));
}

// This function is used to process
// UO_PostInc/UO_PostDec/UO_PreInc/UO_PreDec for UnaryOperator
// since this function may be called more than once.
// such as: --(i ? i : j)
Result
WhirlExprBuilder::ConvertPrePostIncDec(
  const UnaryOperator *expr, WN *wn_sub, TY_IDX dst_ty, RV rv) {
  UnaryOperatorKind opcode = expr->getOpcode();
  Is_True(opcode == UO_PostInc ||
          opcode == UO_PostDec ||
          opcode == UO_PreInc ||
          opcode == UO_PreDec,
          ("invalid UnaryOperator for ConvertPrePostIncDec"));

  // handle OPR_COMMA: such as: --(++i)
  WN *comma_blk = NULL;
  if (WN_operator(wn_sub) == OPR_COMMA) {
    comma_blk = WN_kid0(wn_sub);
    wn_sub = WN_kid1(wn_sub);
  }

  Is_True(wn_sub != NULL &&
          (WN_operator(wn_sub) == OPR_LDID ||
           WN_operator(wn_sub) == OPR_ILOAD),
          ("WN for ConvertPrePostIncDec can not be NULL"));
  Is_True(dst_ty != (TY_IDX)0,
          ("TY for ConvertPrePostIncDec can not be NULL"));

  UINT field_id = OPERATOR_has_field_id(WN_operator(wn_sub))
                    ? WN_field_id(wn_sub) : 0;
  INT64 offset = OPERATOR_has_offset(WN_operator(wn_sub))
                    ? WN_offset(wn_sub) : 0;
  TYPE_ID dtype = TY_mtype(dst_ty);
  TYPE_ID rtype = Mtype_comparison(dtype);
  // Store to a bit-field as such, not to the whole word that it is in.
  const TYPE_ID store_desc = WN_desc(wn_sub) == MTYPE_BS ? MTYPE_BS : dtype;

  // get block for internal statements
  WN* block = (rv != R_NVALUE) ? WN_CreateBlock() : WhirlBlockUtil::getCurrentBlock();
  if (comma_blk) {
    if (rv == R_NVALUE)
      WN_INSERT_BlockLast(block, comma_blk);
    else
      block = comma_blk;
  }

  SRCPOS spos = SetSrcPos(getLocation(expr));
  WN_Set_Linenum(block, spos);

  BOOL gen_istore = FALSE; // istore or stid
  WN *ret_value = NULL;    // return value
  WN *rhs = NULL;          // rhs for the store
  WN *addr = NULL;         // address to be load/store
  TY_IDX load_ty = TY_IDX_ZERO;  // ty for iload/istore
  ST *st = NULL;           // st to be load/store

  if (WN_operator(wn_sub) == OPR_ILOAD) {
    gen_istore = TRUE;
    load_ty = WN_load_addr_ty(wn_sub);
    // handle address to load/store
    addr = WN_kid0(wn_sub);
    Is_True(WN_rtype(addr) == Pointer_Mtype, ("not ptr mtype"));
    TY_IDX ptr_ty = Make_Pointer_Type(dst_ty);

#if 0  // creating pointer temporaries is bad for alias analysis
    // don't gen copy addr for 'this' symbol
    if (!WN_has_sym(addr)
        || strcmp(ST_name(WN_st(addr)), "this") != 0
        || TY_kind(TY_pointed(WN_type(addr))) != KIND_STRUCT) {
#else
    // The value of ++a[i++] is loaded again after the store.
    if (WN_hasReturnValueLDID(addr) ||
        (rv != R_NVALUE && expr->isPrefix() && Compute_address_once(addr)))
#endif
    {
      addr = Handle_expr_for_copy(block, addr, ptr_ty, GetSrcPos());
      if (addr != WN_kid0(wn_sub))
        WN_kid0(wn_sub) = addr;
    }
    addr = WN_COPY_Tree_Without_Commas(addr);
  }
  else {
    Is_True(WN_operator(wn_sub) == OPR_LDID, ("not ldid"));
    st = WN_st(wn_sub);
  }

  // handle return value for postfix incr/decr
  if (rv != R_NVALUE && expr->isPostfix()) {
    WN *st_wn = WGEN_StidTemp(dst_ty, wn_sub, ".anon.");
    WN_INSERT_BlockLast(block, st_wn);
    WN_Set_Linenum(st_wn, GetSrcPos());
    wn_sub = WN_CreateLdid(OPR_LDID, rtype, WN_desc(st_wn),
                           WN_offset(st_wn), WN_st(st_wn), dst_ty);
    ret_value = WN_COPY_Tree(wn_sub);
  }

  // handle bool types
  QualType type = expr->getSubExpr()->getType();
  if (type->isBooleanType()) {
    Is_True(expr->isIncrementOp(), ("only incr on boolean type"));
    rhs = WN_Intconst(rtype, 1);
  }
  else {
    WN *one = NULL;
    if (type->isIntegerType()) {
      one = WN_Intconst(rtype, 1);
    }
    else if (type->isRealFloatingType()) {
      one = WN_Floatconst(Mtype_complex_to_real(rtype), 1.0);
    }
    else if (const PointerType *ptr = type->getAs<PointerType>()) {
      QualType ptree = ptr->getPointeeType();
      if (ptree->isArrayType() && ptree->isVariablyModifiedType()) {
        // Path64: step by the run-time size of the VLA pointed to, from
        // the saved bounds (upstream re-evaluated the size expression
        // and stepped by the element count).
        one = _builder->Emit_vla_size(ptree);
      }
      else {
        Is_True(!type->isFunctionType(), ("func ptr ++?"));
        TY_IDX ptr_ty = _builder->TB().ConvertType(ptree);
        UINT64 element_size = TY_size(ptr_ty);
        if (_builder->Lang_CPP() && ptree->isRecordType())
          element_size = _builder->Context()->getTypeSizeInChars(ptree).getQuantity();
        one = WN_Intconst(rtype, element_size);
      }
    }
    else {
      Is_True(FALSE, ("TODO"));
    }
    rhs = WN_Binary(expr->isIncrementOp() ? OPR_ADD : OPR_SUB,
                    rtype, wn_sub, one);
  }
  Is_True(rhs != NULL, ("rhs is NULL"));

  if (rv != R_NVALUE && expr->isPrefix()) {
    Is_True(ret_value == NULL, ("ret value already set"));
    ret_value = WN_COPY_Tree(wn_sub);
  }

  WN *store = NULL;
  if (gen_istore) {
    Is_True(addr != NULL, ("addr is NULL"));
    store = WN_CreateIstore(OPR_ISTORE, MTYPE_V, store_desc,
                            offset, load_ty, rhs, addr, field_id);
  }
  else {
    Is_True(st != NULL, ("st is NULL"));
    store = WN_Stid(store_desc, offset, st, ST_type(st), rhs, field_id);
  }
  WN_INSERT_BlockLast(block, store);
  WN_Set_Linenum(store, spos);

  if (rv == R_LVALUE && expr->isPrefix()) {
    // the variable itself, to store to it or to bind a reference to it
    const bool bits = store_desc == MTYPE_BS;
    WN *lvalue;
    TY_IDX lvalue_ty = bits ? (gen_istore ? load_ty : Make_Pointer_Type(ST_type(st)))
                            : Make_Pointer_Type(dst_ty);
    if (gen_istore) {
      lvalue = WN_COPY_Tree_Without_Commas(addr);
      if (offset != 0)
        lvalue = WN_Add(Pointer_Mtype, lvalue, WN_Intconst(Pointer_Mtype, offset));
    }
    else {
      Set_ST_addr_saved(st);
      lvalue = WN_Lda(Pointer_Mtype, offset, st, 0);
    }
    Result r = Result::nwNode(WGEN_CreateComma(Pointer_Mtype, block, lvalue), lvalue_ty);
    if (bits)
      r.SetFieldId(field_id);
    r.SetLValue();
    return r;
  }

  if (rv != R_NVALUE) {
    Is_True(ret_value != NULL, ("ret value is null"));
    WN *comma = WGEN_CreateComma(rtype, block, ret_value);
    Result r = Result::nwNode(comma, dst_ty);
    r.SetRValue();
    return r;
  }
  else {
    return Result::nwNone();
  }
}

Result
WhirlExprBuilder::ConvertUnaryOperator(const UnaryOperator *expr, BOOL retv, BOOL load) {
  TRACE_FUNC();
  // __extension__ only silences warnings; its operand can be an lvalue.
  if (expr->getOpcode() == UO_Extension)
    return ConvertExpr(expr->getSubExpr(), Result::nwNone(), retv);
  if (expr->isIncrementDecrementOp()) {
#ifdef TARG_X8664
    if (!_builder->Context()->getLangOpts().CPlusPlus &&
        expr->getSubExpr()->getType()->isAtomicType())
      return ConvertImplicitAtomicUpdate(expr->getSubExpr(), NULL, NULL,
                                         expr->isIncrementOp(), expr->isPostfix(), retv);
#endif
    if (Is_wide_integer(expr->getSubExpr()->getType())) {
      const QualType value = expr->getSubExpr()->getType();
      const TY_IDX ty = _builder->TB().ConvertType(value);
      const TY_IDX ptr_ty = Make_Pointer_Type(ty);
      WN *block = WN_CreateBlock();
      Result lhs = ConvertExpr(expr->getSubExpr());
      if (lhs.IsWideBitFieldLValue()) {
        Result saved = SaveWideBitFieldBase(lhs, block);
        WN *old = saved.ConvertToRValue(ty).GetRValue();
        const bool return_old = expr->isPostfix() && retv;
        ST *temp = NULL;
        if (return_old) {
          temp = Gen_Temp_Symbol(ty, ".wide.old");
          WN_INSERT_BlockLast(block, WN_Stid(MTYPE_M, 0, temp, ty, old));
          old = WN_Ldid(MTYPE_M, 0, temp, ty);
        }
        WN *one = Gen_wide_constant(ty, llvm::APInt(128, 1));
        WN *updated = Gen_wide_binary(expr->isIncrementOp() ? BO_Add : BO_Sub,
                                      value, value, old, one);
        Result result = EmitWideBitFieldAssignment(saved, block, updated,
                                                     return_old ? R_NVALUE : GetRV(expr, retv));
        if (!return_old) return result;
        return Result::nwNode(WGEN_CreateComma(MTYPE_M, block,
                                                WN_Ldid(MTYPE_M, 0, temp, ty)), ty);
      }
      WN *address = WGEN_StidTemp(ptr_ty, lhs.GetLValue(), ".wide.address");
      ST *old = Gen_Temp_Symbol(ty, ".wide.old");
      ST *next = Gen_Temp_Symbol(ty, ".wide.next");
      const SRCPOS pos = GetSrcPos();
      auto append = [&](WN *stmt) {
        WN_Set_Linenum(stmt, pos);
        WN_INSERT_BlockLast(block, stmt);
      };
      auto read_address = [&]() {
        return WN_Ldid(Pointer_Mtype, WN_offset(address), WN_st(address), ptr_ty);
      };
      append(address);
      append(WN_Stid(MTYPE_M, 0, old, ty, WN_Iload(MTYPE_M, 0, ty, read_address())));
      WN *one = Gen_wide_constant(ty, llvm::APInt(128, 1));
      WN *updated = Gen_wide_binary(expr->isIncrementOp() ? BO_Add : BO_Sub, value, value,
                                    WN_Ldid(MTYPE_M, 0, old, ty), one);
      append(WN_Stid(MTYPE_M, 0, next, ty, updated));
      append(WN_Istore(MTYPE_M, 0, ptr_ty, read_address(), WN_Ldid(MTYPE_M, 0, next, ty)));
      if (!retv) return Result::nwNode(block, 0);
      if (expr->isGLValue())
        return Result::nwNode(WGEN_CreateComma(Pointer_Mtype, block, read_address()), ptr_ty);
      WN *result = WN_Ldid(MTYPE_M, 0, expr->isPostfix() ? old : next, ty);
      return Result::nwNode(WGEN_CreateComma(MTYPE_M, block, result), ty);
    }
    int op = expr->isIncrementOp() ? BO_AddAssign : BO_SubAssign;
    if (WN *rmw = Gen_atomic_rmw(expr->getSubExpr(), NULL, op,
                                 expr->isPostfix(), retv))
      return Result::nwNode(rmw, _builder->TB().ConvertType(expr->getType()));
  }
  if (expr->getOpcode() == clang::UO_AddrOf) {
    Result r = ConvertExpr(expr->getSubExpr());
    if (r.IsDeref()) {
      // &(*p).b is the field's address, &*p is p's value
      if (r.FieldId())
        return Result::nwNode(r.GetLValue(),
          Make_Pointer_Type(_builder->TB().ConvertType(expr->getSubExpr()->getType())));
      r.ResetDeref();
      return r;
    }
    if (r.IsRef()) {
      // a reference: its node (a call returning a reference, a reference
      // member or capture) already is the object's address, with the field
      // id of a member; a symbol holds the address
      Is_True(TY_kind(r.Ty()) == KIND_POINTER, ("not ptr type"));
      WN *ret = r.GetLValue();
      TY_IDX pty = r.Ty();
      if (r.isNode() && r.FieldId())
        pty = Make_Pointer_Type(_builder->TB().ConvertType(expr->getSubExpr()->getType()));
      return Result::nwNode(ret, pty);
    }
    if (r.FieldId()) {
      Is_True(TY_kind(r.Ty()) == KIND_STRUCT ||
              (TY_kind(r.Ty()) == KIND_POINTER &&
               TY_kind(TY_pointed(r.Ty())) == KIND_STRUCT),
              ("not ptr or struct type"));
      TY_IDX ret_ty = r.isSym() ? Make_Pointer_Type(r.Ty()) : r.Ty();
      return Result::nwNode(r.GetLValue(), ret_ty);
    }
    r.SetAddrOf();
    return r;
  }
  else if (expr->getOpcode() == clang::UO_Deref) {
    Result r = ConvertExpr(expr->getSubExpr());
    TY_IDX ty = _builder->TB().ConvertType(expr->getSubExpr()->getType());
    if (r.IsRValue() && !expr->isRValue())
      r.ResetRValue();
    if (r.IsAddrOf()) {
      r.ResetAddrOf();
      return r;
    }
    if (r.FieldId() == 0)
      r.SetType(ty);
    r.SetDeref();
    return r;
  }

  WN *wn;
  TY_IDX dst_ty = _builder->TB().ConvertType(expr->getType());
  WN *wn_rt = NULL;
  if (expr->getOpcode() == UO_PostInc ||
      expr->getOpcode() == UO_PostDec ||
      expr->getOpcode() == UO_PreInc ||
      expr->getOpcode() == UO_PreDec) {
    Result r = ConvertExpr(expr->getSubExpr());
    r = r.ConvertToRValue(dst_ty);
    RV rv = load ? R_RVALUE : GetRV(expr, retv);
    Is_True(r.isNode(), ("invalid r"));
    WN *wn_sub = r.Node();
    // fix up for OPR_CSELECT: such as: --(i ? i : j)
    if (WN_operator(wn_sub) == OPR_CSELECT) {
      WN *kid = NULL;
      int i = 1;
      for (i; i < WN_kid_count(wn_sub); i++) {
        kid = WN_COPY_Tree(WN_kid(wn_sub, i));
        Result ret = ConvertPrePostIncDec(expr, kid, dst_ty, rv);
        if (ret.isNode())
          kid = ret.Node();
        else if (ret.isSym()) {
          ST_IDX st = ret.Sym();
          kid = WN_Ldid(TY_mtype(ST_type(st)), 0, ST_ptr(st), ST_type(st));
        }
        kid = Get_real_wn(kid, expr, dst_ty);
        WN_kid(wn_sub, i) = kid;
      }
      return Result::nwNode(wn_sub, dst_ty);
    } else {
      return ConvertPrePostIncDec(expr, wn_sub, dst_ty, rv);
    }
  }

  WN *wn_sub = ConvertToNode(expr->getSubExpr());
  const QualType operand_type = expr->getSubExpr()->getType();
  if (Is_wide_integer(operand_type) &&
      (expr->getOpcode() == UO_Minus || expr->getOpcode() == UO_Not)) {
    const TY_IDX ty = _builder->TB().ConvertType(operand_type);
    if (expr->getOpcode() == UO_Minus) {
      WN *zero = Gen_wide_constant(ty, llvm::APInt(128, 0));
      return Result::nwNode(Gen_wide_binary(BO_Sub, operand_type, operand_type,
                                           zero, wn_sub), ty);
    }
    WN *ones = Gen_wide_constant(ty, llvm::APInt::getAllOnesValue(128));
    return Result::nwNode(Gen_wide_binary(BO_Xor, operand_type, operand_type,
                                         wn_sub, ones), ty);
  }
  switch (expr->getOpcode()) {
    case clang::UO_Minus:
      wn_rt = WN_Unary(OPR_NEG, WN_rtype(wn_sub), wn_sub);
      break;
    case clang::UO_Not: {
      QualType sub_type = expr->getSubExpr()->getType();
      if (sub_type->isComplexType() || sub_type->isComplexIntegerType()) {
        TY_IDX sub_ty = _builder->TB().ConvertType(sub_type);
        TYPE_ID real_mtyp = Mtype_complex_to_real(TY_mtype(sub_ty));
        WN *real_wn = WN_Unary(OPR_FIRSTPART, real_mtyp, WN_COPY_Tree(wn_sub));
        WN *imag_wn = WN_Unary(OPR_SECONDPART, real_mtyp, WN_COPY_Tree(wn_sub));
        wn_rt = WN_Binary(OPR_PAIR, WN_rtype(wn_sub), real_wn,
                          WN_Unary(OPR_NEG, real_mtyp, imag_wn));
      } else {
        wn_rt = WN_Unary(OPR_BNOT, WN_rtype(wn_sub), wn_sub);
      }
       break;
    }
    case clang::UO_LNot:
      wn_rt = WN_EQ(MTYPE_I4, Handle_cond_wn(wn_sub),
                    WN_Intconst(MTYPE_I4, 0));
      break;
    case clang::UO_Plus:
      wn_rt = wn_sub;
      break;
    case clang::UO_Real:
    case clang::UO_Imag: {
      TYPE_ID mtype = TY_mtype(dst_ty);
      Is_True(MTYPE_float(mtype), ("invalid type"));
      Is_True(!expr->isGLValue() || WN_rtype(wn_sub) == Pointer_Mtype,
              ("invalid pointer mtype"));
      if (expr->getOpcode() == UO_Real)
        wn_rt = expr->isGLValue()
                  ? WN_Add(Pointer_Mtype, wn_sub, WN_Intconst(Pointer_Mtype, 0))
                  : WN_Unary(OPR_FIRSTPART, Widen_mtype(mtype), wn_sub);
      else
        wn_rt = expr->isGLValue()
                  ? WN_Add(Pointer_Mtype, wn_sub, WN_Intconst(Pointer_Mtype,
                                                              MTYPE_byte_size(mtype)))
                  : WN_Unary(OPR_SECONDPART, Widen_mtype(mtype), wn_sub);
      if (expr->isGLValue()) {
        TY_IDX pty = Make_Pointer_Type(dst_ty);
        Result r = Result::nwNode(wn_rt, pty);
        r.SetDeref();  // A temporary hack, how?
        return r;
      }
      break;
    }
    case clang::UO_Coawait:
      Is_True(false, ("unsupported UO_Coawait"));
    default:
      Is_True(false, ("Unsupported opcode for UnaryOperator"));
  }
  return Result::nwNode(wn_rt, dst_ty);
}

Result
WhirlExprBuilder::ConvertUserDefinedLiteral(const UserDefinedLiteral *expr, BOOL retv) {
  TRACE_FUNC();
  return ConvertCallExpr(cast<CallExpr>(expr), retv);
}

WN*
WhirlExprBuilder::ConvertToNode(const clang::Expr *expr, Result dest, BOOL retv) {
  Result r = ConvertExpr(expr, dest, retv);
  if (r.isNone()) {
    return NULL;
  }
  else if (!retv) {
    if (r.isNode()) {
      WN *node = r.Node();
      if (OPERATOR_is_expression(WN_operator(node)))
        node = WN_CreateEval(node);
      WN_Set_Linenum(node, GetSrcPos());
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), node);
    }
    return NULL;
  }
  else if (r.isSym() && expr->getType()->isMemberPointerType()) {
    if (expr->isGLValue())
      return r.GetLValue();;

    TY_IDX sub_ty = _builder->TB().ConvertType(expr->getType());
    const Expr *sub = expr->IgnoreParenCasts();
    const MemberPointerType *mpt =
        expr->getType()->getAs<MemberPointerType>();
    WN *init_blk = WhirlBlockUtil::nwBlock();
    Result ptr = Result::nwNone();
    if (!(mpt->isMemberFunctionPointer()) ||
        !(isa<UnaryOperator>(sub) &&
          cast<UnaryOperator>(sub)->getOpcode() == UO_AddrOf)) {
      ptr = ConvertExpr(sub);
    } else {
      ptr = ConvertCXXMFPToINITV(sub, sub_ty);
    }
    WhirlBlockUtil::popCurrentBlock();
    WN *ret = ptr.GetRValue();
    if (WN_first(init_blk))
      ret = WGEN_CreateComma(TY_mtype(sub_ty), init_blk, ret);
    return ret;
  }
  else if (expr->isGLValue()) {
    return r.GetLValue();
  }
  else if (expr->isRValue()) {
    return r.GetRValue();
  }
  else {
    return r.IsLValue() ? r.GetLValue() : r.GetRValue();
  }
}

// --------------------------------------------------------------------
// expand a VA_ARG_EXPR node for scalar type according to X86-64 ABI and
// return the WHIRL node that represents the address to be dereferenced;
// 'twice' is true is loading two consecutive parameters of the same type
// because they belong to a struct;
// currently, twice is TRUE only if isfloat is FALSE
// --------------------------------------------------------------------
static WN *
Gen_x8664_va_arg(WN *ap_wn, BOOL isfloat, TY_IDX ty_idx,
                 BOOL twice, SRCPOS spos) {

  // compare gp_offset with 48 or fp_offset with 176
  WN *wn0 = WN_Iload(MTYPE_I4, !isfloat ? 0 : 4, MTYPE_To_TY(MTYPE_I4),
                     WN_COPY_Tree(ap_wn));
  WN *wn1 = WN_Intconst(MTYPE_I4, (!isfloat ? 48 : 176) - (twice ? 8 : 0));
  WN *wn = WN_Relational(OPR_GE, MTYPE_I4, wn0, wn1);
  LABEL_IDX lab1;
  New_LABEL (CURRENT_SYMTAB, lab1);
  WN *lab1_wn = WN_CreateLabel((ST_IDX) 0, lab1, 0, NULL);
  wn = WN_CreateTruebr(lab1, wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  ST *arg_temp_st = Gen_Temp_Symbol(Make_Pointer_Type(ty_idx), ".va_arg");
  /* compute reg_save_area+gp_offset/fp_offset and store to arg_temp_st */
  wn0 = WN_Iload(MTYPE_I4, !isfloat ? 0 : 4, MTYPE_To_TY(MTYPE_I4),
                 WN_COPY_Tree(ap_wn));
  wn1 = WN_Iload(Pointer_Mtype, 16, MTYPE_To_TY(Pointer_Mtype),
                 WN_COPY_Tree(ap_wn));
  wn = WN_Binary(OPR_ADD, Pointer_Mtype, wn0, wn1);
  wn = WN_Stid(Pointer_Mtype, 0, arg_temp_st, Make_Pointer_Type(ty_idx), wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  /* increment gp_offset by 8 or fp_offset by 16 */
  wn0 = WN_Iload(MTYPE_I4, !isfloat ? 0 : 4, MTYPE_To_TY(MTYPE_I4),
                 WN_COPY_Tree(ap_wn));
  wn1 = WN_Intconst(MTYPE_I4, (!isfloat ? 8 : 16) * ((INT)twice+1));
  wn = WN_Binary(OPR_ADD, MTYPE_I4, wn0, wn1);
  wn = WN_Istore(MTYPE_I4, !isfloat ? 0 : 4,
                 Make_Pointer_Type(MTYPE_To_TY(MTYPE_I4)),
                 WN_COPY_Tree(ap_wn), wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  /* branch around next part */
  LABEL_IDX lab2;
  New_LABEL(CURRENT_SYMTAB, lab2);
  WN *lab2_wn = WN_CreateLabel ((ST_IDX) 0, lab2, 0, NULL);
  wn = WN_CreateGoto(lab2);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), lab1_wn);
  WN_Set_Linenum(lab1_wn, spos);

  /* store overflow_arg_area pointer to arg_temp_st */
  wn0 = WN_Iload(Pointer_Mtype, 8, Make_Pointer_Type(ty_idx),
                 WN_COPY_Tree(ap_wn));
  if (TY_align(ty_idx) == 16)
    wn0 = WN_Band(Pointer_Mtype,
                   WN_Add(Pointer_Mtype, wn0, WN_Intconst(Pointer_Mtype, 15)),
                   WN_Intconst(Pointer_Mtype, -16));
  wn = WN_Stid(Pointer_Mtype, 0, arg_temp_st, Make_Pointer_Type(ty_idx), wn0);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  /* Advance from the aligned position of this stack argument. */
  wn0 = WN_Ldid(Pointer_Mtype, 0, arg_temp_st, Make_Pointer_Type(ty_idx));
  wn1 = WN_Intconst(MTYPE_U8, twice ? 16 : 8);
  wn = WN_Binary(OPR_ADD, Pointer_Mtype, wn0, wn1);
  wn = WN_Istore(Pointer_Mtype, 8, Make_Pointer_Type(MTYPE_To_TY(Pointer_Mtype)),
                 WN_COPY_Tree(ap_wn), wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), lab2_wn);
  WN_Set_Linenum(lab1_wn, spos);

  return WN_Ldid(Pointer_Mtype, 0, arg_temp_st, Make_Pointer_Type(ty_idx));
}

// --------------------------------------------------------------------
// expand a VA_ARG_EXPR node for struct type being passed in 2 different classes
// of registers, according to X86-64 ABI and return the WHIRL node that
// represents the address to be dereferenced; this requires allocating a
// temporary for assembling the struct if passed in registers; isfloat0 is
// for the first 8-byte and isfloat1 is for the second 8-byte
// --------------------------------------------------------------------
static WN *
Gen_x8664_va_arg_2_mixed(WN *ap_wn, BOOL isfloat0, BOOL isfloat1,
                         TY_IDX ty_idx, SRCPOS spos)
{
  // compare gp_offset with 48
  WN *wn0 = WN_Iload(MTYPE_I4, 0, MTYPE_To_TY(MTYPE_I4), WN_COPY_Tree(ap_wn));
  WN *wn1 = WN_Intconst(MTYPE_I4, 48);
  WN *wn = WN_Relational(OPR_GE, MTYPE_I4, wn0, wn1);
  LABEL_IDX lab1;
  New_LABEL(CURRENT_SYMTAB, lab1);
  WN *lab1_wn = WN_CreateLabel((ST_IDX) 0, lab1, 0, NULL);
  wn = WN_CreateTruebr(lab1, wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  // compare fp_offset with 176
  wn0 = WN_Iload(MTYPE_I4, 4, MTYPE_To_TY(MTYPE_I4), WN_COPY_Tree(ap_wn));
  wn1 = WN_Intconst(MTYPE_I4, 176);
  wn = WN_Relational(OPR_GE, MTYPE_I4, wn0, wn1);
  wn = WN_CreateTruebr(lab1, wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  // allocate a temporary location to assemble the structure value
  ST *struct_temp_st = Gen_Temp_Symbol(ty_idx, ".va_arg_struct");

  // compute reg_save_area+gp_offset and store dereferenced value to
  // struct_temp_st
  wn0 = WN_Iload(MTYPE_I4, 0, MTYPE_To_TY(MTYPE_I4), WN_COPY_Tree(ap_wn));
  wn1 = WN_Iload(Pointer_Mtype, 16, MTYPE_To_TY(Pointer_Mtype),
                 WN_COPY_Tree(ap_wn));
  wn = WN_Binary(OPR_ADD, Pointer_Mtype, wn0, wn1);
  wn = WN_Iload(MTYPE_I8, 0, MTYPE_To_TY(MTYPE_I8), wn);
  wn = WN_Stid(MTYPE_I8, isfloat0 ? 8 : 0, struct_temp_st,
               MTYPE_To_TY(MTYPE_I8), wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  // compute reg_save_area+fp_offset and store dereferenced value to
  // struct_temp_st
  wn0 = WN_Iload(MTYPE_I4, 4, MTYPE_To_TY(MTYPE_I4), WN_COPY_Tree(ap_wn));
  wn1 = WN_Iload(Pointer_Mtype, 16, MTYPE_To_TY(Pointer_Mtype),
                 WN_COPY_Tree(ap_wn));
  wn = WN_Binary(OPR_ADD, Pointer_Mtype, wn0, wn1);
  wn = WN_Iload(MTYPE_F8, 0, MTYPE_To_TY(MTYPE_F8), wn);
  wn = WN_Stid(MTYPE_F8, isfloat0 ? 0 : 8, struct_temp_st,
               MTYPE_To_TY(MTYPE_F8), wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  // increment gp_offset by 8
  wn0 = WN_Iload(MTYPE_I4, 0, MTYPE_To_TY(MTYPE_I4), WN_COPY_Tree(ap_wn));
  wn1 = WN_Intconst(MTYPE_I4, 8);
  wn = WN_Binary(OPR_ADD, MTYPE_I4, wn0, wn1);
  wn = WN_Istore(MTYPE_I4, 0, Make_Pointer_Type(MTYPE_To_TY(MTYPE_I4)),
                 WN_COPY_Tree(ap_wn), wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  // increment fp_offset by 16
  wn0 = WN_Iload(MTYPE_I4, 4, MTYPE_To_TY(MTYPE_I4), WN_COPY_Tree(ap_wn));
  wn1 = WN_Intconst(MTYPE_I4, 16);
  wn = WN_Binary(OPR_ADD, MTYPE_I4, wn0, wn1);
  wn = WN_Istore(MTYPE_I4, 4, Make_Pointer_Type(MTYPE_To_TY(MTYPE_I4)),
                 WN_COPY_Tree(ap_wn), wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  // put the address of struct_temp_st in arg_temp_st
  ST *arg_temp_st = Gen_Temp_Symbol(Make_Pointer_Type(ty_idx), ".va_arg");

  wn = WN_Lda(Pointer_Mtype, 0, struct_temp_st, 0);
  Set_ST_addr_saved(struct_temp_st);
  wn = WN_Stid(Pointer_Mtype, 0, arg_temp_st, Make_Pointer_Type(ty_idx), wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  // branch around next part
  LABEL_IDX lab2;
  New_LABEL(CURRENT_SYMTAB, lab2);
  WN *lab2_wn = WN_CreateLabel((ST_IDX) 0, lab2, 0, NULL);
  wn = WN_CreateGoto(lab2);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), lab1_wn);
  WN_Set_Linenum(lab1_wn, spos);

  // store overflow_arg_area pointer to arg_temp_st
  wn0 = WN_Iload(Pointer_Mtype, 8, Make_Pointer_Type(ty_idx),
                 WN_COPY_Tree(ap_wn));
  wn = WN_Stid(Pointer_Mtype, 0, arg_temp_st, Make_Pointer_Type(ty_idx), wn0);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  // increment overflow_arg_area pointer by 16
  wn0 = WN_Iload(Pointer_Mtype, 8, MTYPE_To_TY(Pointer_Mtype),
                 WN_COPY_Tree(ap_wn));
  wn1 = WN_Intconst(MTYPE_U8, 16);
  wn = WN_Binary(OPR_ADD, Pointer_Mtype, wn0, wn1);
  wn = WN_Istore(Pointer_Mtype, 8,Make_Pointer_Type(MTYPE_To_TY(Pointer_Mtype)),
                 WN_COPY_Tree(ap_wn), wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), lab2_wn);
  WN_Set_Linenum(lab2_wn, spos);

  return WN_Ldid(Pointer_Mtype, 0, arg_temp_st, Make_Pointer_Type(ty_idx));
}

// expand a VA_ARG_EXPR node for struct type being passed in 2 float
// registers, according to X86-64 ABI and return the WHIRL node that
// represents the address to be dereferenced; this requires allocating a
// temporary for assembling the struct if passed in registers, because each
// float register is saved into 128 bit locations
static WN *
Gen_x8664_va_arg_2_float(WN *ap_wn, TY_IDX ty_idx, SRCPOS spos)
{
  LABEL_IDX lab1;
  New_LABEL(CURRENT_SYMTAB, lab1);
  WN *lab1_wn = WN_CreateLabel((ST_IDX) 0, lab1, 0, NULL);
  // compare fp_offset with 160 (176 - 16)
  WN *wn0 = WN_Iload(MTYPE_I4, 4, MTYPE_To_TY(MTYPE_I4), WN_COPY_Tree(ap_wn));
  WN *wn1 = WN_Intconst(MTYPE_I4, 160);
  WN *wn = WN_Relational(OPR_GE, MTYPE_I4, wn0, wn1);
  wn = WN_CreateTruebr(lab1, wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  // allocate a temporary location to assemble the structure value
  ST *struct_temp_st = Gen_Temp_Symbol(ty_idx, ".va_arg_struct");

  // compute reg_save_area+fp_offset and store 1st dereferenced value to
  // struct_temp_st
  wn0 = WN_Iload(MTYPE_I4, 4, MTYPE_To_TY(MTYPE_I4), WN_COPY_Tree(ap_wn));
  wn1 = WN_Iload(Pointer_Mtype, 16, MTYPE_To_TY(Pointer_Mtype),
                 WN_COPY_Tree(ap_wn));
  wn = WN_Binary(OPR_ADD, Pointer_Mtype, wn0, wn1);
  wn = WN_Iload(MTYPE_F8, 0, MTYPE_To_TY(MTYPE_F8), wn);
  wn = WN_Stid(MTYPE_F8, 0, struct_temp_st, MTYPE_To_TY(MTYPE_F8), wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  // compute reg_save_area+fp_offset and store 2nd dereferenced value to
  // struct_temp_st
  wn0 = WN_Iload(MTYPE_I4, 4, MTYPE_To_TY(MTYPE_I4), WN_COPY_Tree(ap_wn));
  wn1 = WN_Iload(Pointer_Mtype, 16, MTYPE_To_TY(Pointer_Mtype),
                 WN_COPY_Tree(ap_wn));
  wn = WN_Binary(OPR_ADD, Pointer_Mtype, wn0, wn1);
  wn = WN_Iload(MTYPE_F8, 16, MTYPE_To_TY(MTYPE_F8), wn);
  wn = WN_Stid(MTYPE_F8, 8, struct_temp_st, MTYPE_To_TY(MTYPE_F8), wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  // increment fp_offset by 32
  wn0 = WN_Iload(MTYPE_I4, 4, MTYPE_To_TY(MTYPE_I4), WN_COPY_Tree(ap_wn));
  wn1 = WN_Intconst(MTYPE_I4, 32);
  wn = WN_Binary(OPR_ADD, MTYPE_I4, wn0, wn1);
  wn = WN_Istore(MTYPE_I4, 4, Make_Pointer_Type(MTYPE_To_TY(MTYPE_I4)),
                 WN_COPY_Tree(ap_wn), wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  // put the address of struct_temp_st in arg_temp_st
  ST *arg_temp_st = Gen_Temp_Symbol(Make_Pointer_Type(ty_idx), ".va_arg");

  wn = WN_Lda(Pointer_Mtype, 0, struct_temp_st, 0);
  Set_ST_addr_saved(struct_temp_st);
  wn = WN_Stid(Pointer_Mtype, 0, arg_temp_st, Make_Pointer_Type(ty_idx), wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  // branch around next part
  LABEL_IDX lab2;
  New_LABEL(CURRENT_SYMTAB, lab2);
  WN *lab2_wn = WN_CreateLabel((ST_IDX) 0, lab2, 0, NULL);
  wn = WN_CreateGoto(lab2);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), lab1_wn);
  WN_Set_Linenum(lab1_wn, spos);

  // store overflow_arg_area pointer to arg_temp_st
  wn0 = WN_Iload(Pointer_Mtype, 8, Make_Pointer_Type(ty_idx),
                 WN_COPY_Tree(ap_wn));
  wn = WN_Stid(Pointer_Mtype, 0, arg_temp_st, Make_Pointer_Type(ty_idx), wn0);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  // increment overflow_arg_area pointer by 16
  wn0 = WN_Iload(Pointer_Mtype, 8, MTYPE_To_TY(Pointer_Mtype),
                 WN_COPY_Tree(ap_wn));
  wn1 = WN_Intconst(MTYPE_U8, 16);
  wn = WN_Binary(OPR_ADD, Pointer_Mtype, wn0, wn1);
  wn = WN_Istore(Pointer_Mtype, 8,Make_Pointer_Type(MTYPE_To_TY(Pointer_Mtype)),
                 WN_COPY_Tree(ap_wn), wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), lab2_wn);
  WN_Set_Linenum(lab2_wn, spos);

  return WN_Ldid(Pointer_Mtype, 0, arg_temp_st, Make_Pointer_Type(ty_idx));
}

Result
WhirlExprBuilder::ConvertVAArgExpr(const VAArgExpr *expr) {
  TRACE_FUNC();
  QualType type = expr->getType();
  WN *ap_wn, *wn, *wn0, *wn1;

  if (type->isVariablyModifiedType())
    Is_True(false, ("unsupported ConvertVAArgExpr"));

  SRCPOS spos = SetSrcPos(getLocation(expr));
  ap_wn = ConvertToNode(expr->getSubExpr());

  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  //TODO: Fix_TY_mtype here?
  TYPE_ID mtype = TY_mtype(ty_idx);
#ifdef TARG_X8664
  if (mtype != MTYPE_FQ && mtype != MTYPE_M &&
      !MTYPE_is_complex(mtype)) {
    wn = Gen_x8664_va_arg(ap_wn, MTYPE_float(mtype), ty_idx, FALSE, spos);
    wn = WN_CreateIload(OPR_ILOAD, Widen_mtype(mtype), mtype, 0,
                        ty_idx, Make_Pointer_Type(ty_idx), wn);
  }
  else if (MTYPE_is_complex(mtype)) {
    Is_True((mtype == MTYPE_C4 || mtype == MTYPE_C8 ||
             mtype == MTYPE_CQ || mtype == MTYPE_C16 ||
             mtype == MTYPE_CQ),
             ("unexpected complex type"));
    wn = Gen_x8664_va_arg(ap_wn, MTYPE_float(mtype), ty_idx, FALSE, spos);
    wn = WN_CreateIload(OPR_ILOAD, mtype, mtype, 0, ty_idx,
                        Make_Pointer_Type(ty_idx), wn);
  }
  else {
    enum X86_64_PARM_CLASS classes[MAX_CLASSES];
    INT n = Classify_Aggregate(ty_idx, classes);
    // handle X87 X87UP and COMPLEX_X87 cases
    if (n != 0 && (classes[0] == X86_64_X87_CLASS ||
                   classes[0] == X86_64_X87UP_CLASS)) {
       // (Path64's Classify_Aggregate has no COMPLEX_X87 class)
       // x87, x87up and complex_x87 are passed in memory
       n = 0;
    }
    if (n == 0) {
      // can only pass in memory
      // increment overflow_arg_area pointer by 8
      INT delta = ((TY_size(ty_idx) + 7) / 8) * 8;
      wn0 = WN_Iload(Pointer_Mtype, 8, MTYPE_To_TY(Pointer_Mtype),
                     WN_COPY_Tree(ap_wn));
      wn1 = WN_Intconst(MTYPE_U8, delta);
      wn = WN_Binary(OPR_ADD, Pointer_Mtype, wn0, wn1);
      wn = WN_Istore(Pointer_Mtype, 8,
                     Make_Pointer_Type(MTYPE_To_TY(Pointer_Mtype)),
                     WN_COPY_Tree(ap_wn), wn);
      WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
      WN_Set_Linenum(wn, spos);

      // load pointer to overflow_arg_area
      wn = WN_Iload(Pointer_Mtype, 8, MTYPE_To_TY(Pointer_Mtype),
                    WN_COPY_Tree(ap_wn));
      // adjust with the amount just incremented
      wn1 = WN_Intconst(MTYPE_I8, -delta);
      wn = WN_Binary(OPR_ADD, Pointer_Mtype, WN_COPY_Tree(wn0), wn1);
    }
    else if (n == 1) {
      wn = Gen_x8664_va_arg(ap_wn, classes[0] == X86_64_SSE_CLASS,
                            ty_idx, FALSE, spos);
    }
    else if (n > 1) {
      // must be == 2
      if (classes[0] == classes[1]) {
        if (classes[0] == X86_64_INTEGER_CLASS)
          wn = Gen_x8664_va_arg(ap_wn, classes[0] == X86_64_SSE_CLASS,
                                ty_idx, TRUE/*twice*/, spos);
        else
          wn = Gen_x8664_va_arg_2_float(ap_wn, ty_idx, spos);
      }
      else {
        wn = Gen_x8664_va_arg_2_mixed(ap_wn,
                                      classes[0] == X86_64_SSE_CLASS,
                                      classes[1] == X86_64_SSE_CLASS,
                                      ty_idx, spos);
      }
    }

    if( mtype == MTYPE_FQ )
      wn = WN_CreateIload(OPR_ILOAD, Widen_mtype (mtype), mtype, 0,
                          ty_idx, Make_Pointer_Type(ty_idx), wn);
    else
      wn = WN_CreateIload(OPR_ILOAD, MTYPE_M, MTYPE_M, 0, ty_idx,
                          Make_Pointer_Type(ty_idx), wn);
  }
  return Result::nwNode(wn, ty_idx);
#else
  Is_True(false, ("TODO: not supported varg for non-x86 yet"));
  return Result::nwNone();
#endif
}

// 32-bit targets: a va_list is a pointer to the next argument on the stack, and
// clang passes it to va_arg, va_start and va_copy as an lvalue. Load it.
// Leaves in ap_addr an address to store it back to, and evaluates EXPR once.
WN *
WhirlExprBuilder::Load_va_list_32bit(const Expr *expr, WN *&ap_addr) {
  const TY_IDX ap_ty = _builder->TB().ConvertType(expr->getType());
  if (!expr->isGLValue()) {
    ap_addr = NULL;
    return ConvertToNode(expr);
  }
  ap_addr = ConvertExpr(expr).GetLValue();
  if (WN_operator(ap_addr) == OPR_LDA)
    return WN_Ldid(Pointer_Mtype, WN_offset(ap_addr), WN_st(ap_addr), ap_ty);
  const TY_IDX addr_ty = Make_Pointer_Type(ap_ty);
  ST *temp = Gen_Temp_Symbol(addr_ty, ".va_list");
  WN *wn = WN_Stid(Pointer_Mtype, 0, temp, addr_ty, ap_addr);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, GetSrcPos());
  ap_addr = WN_Ldid(Pointer_Mtype, 0, temp, addr_ty);
  return WN_Iload(Pointer_Mtype, 0, ap_ty, WN_COPY_Tree(ap_addr));
}

WN *
WhirlExprBuilder::Store_va_list_32bit(WN *ap_addr, TY_IDX ap_ty, WN *value) {
  if (WN_operator(ap_addr) == OPR_LDA)
    return WN_Stid(Pointer_Mtype, WN_offset(ap_addr), WN_st(ap_addr), ap_ty,
                   value);
  return WN_Istore(Pointer_Mtype, 0, Make_Pointer_Type(ap_ty), value, ap_addr);
}

Result
WhirlExprBuilder::ConvertVAArgExpr32Bit(const VAArgExpr *expr) {
  SRCPOS spos = SetSrcPos(getLocation(expr));
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  TYPE_ID mtype = TY_mtype(ty_idx);
  INT64 rounded_size = ((TY_size(ty_idx) + 3) / 4) * 4;

  const Expr *ap = expr->getSubExpr();
  const TY_IDX ap_ty = _builder->TB().ConvertType(ap->getType());
  WN *ap_addr;
  WN *wn = Load_va_list_32bit(ap, ap_addr);
  Is_True(ap_addr != NULL, ("va_arg: va_list is not an lvalue"));

  // SSE vectors are aligned in the argument list.
  if (MTYPE_is_vector(mtype) && TY_size(ty_idx) == 16)
    wn = WN_Band(Pointer_Mtype,
                 WN_Add(Pointer_Mtype, wn, WN_Intconst(Pointer_Mtype, 15)),
                 WN_Intconst(Pointer_Mtype, -16));

  // Keep the address of this argument: another va_arg in the same expression
  // changes the va_list before this value is loaded.
  const TY_IDX pty = Make_Pointer_Type(ty_idx);
  ST *arg_st = Gen_Temp_Symbol(pty, ".va_arg");
  wn = WN_Stid(Pointer_Mtype, 0, arg_st, pty, wn);
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  wn = Store_va_list_32bit(ap_addr, ap_ty,
         WN_Add(Pointer_Mtype, WN_Ldid(Pointer_Mtype, 0, arg_st, pty),
                WN_Intconst(Pointer_Mtype, rounded_size)));
  WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  WN_Set_Linenum(wn, spos);

  wn = WN_CreateIload(OPR_ILOAD, Widen_mtype(mtype), mtype, 0, ty_idx, pty,
                      WN_Ldid(Pointer_Mtype, 0, arg_st, pty));
  return Result::nwNode(wn, ty_idx);
}

Result
WhirlExprBuilder::ConvertCXXThisExpr(const CXXThisExpr *expr) {
  TRACE_FUNC();
  // convert ty
  ST_IDX st_idx = _builder->Scope().Get_this();
  Is_True(st_idx != (ST_IDX)0, ("symbol must have created"));
  TY_IDX ty_idx = ST_type(st_idx);
  Is_True(TY_kind(ty_idx) == KIND_POINTER && TY_kind(TY_pointed(ty_idx)) == KIND_STRUCT,
          ("invalid ty for CXXThisExpr"));
  // get this for current CXXMethodDecl
  
  if (_builder->LambdaHelper().IsInLambdaBody()) {
    // handled captured this in lambda
    const CXXMethodDecl *method = dyn_cast<CXXMethodDecl>(_builder->Scope().CurrentDecl());
    Is_True(method != NULL, ("not a CXXMethodDecl"));
    const CXXRecordDecl *record = method->getParent();
    Is_True(record != NULL, ("not find the CXXRecordDecl"));
    // get FieldDecl for captured "this" field
    const FieldDecl *field = _builder->LambdaHelper().GetCapFld(record);
    Is_True(field != NULL, ("this not captured in lambda"));
    UINT32 fld_id = field->getFieldIndex() + 1;
    TY_IDX record_ty = _builder->TB().ConvertType(expr->getType());
    Is_True(TY_kind(record_ty) == KIND_POINTER && TY_kind(TY_pointed(record_ty)) == KIND_STRUCT,
            ("invalid ty for CXXRecordDecl"));
    UINT32 cur_fld_id = 0;
    UINT64 ofst = 0;
    FLD_HANDLE fh = get_fld_and_offset(ty_idx, fld_id, cur_fld_id, ofst);
    Is_True(!fh.Is_Null(), ("not find the field"));
    WN *load_addr = WN_Ldid(Pointer_Mtype, 0, st_idx, ty_idx);
    WN *ret = WN_Iload(Pointer_Mtype, ofst, TY_pointed(ty_idx), load_addr, fld_id);
    return Result::nwNode(ret, record_ty);
  }
  else {
    // handle really this
    WN *ret = WN_Ldid(TY_mtype(ty_idx), 0, ST_ptr(st_idx), ty_idx, 0);
    return Result::nwNode(ret, ty_idx);
  }
}

Result
WhirlExprBuilder::ConvertImplicitValueInitExpr(const ImplicitValueInitExpr *expr, Result dest) {
  TRACE_FUNC();
  Is_True(!dest.isNone(), ("no dest for implicit value init"));
  QualType type = expr->getType();
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  WN *wn = NULL;

  UINT value = 0;
  if (type->getAs<PointerType>()) {
    value = _builder->Context()->getTargetNullPointerValue(type);
  }

  if (const ConstantArrayType *cat =
      _builder->Context()->getAsConstantArrayType(type)) {
    SRCPOS srcpos = SetSrcPos(getLocation(expr));
    unsigned num_element = cat->getSize().getZExtValue();
    WN *num_wn = WN_Intconst(num_element > INT_MAX ? MTYPE_I8
                                                   : MTYPE_I4,
                             num_element);
    TY_IDX ty_ele = TY_etype(ty_idx);
    TY_IDX ty_ptr = Make_Pointer_Type(ty_ele);
    WN *targ_wn = dest.GetLValue();
    WN *st_wn = WGEN_StidTemp(ty_ptr, targ_wn, ".init.iter");
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
    WN_Set_Linenum(st_wn, srcpos);

    WN *ld_wn = WN_Ldid(Pointer_Mtype, WN_offset(st_wn), WN_st(st_wn), ty_ptr);
    WN *istr_wn = WN_Istore(TY_mtype(ty_ele), 0, ty_ptr, ld_wn, Gen_null_const(ty_ele));
    WN *parm[1] = { st_wn };
    wn = ConvertConstantArray(ty_ele, num_wn, istr_wn, parm, 1);
    Is_True(wn && WN_operator(wn) == OPR_BLOCK, ("bad wn"));
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
    return Result::nwNone();
  }
  else {
    wn = Gen_null_const(ty_idx);
  }
  return Result::nwNode(wn, ty_idx);
}

Result
WhirlExprBuilder::ConvertCharacterLiteral(const CharacterLiteral *expr) {
  TRACE_FUNC();
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  return Result::nwIntConst(expr->getValue(), ty_idx);
}

// Return the size or alignment of the type of argument of the sizeof expression as an integer.
Result
WhirlExprBuilder::ConvertUnaryExprOrTypeTraitExpr(const UnaryExprOrTypeTraitExpr *expr) {
  TRACE_FUNC();
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  if (expr->getKind() == UETT_SizeOf) {
    QualType type_to_size = expr->getTypeOfArgument();
    // Path64: every variably modified array type, from the saved bounds
    // (upstream re-evaluated the size expression and handled only the
    // outermost dimension)
    if (type_to_size->isVariablyModifiedType() && type_to_size->isArrayType()) {
      WN *size = _builder->Emit_vla_size(type_to_size);
      if (WN_rtype(size) != TY_mtype(ty_idx))
        size = WN_Cvt(WN_rtype(size), TY_mtype(ty_idx), size);
      return Result::nwNode(size, ty_idx);
    }
  } else if (expr->getKind() == UETT_OpenMPRequiredSimdAlign) {
    Is_True(false, ("unsupported UETT_OpenMPRequiredSimdAlign for UnaryExprOrTypeTraitExpr"));
  }

  // The result must be constant, use the constant folding logic
  llvm::APSInt value = expr->EvaluateKnownConstInt(*(_builder->Context()));
  WN *wn = WN_Intconst(TY_mtype(ty_idx), value.getZExtValue());
  return Result::nwNode(wn, ty_idx);
}

Result
WhirlExprBuilder::ConvertCXXBoolLiteralExpr(const CXXBoolLiteralExpr *expr) {
  TRACE_FUNC();
  return Result::nwIntConst(expr->getValue(), MTYPE_To_TY(MTYPE_I4));
}

Result
WhirlExprBuilder::ConvertImaginaryLiteral(const ImaginaryLiteral *expr) {
  TRACE_FUNC();
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  Result elem = ConvertExpr(expr->getSubExpr());

  TCON_IDX tcon = Convert_imaginary_to_tcon(expr, elem, ty_idx);
  return Result::nwTcon(tcon, ty_idx);
}

Result
WhirlExprBuilder::ConvertOffsetOfExpr(const OffsetOfExpr *expr) {
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  // fold the offsetof to a constant
  llvm::APSInt value;
  if (evaluateAsInt(expr, value, _builder->Context())) {
    return Result::nwIntConst(value.getZExtValue(), ty_idx);
  }

  // Loop over the components of the offsetof to compute the value
  unsigned n = expr->getNumComponents();
  QualType current_type = expr->getTypeSourceInfo()->getType();
  for (unsigned i = 0; i != n; ++i) {
    OffsetOfNode offset_node = expr->getComponent(i);
    switch (offset_node.getKind()) {
      case OffsetOfNode::Array: {
        break;
      }
      case OffsetOfNode::Field: {
        break;
      }
      case OffsetOfNode::Identifier:
        Is_True(false, ("dependent __builtin_offsetof"));
      case OffsetOfNode::Base: {
        if (offset_node.getBase()->isVirtual()) {
          Is_True(false, ("unsupported: virtual base in offsetof"));
          continue;
        }
        RecordDecl *record = current_type->getAs<RecordType>()->getDecl();
        const ASTRecordLayout &record_layout = _builder->Context()->getASTRecordLayout(record);

        // Save the element type.
        current_type = offset_node.getBase()->getType();

        // Compute the offset to the base.
        const RecordType *base_rt = current_type->getAs<RecordType>();
        CXXRecordDecl *base_rd = cast<CXXRecordDecl>(base_rt->getDecl());
        CharUnits offset_int = record_layout.getBaseClassOffset(base_rd);
        INT64 ofst_value = offset_int.getQuantity();
        TYPE_ID ofst_mty = (ofst_value >> 32) ? MTYPE_I8 : MTYPE_I4;
        Result offset = Result::nwIntConst(offset_int.getQuantity(), MTYPE_To_TY(ofst_mty));
        break;
      }
      default:
         Is_True(false, ("unsupported"));
    }

  }
  return Result::nwNone();
}


Result
WhirlExprBuilder::ConvertSizeOfPackExpr(const SizeOfPackExpr *expr) {
  TRACE_FUNC();
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  WN *ret = WN_Intconst(TY_mtype(ty_idx), expr->getPackLength());
  return Result::nwNode(ret, ty_idx);
}

Result
WhirlExprBuilder::ConvertCXXScalarValueInitExpr(const CXXScalarValueInitExpr *expr) {
  TRACE_FUNC();
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  WN *ret = Gen_null_const(ty_idx);
  return Result::nwNode(ret, ty_idx);
}

Result
WhirlExprBuilder::ConvertCXXNoexceptExpr(const CXXNoexceptExpr *expr) {
  TRACE_FUNC();
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  return Result::nwNode(WN_Intconst(Mtype_comparison(TY_mtype(ty_idx)),
                                    expr->getValue()),
                        ty_idx);
}

Result
WhirlExprBuilder::ConvertCXXNullPtrLiteralExpr(const CXXNullPtrLiteralExpr *expr) {
  TRACE_FUNC();
  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  return Result::nwNode(WN_Intconst(TY_mtype(ty_idx), 0), ty_idx);
}

Result
WhirlExprBuilder::ConvertAddrLabelExpr(const AddrLabelExpr *expr) {
  TRACE_FUNC();
  // get label idx
  LABEL_IDX label_idx = _builder->Get_label_idx(expr->getLabel());
  WN *wn = WN_LdaLabel(Pointer_Mtype, label_idx);
  Set_LABEL_addr_saved(label_idx);

  // we should not prevent inlining of function explicitly marked
  // static inline just because a label therein had its address taken.
  if (ST_export(Get_Current_PU_ST()) != EXPORT_LOCAL)
    Set_PU_no_inline(Get_Current_PU());

  TY_IDX ty_idx = _builder->TB().ConvertType(expr->getType());
  return Result::nwNode(wn, ty_idx);
}

Result
WhirlExprBuilder::ConvertExpr(const Expr *expr, Result dest, BOOL retv) {
  TRACE_FUNC();
  Result r = Result::nwNone();
  switch (expr->getStmtClass()) {
    case Expr::ArrayInitLoopExprClass:
      r = ConvertArrayInitLoopExpr(cast<ArrayInitLoopExpr>(expr), dest);
      break;
    case Expr::ArraySubscriptExprClass:
      r = ConvertArraySubscriptExpr(cast<ArraySubscriptExpr>(expr));
      break;
    case Expr::BinaryConditionalOperatorClass:
      r = ConvertBinaryConditionalOperator(cast<BinaryConditionalOperator>(expr));
      break;
    case Expr::BinaryOperatorClass: {
      const BinaryOperator *bo = cast<BinaryOperator>(expr);
      if (bo->getOpcode() == clang::BO_Comma && bo->isRValue() &&
          bo->getType()->isRecordType()) {
        // a class prvalue: the left operand is discarded, the right one is
        // built in the destination (or its own temporary), not copied
        WN *lhs = ConvertToNode(bo->getLHS(), Result::nwNone(), FALSE);
        if (lhs) {
          if (WN_operator(lhs) == OPR_COMMA)
            lhs = WN_kid0(lhs);
          else if (OPERATOR_is_expression(WN_operator(lhs))) {
            lhs = WN_CreateEval(lhs);
            WN_Set_Linenum(lhs, GetSrcPos());
          }
          WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), lhs);
        }
        r = ConvertExpr(bo->getRHS(), dest, retv);
        break;
      }
      r = ConvertBinaryOperator(bo, retv);
      break;
    }
    case Expr::CallExprClass:
      r = ConvertCallExpr(cast<CallExpr>(expr), retv, dest);
      break;
    case Expr::CharacterLiteralClass:
      r = ConvertCharacterLiteral(cast<CharacterLiteral>(expr));
      break;
    case Expr::ChooseExprClass:
      r = ConvertChooseExpr(cast<ChooseExpr>(expr));
      break;
    case Expr::ConvertVectorExprClass:
      r = ConvertConvertVectorExpr(cast<ConvertVectorExpr>(expr));
      break;
    case Expr::CompoundAssignOperatorClass:
      r = ConvertCompoundAssignOperator(cast<CompoundAssignOperator>(expr), retv);
      break;
    case Expr::CompoundLiteralExprClass:
      r = ConvertCompoundLiteralExpr(cast<CompoundLiteralExpr>(expr), dest);
      break;
    case Expr::ConditionalOperatorClass:
      r = ConvertConditionalOperator(cast<ConditionalOperator>(expr), dest, retv);
      break;
    case Expr::CStyleCastExprClass:
      r = ConvertCStyleCastExpr(cast<CStyleCastExpr>(expr), dest);
      break;
    case Expr::CXXBindTemporaryExprClass:
      r = ConvertCXXBindTemporaryExpr(cast<CXXBindTemporaryExpr>(expr), dest);
      break;
    case Expr::CXXNewExprClass:
      r = ConvertCXXNewExpr(cast<CXXNewExpr>(expr));
      break;
    case Expr::CXXConstCastExprClass:
      r = ConvertCXXConstCastExpr(cast<CXXConstCastExpr>(expr));
      break;
    case Expr::CXXConstructExprClass:
      r = ConvertCXXConstructExpr(cast<CXXConstructExpr>(expr),
                                  dest, CXXCtorType::Ctor_Complete);
      break;
    case Expr::CXXDeleteExprClass:
      r = ConvertCXXDeleteExpr(cast<CXXDeleteExpr>(expr));
      break;
    case Expr::CXXDefaultArgExprClass:
      r = ConvertCXXDefaultArgExpr(cast<CXXDefaultArgExpr>(expr));
      break;
    case Expr::CXXDefaultInitExprClass:
      r = ConvertCXXDefaultInitExpr(cast<CXXDefaultInitExpr>(expr), dest);
      break;
    case Expr::CXXDynamicCastExprClass:
      r = ConvertCXXDynamicCastExpr(cast<CXXDynamicCastExpr>(expr));
      break;
    case Expr::CXXFunctionalCastExprClass:
      r = ConvertCXXFunctionalCastExpr(cast<CXXFunctionalCastExpr>(expr), dest);
      break;
    case Expr::CXXMemberCallExprClass:
      r = ConvertCXXMemberCallExpr(cast<CXXMemberCallExpr>(expr), retv, dest);
      break;
    case Expr::CXXOperatorCallExprClass:
      r = ConvertCXXOperatorCallExpr(cast<CXXOperatorCallExpr>(expr), retv, dest);
      break;
    case Expr::CXXReinterpretCastExprClass:
      r = ConvertCXXReinterpretCastExpr(cast<CXXReinterpretCastExpr>(expr));
      break;
    case Expr::CXXStaticCastExprClass:
      r = ConvertCXXStaticCastExpr(cast<CXXStaticCastExpr>(expr));
      break;
    case Expr::CXXStdInitializerListExprClass:
      r = ConvertCXXStdInitializerListExpr(cast<CXXStdInitializerListExpr>(expr), dest);
      break;
    case Expr::CXXThisExprClass:
      r = ConvertCXXThisExpr(cast<CXXThisExpr>(expr));
      break;
    case Expr::CXXTemporaryObjectExprClass:
      r = ConvertCXXTemporaryObjectExpr(cast<CXXTemporaryObjectExpr>(expr), dest);
      break;
    case Expr::CXXThrowExprClass:
      r = ConvertCXXThrowExpr(cast<CXXThrowExpr>(expr));
      break;
    case Expr::CXXTypeidExprClass:
      r = ConvertCXXTypeidExpr(cast<CXXTypeidExpr>(expr));
      break;
    case Expr::CXXUuidofExprClass:
      r = ConvertCXXUuidofExpr(cast<CXXUuidofExpr>(expr));
      break;
    case Expr::DeclRefExprClass:
      r = ConvertDeclRefExpr(cast<DeclRefExpr>(expr));
      break;
    case Expr::ExprWithCleanupsClass:
      r = ConvertExprWithCleanups(cast<ExprWithCleanups>(expr), dest);
      break;
    case Expr::ExtVectorElementExprClass:
      r = ConvertExtVectorElementExpr(cast<ExtVectorElementExpr>(expr));
      break;
    case Expr::FloatingLiteralClass:
      r = ConvertFloatingLiteral(cast<FloatingLiteral>(expr));
      break;
    case Expr::GenericSelectionExprClass:
      r = ConvertGenericSelectionExpr(cast<GenericSelectionExpr>(expr));
      break;
    case Expr::GNUNullExprClass:
      r = ConvertGNUNullExpr(cast<GNUNullExpr>(expr));
      break;
    case Expr::ImplicitCastExprClass:
      r = ConvertImplicitCastExpr(cast<ImplicitCastExpr>(expr), dest);
      break;
    case Expr::ImplicitValueInitExprClass:
      r = ConvertImplicitValueInitExpr(cast<ImplicitValueInitExpr>(expr), dest);
      break;
    case Expr::InitListExprClass:
      r = ConvertInitListExpr(cast<InitListExpr>(expr), dest);
      break;
    case Expr::IntegerLiteralClass:
      r = ConvertIntegerLiteral(cast<IntegerLiteral>(expr));
      break;
    case Expr::LambdaExprClass:
      r = ConvertLambdaExpr(cast<LambdaExpr>(expr), dest);
      break;
    case Expr::MaterializeTemporaryExprClass:
      r = ConvertMaterializeTemporaryExpr(cast<MaterializeTemporaryExpr>(expr), dest);
      break;
    case Expr::MemberExprClass:
      r = ConvertMemberExpr(cast<MemberExpr>(expr), retv);
      break;
#ifdef C2W_ENABLE_OBJC
    case Expr::ObjCBridgedCastExprClass:
        r = ConvertObjCBridgedCastExpr(cast<ObjCBridgedCastExpr>(expr));
        break;
    case Expr::ObjCEncodeExprClass:
        r = ConvertObjCEncodeExpr(cast<ObjCEncodeExpr>(expr));
        break;
    case Expr::ObjCIsaExprClass:
        r = ConvertObjCIsaExpr(cast<ObjCIsaExpr>(expr));
        break;
    case Expr::ObjCIvarRefExprClass:
        r = ConvertObjCIvarRefExpr(cast<ObjCIvarRefExpr>(expr));
        break;
    case Expr::ObjCMessageExprClass:
        r = ConvertObjCMessageExpr(cast<ObjCMessageExpr>(expr));
        break;
    case Expr::ObjCPropertyRefExprClass:
        r = ConvertObjCPropertyRefExpr(cast<ObjCPropertyRefExpr>(expr));
        break;
    case Expr::ObjCSelectorExprClass:
        r = ConvertObjCSelectorExpr(cast<ObjCSelectorExpr>(expr));
        break;
#endif
    case Expr::OpaqueValueExprClass:
      r = ConvertOpaqueValueExpr(cast<OpaqueValueExpr>(expr));
      break;
    case Expr::ParenExprClass:
      r = ConvertParenExpr(cast<ParenExpr>(expr), dest, retv);
      break;
#if LLVM_VERSION_MAJOR == 11
    case Expr::ConstantExprClass:
      r = ConvertConstantExpr(cast<ConstantExpr>(expr), dest, retv);
      break;
#endif
    case Expr::PredefinedExprClass:
      r = ConvertPredefinedExpr(cast<PredefinedExpr>(expr));
      break;
    case Expr::CXXPseudoDestructorExprClass:
      // Scalar destruction has no call, but its object expression still
      // has side effects (for example buffer[--count].~value_type()).
      ConvertToNode(cast<CXXPseudoDestructorExpr>(expr)->getBase(),
                    Result::nwNone(), FALSE);
      break;
    case Expr::PseudoObjectExprClass:
      r = ConvertPseudoObjectExpr(cast<PseudoObjectExpr>(expr));
      break;
    case Expr::ShuffleVectorExprClass:
      r = ConvertShuffleVectorExpr(cast<ShuffleVectorExpr>(expr));
      break;
    case Expr::StmtExprClass:
      r = ConvertStmtExpr(cast<StmtExpr>(expr));
      break;
    case Expr::StringLiteralClass:
      r = ConvertStringLiteral(cast<StringLiteral>(expr));
      break;
    case Expr::SubstNonTypeTemplateParmExprClass:
      r = ConvertSubstNonTypeTemplateParmExpr(cast<SubstNonTypeTemplateParmExpr>(expr));
      break;
    case Expr::TypeTraitExprClass:
      r = ConvertTypeTraitExpr(cast<TypeTraitExpr>(expr));
      break;
    case Expr::UnaryOperatorClass:
      r = ConvertUnaryOperator(cast<UnaryOperator>(expr), retv);
      break;
    case Expr::UserDefinedLiteralClass:
      r = ConvertUserDefinedLiteral(cast<UserDefinedLiteral>(expr), retv);
      break;
    case Expr::VAArgExprClass:
      r = TARGET_64BIT ? ConvertVAArgExpr(cast<VAArgExpr>(expr))
                       : ConvertVAArgExpr32Bit(cast<VAArgExpr>(expr));
      break;
    case Expr::UnaryExprOrTypeTraitExprClass:
      r = ConvertUnaryExprOrTypeTraitExpr(cast<UnaryExprOrTypeTraitExpr>(expr));
      break;
    case Expr::CXXBoolLiteralExprClass:
      r = ConvertCXXBoolLiteralExpr(cast<CXXBoolLiteralExpr>(expr));
      break;
    case Expr::ImaginaryLiteralClass:
      r = ConvertImaginaryLiteral(cast<ImaginaryLiteral>(expr));
      break;
    case Expr::OffsetOfExprClass:
      r = ConvertOffsetOfExpr(cast<OffsetOfExpr>(expr));
      break;
    case Expr::AtomicExprClass:
      r = ConvertAtomicExpr(cast<AtomicExpr>(expr), retv);
      break;
    case Expr::SizeOfPackExprClass:
      r = ConvertSizeOfPackExpr(cast<SizeOfPackExpr>(expr));
      break;
    case Expr::CXXScalarValueInitExprClass:
      r = ConvertCXXScalarValueInitExpr(cast<CXXScalarValueInitExpr>(expr));
      break;
    case Expr::CXXNoexceptExprClass:
      r = ConvertCXXNoexceptExpr(cast<CXXNoexceptExpr>(expr));
      break;
    case Expr::CXXNullPtrLiteralExprClass:
      r = ConvertCXXNullPtrLiteralExpr(cast<CXXNullPtrLiteralExpr>(expr));
      break;
    case Expr::AddrLabelExprClass:
      r = ConvertAddrLabelExpr(cast<AddrLabelExpr>(expr));
      break;
    default:
      Is_True(false,
                 ("unsupport expr: %s", expr->getStmtClassName()));
  }
  return r;
}

} // namespace wgen
