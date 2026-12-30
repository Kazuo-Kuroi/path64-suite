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

#include <llvm/Support/Path.h>
#include <clang/AST/VTableBuilder.h>
#include <clang/AST/VTTBuilder.h>
#include "c2w_func.h"
#include "c2w_builder.h"
#include "c2w_stmt.h"
#include "c2w_verifier.h"
#include "c2w_tracer.h"
#include "c2w_expr.h"
#include "c2w_utils.h"

// clang header files
#include "clanginc.h"

using namespace clang;

// open64 header files
#include "open64inc.h"

static int _tcf_name_suffix = 0;
extern std::vector<const clang::VarDecl *>
Deferred_globals_in_order(clang::ASTContext *context);
static int _ctor_name_suffix = 1;

namespace wgen {

WhirlFuncBuilder::WhirlFuncBuilder(WhirlBuilder *builder)
  : _builder(builder) {
  MEM_POOL_Initialize(&_local_pool, "FUNC local pool", FALSE);
  MEM_POOL_Push(&_local_pool);
  Is_True(Current_Map_Tab == NULL,
          ("Current_Map_Tab already initialized?"));
  Clear_call_region(); // clear call region
}

WhirlFuncBuilder::~WhirlFuncBuilder() {
  DestroyLocalSymtab();
  
  if (Current_Map_Tab) {
    WN_MAP_TAB_Delete(Current_Map_Tab);
    Current_Map_Tab = NULL;
  }
  
  MEM_POOL_Pop(&_local_pool);
  MEM_POOL_Delete(&_local_pool);
}

PU_Info *
WhirlFuncBuilder::CreatePUInfo(ST_IDX st_idx) {
  PU_Info *pu_info = CXX_NEW(PU_Info, Malloc_Mem_Pool);
  BZERO(pu_info, sizeof(PU_Info));
  Is_True(pu_info != NULL,
          ("Malloc PU_Info failed. Out of memory?"));
  
  WN_MAP_TAB_Create(&_local_pool);
  Is_True(Current_Map_Tab != NULL,
          ("Current_Map_Tab not initialized?"));
  
  PU_Info_init(pu_info);
  PU_Info_maptab(pu_info) = Current_Map_Tab;
  PU_Info_proc_sym (pu_info) = st_idx;
  
  Set_PU_Info_state (pu_info, WT_SYMTAB, Subsect_Missing);
  Set_PU_Info_state (pu_info, WT_TREE, Subsect_Missing);
  Set_PU_Info_state (pu_info, WT_DEPGRAPH, Subsect_Missing);
  Set_PU_Info_state (pu_info, WT_PREFETCH, Subsect_Missing);
  Set_PU_Info_state (pu_info, WT_REGIONS, Subsect_Missing);
  Set_PU_Info_state (pu_info, WT_FEEDBACK, Subsect_Missing);
  Set_PU_Info_state (pu_info, WT_FREQ, Subsect_Missing);
  Set_PU_Info_state (pu_info, WT_AC_INTERNAL, Subsect_Missing);
  Set_PU_Info_state (pu_info, WT_ALIAS_CLASS, Subsect_Missing);
  
  return pu_info;
}

void
WhirlFuncBuilder::CreateLocalSymtab(ST_IDX st_idx) {
  Is_True(_builder->Scope().CurrentSymtab() == CURRENT_SYMTAB + 1,
          ("invalid symtab"));
  New_Scope(_builder->Scope().CurrentSymtab(), Malloc_Mem_Pool, TRUE);
  Scope_tab[CURRENT_SYMTAB].st = ST_ptr(st_idx);
}

void
WhirlFuncBuilder::DestroyLocalSymtab() {
  Is_True(_builder->Scope().CurrentSymtab() == CURRENT_SYMTAB,
          ("invalid symtab"));
  if(CURRENT_SYMTAB != GLOBAL_SYMTAB) {
    _builder->SB().RemoveLocalSymbol(CURRENT_SYMTAB);
    Delete_Scope(CURRENT_SYMTAB);
    CURRENT_SYMTAB--;
  }
}

// Exception Handling
// Contents of the array set up below:
// exc_ptr ST_IDX, filter ST_IDX, typeinfo INITO_IDX, eh_spec INITO_IDX
static void
Setup_entry_for_eh(void)
{
  const int lbnd = 0;
  const int hbnd = 3;

  ARB_HANDLE arb = New_ARB();
  ARB_Init(arb, lbnd, hbnd, 4);
  Set_ARB_flags(arb, ARB_flags(arb) | ARB_FIRST_DIMEN | ARB_LAST_DIMEN);
  STR_IDX str = Save_Str("__EH_INFO_PER_PU__");
  TY_IDX ty;
  TY_Init(New_TY(ty), (hbnd+1) * 4 , KIND_ARRAY, MTYPE_M, str); /// put attention here
  Set_TY_arb(ty, arb);
  Set_TY_etype(ty, MTYPE_TO_TY_array[MTYPE_U4]);
  ST *etable = New_ST(CURRENT_SYMTAB);
  ST_Init(etable, str, CLASS_VAR, SCLASS_EH_REGION_SUPP, EXPORT_LOCAL, ty);
  Set_ST_is_initialized(*etable);
  Set_ST_one_per_pu(etable);

  ST *exc_ptr_st = New_ST(CURRENT_SYMTAB);
  ST_Init(exc_ptr_st, Save_Str("__Exc_Ptr__"), CLASS_VAR, SCLASS_AUTO,
                      EXPORT_LOCAL, MTYPE_To_TY(Pointer_Mtype));
  Set_ST_one_per_pu(exc_ptr_st);
  INITV_IDX exc_ptr_iv = New_INITV();
  INITV_Set_VAL(Initv_Table[exc_ptr_iv], Enter_tcon(Host_To_Targ(MTYPE_U4,
                                           ST_st_idx(exc_ptr_st))), 1);

  ST *filter_st = New_ST(CURRENT_SYMTAB);

  ST_Init(filter_st, Save_Str("__Exc_Filter__"), CLASS_VAR, SCLASS_AUTO,
                     EXPORT_LOCAL, MTYPE_To_TY(Pointer_Mtype));

  Set_ST_one_per_pu(filter_st);
  INITV_IDX filter_iv = New_INITV();

  INITV_Set_VAL(Initv_Table[filter_iv], Enter_tcon(Host_To_Targ(MTYPE_U4,
                                          ST_st_idx(filter_st))), 1);
  Set_INITV_next(exc_ptr_iv, filter_iv);

  // this will be filled in later if there are type-filter entries
  INITV_IDX tinfo = New_INITV();
  INITV_Set_VAL(Initv_Table[tinfo], Enter_tcon(Host_To_Targ(MTYPE_U4, 0)), 1);
  Set_INITV_next(filter_iv, tinfo);

  // this will be filled in later if there are exception specifications
  INITV_IDX eh_spec = New_INITV();
  INITV_Set_VAL(Initv_Table[eh_spec], Enter_tcon(Host_To_Targ(MTYPE_U4, 0)), 1);
  Set_INITV_next(tinfo, eh_spec);
  Set_PU_misc_info(Get_Current_PU(),
                    New_INITO(ST_st_idx(etable), exc_ptr_iv));
}

// Destroy the elements of a member of *this that is an array.
WN *
WhirlFuncBuilder::Destroy_member_array(const FieldDecl *field, bool unwinding,
                                       UINT32 field_id)
{
  ST_IDX this_st = _builder->Scope().Get_this();
  Is_True(this_st, ("'this' symbol must have created"));
  Result member = Result::nwSym(this_st, ST_type(this_st));
  member.SetRef();
  member.SetFieldId(field_id ? field_id
                             : _builder->TB().GetFieldIDFromDecl(field));
  WhirlExprBuilder expr_bldr(_builder);
  return expr_bldr.DestroyArray(field->getType(), member.GetLValue(), unwinding, GetSrcPos());
}

WN *
WhirlFuncBuilder::EmitDestructorCall(const CXXDestructorDecl *decl,
                                       CXXDtorType dtor, UINT32 field_id, bool cleanup_only)
{
  // add destructor to deferred list if not handled before
  GlobalDecl gd(decl, dtor);
  ST_IDX st = _builder->Get_func_st(gd);
  Is_True(st, ("bad dtor st"));

  // create call to dtor
  const bool has_vtt = dtor == CXXDtorType::Dtor_Base && decl->getParent()->getNumVBases();
  WN *ret = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, has_vtt ? 2 : 1);
  WN_st_idx(ret) = st;
  WN_Set_Call_Default_Flags(ret);
  ST_IDX this_st = _builder->Scope().Get_this();
  TY_IDX this_ty = ST_type(this_st);
  Is_True(this_st, ("'this' symbol must have created"));
  Result dest = Result::nwSym(this_st, this_ty);
  dest.SetRef();
  dest.SetFieldId(field_id);
  WN *ld_wn = dest.GetLValue();
  WN_kid0(ret) = WGEN_CreateParm(WN_rtype(ld_wn), ld_wn, this_ty);
  if (has_vtt) {
    UINT32 field = 0;
    UINT64 offset = 0;
    if (field_id)
      get_fld_and_offset(TY_pointed(this_ty), field_id, field, offset);
    WN *vtt = _builder->DeclBuilder().GetVTTArgument(decl->getParent(), offset);
    TY_IDX pointer = Make_Pointer_Type(MTYPE_To_TY(MTYPE_V));
    WN_kid1(ret) = WGEN_CreateParm(Pointer_Mtype, vtt, Make_Pointer_Type(pointer));
  }
  WN_set_kid_count(ret, has_vtt ? 2 : 1);

  if (cleanup_only) return ret;
  WhirlStmtBuilder stmt_bldr(_builder);
  ret = stmt_bldr.Setup_eh_region(ret, GetSrcPos(),
                                  false /* for_unwinding */,
                                  true /* is_dtor_or_ctor_call */);
  return ret;
}

#if 0
static bool
Is_base(const CXXRecordDecl *base, const CXXRecordDecl *derived) {
  base = base->getCanonicalDecl();
  for (const CXXBaseSpecifier &base_decl : derived->bases()) {
    const CXXRecordDecl *tmp_base = base_decl.getType()->getAsCXXRecordDecl()->getCanonicalDecl();
    if (tmp_base == base)
      return true;
  }
  return false;
}
#endif

const CXXBaseSpecifier*
Find_base(const CXXRecordDecl *base, const CXXRecordDecl *derived) {
  base = base->getCanonicalDecl();
  for (const CXXBaseSpecifier &base_decl : derived->bases()) {
    const CXXRecordDecl *tmp_base = base_decl.getType()->getAsCXXRecordDecl()->getCanonicalDecl();
    if (tmp_base == base)
      return &base_decl;
#if 0
    else if (const CXXBaseSpecifier *tmp_decl = Find_base(base, tmp_base)) {
      if ((const Decl*)tmp_decl->getType()->getAsCXXRecordDecl()->getCanonicalDecl() == base)
      return tmp_decl;
    }
#endif
  }
  return NULL;
}

const CXXBaseSpecifier*
Find_vbase(const CXXRecordDecl *base, const CXXRecordDecl *derived) {
  base = base->getCanonicalDecl();
  for (const CXXBaseSpecifier &base_decl : derived->vbases()) {
    const CXXRecordDecl *tmp_base = base_decl.getType()->getAsCXXRecordDecl()->getCanonicalDecl();
    if (tmp_base == base)
      return &base_decl;
  }
  return NULL;
}

PU_Info *
WhirlFuncBuilder::EmitCXXGlobalInitialization(ST_IDX st_idx, int priority_size) {
  // function type
  TY_IDX ty_idx;
  TY &func = New_TY(ty_idx);
  TY_Init(func, 0, KIND_FUNCTION, MTYPE_UNKNOWN, 0);
  Set_TY_align(ty_idx, 1);
  // void return type
  TYLIST_IDX tylist_idx;
  TY_IDX rty = MTYPE_To_TY(MTYPE_V);
  Set_TYLIST_type(New_TYLIST(tylist_idx), rty);
  Set_TY_tylist(ty_idx, tylist_idx);
  Set_TYLIST_type(New_TYLIST(tylist_idx), 0);
  // get pu st name
  std::string file_name = llvm::sys::path::filename(_builder->SourceFileName()).str();
  for (size_t i = 0; i < file_name.size(); ++i) {
    if (!isPreprocessingNumberBody(file_name[i]))
      file_name[i] = '_';
  }
  PU_IDX pu_idx;
  PU &pu = New_PU(pu_idx);
  TY_IDX pu_ty_idx = ty_idx;
  PU_Init(pu, pu_ty_idx, GLOBAL_SYMTAB + 1);
  Set_PU_cxx_lang(pu);
  ty_idx = (TY_IDX) pu_idx;

  // create fun name from priority_size
  STR_IDX fun_name;
  if (priority_size != 65535) {
    std::string suffix = std::to_string(priority_size);
    suffix = std::string(6 - suffix.size(), '0') + suffix;
    fun_name = Save_Str2("_GLOBAL__I_", suffix.c_str());
  } else {
    fun_name = Save_Str2("_GLOBAL__sub_I_", file_name.c_str());
  }

  ST *global_st = New_ST(GLOBAL_SYMTAB);
  ST_Init(global_st, fun_name, CLASS_FUNC,
          SCLASS_TEXT, EXPORT_LOCAL, ty_idx);
  ST_IDX global_st_idx = ST_st_idx(global_st);

  // create INITV
  ST *ctor_st = New_ST(GLOBAL_SYMTAB);
  STR_IDX initv_name = Save_Str2i("__ctors", "_", _ctor_name_suffix++);
  ST_Init(ctor_st, initv_name, CLASS_VAR, SCLASS_FSTATIC,
          EXPORT_LOCAL, Make_Pointer_Type(pu_ty_idx));
  Set_ST_is_initialized(ctor_st);

  INITV_IDX inv = New_INITV();
  INITV_Init_Symoff(inv, &St_Table[global_st_idx], 0);
  New_INITO(ctor_st, inv);
  bool is_ctors = true;
  ST_ATTR_IDX st_attr_idx;
  ST_ATTR&  st_attr = New_ST_ATTR (GLOBAL_SYMTAB, st_attr_idx);
  ST_ATTR_Init (st_attr, ST_st_idx (ctor_st), ST_ATTR_SECTION_NAME,
                Save_Str (is_ctors ? ".ctors" : ".dtors"));

  // create pu
  CreateLocalSymtab(global_st_idx);
  PU_Info *pu_info = CreatePUInfo(global_st_idx);
  DST_INFO_IDX func_dst = _builder->DstBuilder().CreateDstForFunc(global_st_idx, rty);
  _builder->Scope().SetCurrentDst(func_dst);
  Set_PU_Info_pu_dst(pu_info, func_dst);
  WN *pu_tree = NULL;

  if (emit_exceptions)
    Setup_entry_for_eh();

  // create entry
  WN *body = WhirlBlockUtil::nwBlock();
  WN *preamble_end = WN_CreatePragma(WN_PRAGMA_PREAMBLE_END, (ST_IDX)0, 0, 0);
  WN_INSERT_BlockLast(body, preamble_end);
  WN_Set_Linenum(preamble_end, GetSrcPos());
  pu_tree = WN_CreateEntry(0, global_st_idx, body, NULL, NULL);
  WN_Set_Linenum(pu_tree, GetSrcPos());

  // call
  WN *ret = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, 2);
  WN_st_idx(ret) = st_idx;
  WN_set_kid_count(ret, 2);
  WN_Set_Call_Default_Flags(ret);

  // parm
  WN *parm_1 = WN_Intconst(MTYPE_I4, 1);
  WN_kid0(ret) = WGEN_CreateParm(WN_rtype(parm_1), parm_1,
                                 MTYPE_To_TY(MTYPE_I4));
  WN *parm_2 = WN_Intconst(MTYPE_I4, priority_size);
  WN_kid1(ret) = WGEN_CreateParm(WN_rtype(parm_2), parm_2,
                                 MTYPE_To_TY(MTYPE_I4));
  if (ret) {
    // setup EH region
    WhirlStmtBuilder stmt_bldr(_builder);
    ret = stmt_bldr.Setup_eh_region(ret, GetSrcPos(),
                                    false /* for_unwinding */,
                                    true /* is_dtor_or_ctor_call */);
    WN_INSERT_BlockLast(body, ret);
  }
  WN_INSERT_BlockLast(body, WGEN_CreateReturn(GetSrcPos()));
  WhirlBlockUtil::popCurrentBlock();
  DBG_VERIFY_WHIRL_IR(pu_tree);
  Set_PU_Info_tree_ptr (pu_info, pu_tree);
  //Set_PU_Info_pu_dst(pu_info, _builder->Scope().CurrentDst());
  Set_PU_Info_state (pu_info, WT_SYMTAB, Subsect_InMem);
  Set_PU_Info_state (pu_info, WT_TREE, Subsect_InMem);

  _builder->AddPUInfo(pu_info);

  Write_PU_Info(pu_info);     

  return pu_info;
}

ST_IDX
ReserveDtorWrapperSymbol(SRCPOS pos) {
  // pu type
  TY_IDX ty_idx;
  TY &func = New_TY(ty_idx);
  TY_Init(func, 0, KIND_FUNCTION, MTYPE_UNKNOWN, 0);
  Set_TY_align(ty_idx, 1);
  // return type & param type
  TYLIST_IDX tylist_idx;
  TY_IDX rty = MTYPE_To_TY(MTYPE_V);
  Set_TYLIST_type(New_TYLIST(tylist_idx), rty);
  Set_TY_tylist(ty_idx, tylist_idx);
  TY_IDX pty = Make_Pointer_Type(MTYPE_To_TY(MTYPE_V));
  Set_TYLIST_type(New_TYLIST(tylist_idx), pty);
  Set_TYLIST_type(New_TYLIST(tylist_idx), 0);
  // create pu st
  PU_IDX pu_idx;
  PU &pu = New_PU(pu_idx);
  TY_IDX pu_ty_idx = ty_idx;
  PU_Init(pu, pu_ty_idx, GLOBAL_SYMTAB + 1);
  Set_PU_cxx_lang(pu);
  ty_idx = (TY_IDX) pu_idx;
  ST *st = New_ST(GLOBAL_SYMTAB);
  ST_Init(st, Save_Str2i("__tcf", "_", _tcf_name_suffix++), CLASS_FUNC,
           SCLASS_TEXT, EXPORT_LOCAL, ty_idx);
  Set_ST_Srcpos(*st, pos);

  return ST_st_idx(st);
}

PU_Info *
WhirlFuncBuilder::EmitDtorPtr(const VarDecl *decl, ST_IDX &dtor_st_idx) {
  ST_IDX var_st = _builder->SB().GetST(decl);
  Is_True(var_st, ("bad var st"));
  return EmitDtorPtr(cast<VarDecl>(decl)->getType(), var_st, dtor_st_idx);
}

// The __tcf_N function atexit runs to destroy the object var_st of type.
PU_Info *
WhirlFuncBuilder::EmitDtorPtr(QualType type, ST_IDX var_st,
                              ST_IDX &dtor_st_idx) {

  if (!dtor_st_idx) dtor_st_idx = ReserveDtorWrapperSymbol(GetSrcPos());
  TY_IDX rty = MTYPE_To_TY(MTYPE_V);
  TY_IDX pty = Make_Pointer_Type(rty);

  // create pu info
  CreateLocalSymtab(dtor_st_idx);
  PU_Info *tcf_pu_info = CreatePUInfo(dtor_st_idx);

  if (emit_exceptions)
    Setup_entry_for_eh();

  // create pu dst
  DST_INFO_IDX func_dst = _builder->DstBuilder().CreateDstForFunc(dtor_st_idx, rty);
  _builder->Scope().SetCurrentDst(func_dst);
  Set_PU_Info_pu_dst(tcf_pu_info, func_dst);
  WN *pu_tree = NULL;
  WN *body = WhirlBlockUtil::nwBlock();
  WN *preamble_end = WN_CreatePragma(WN_PRAGMA_PREAMBLE_END, (ST_IDX)0, 0, 0);
  WN_INSERT_BlockLast(body, preamble_end);
  WN_Set_Linenum(preamble_end, GetSrcPos());
  pu_tree = WN_CreateEntry(1, dtor_st_idx, body, NULL, NULL);
  WN_Set_Linenum(pu_tree, GetSrcPos());
  // create ptr st
  SYMTAB_IDX symtab = _builder->Scope().CurrentSymtab();
  Is_True(symtab > GLOBAL_SYMTAB,
          ("invalid scope for function param"));
  ST *ptr = New_ST(symtab);
  ST_Init(ptr, Save_Str(".anon"), CLASS_VAR, SCLASS_FORMAL, EXPORT_LOCAL, pty);
  Set_ST_is_value_parm(ptr);
  Set_ST_Srcpos(*ptr, GetSrcPos());
  WN_formal(pu_tree, 0) = WN_CreateIdname(0, ST_st_idx(ptr));
  // body
  WhirlStmtBuilder stmt_bldr(_builder);
  WN *dtor_call = stmt_bldr.Emit_cxx_destructor_call(type, var_st);
  WN_INSERT_BlockLast(body, dtor_call);

  WN_INSERT_BlockLast(body, WGEN_CreateReturn(GetSrcPos()));
  WhirlBlockUtil::popCurrentBlock();
  DBG_VERIFY_WHIRL_IR(pu_tree);
  Set_PU_Info_tree_ptr (tcf_pu_info, pu_tree);
  //Set_PU_Info_pu_dst(tcf_pu_info, _builder->Scope().CurrentDst());
  Set_PU_Info_state (tcf_pu_info, WT_SYMTAB, Subsect_InMem);
  Set_PU_Info_state (tcf_pu_info, WT_TREE, Subsect_InMem);
  _builder->AddPUInfo(tcf_pu_info);
  Write_PU_Info(tcf_pu_info);
  return tcf_pu_info;
}

PU_Info *
WhirlFuncBuilder::EmitCXXGlobalVarDeclInitialization(ST_IDX st_idx) {
#if 0
  Is_True(_builder->Scope().CurrentDecl() == _builder->Context()->getTranslationUnitDecl(),
          ("invalid scope"));
#endif
  CreateLocalSymtab(st_idx);
  PU_Info *pu_info = CreatePUInfo(st_idx);
  DST_INFO_IDX func_dst = _builder->DstBuilder().CreateDstForFunc(st_idx, MTYPE_To_TY(MTYPE_V));
  _builder->Scope().SetCurrentDst(func_dst);
  Set_PU_Info_pu_dst(pu_info, func_dst);
  WN *pu_tree = NULL;

  if (emit_exceptions)
    Setup_entry_for_eh();

  // create entry
  WN *body = WN_CreateBlock();
  WN *preamble_end = WN_CreatePragma(WN_PRAGMA_PREAMBLE_END, (ST_IDX)0, 0, 0);
  WN_INSERT_BlockLast(body, preamble_end);
  WN_Set_Linenum(preamble_end, GetSrcPos());
  UINT num_of_param = 2;
  pu_tree = WN_CreateEntry(num_of_param, st_idx, body, NULL, NULL);
  WN_Set_Linenum(pu_tree, GetSrcPos());
  // create __initialize_p & __priority
  TY_IDX pty = MTYPE_To_TY(MTYPE_I4);
  SYMTAB_IDX symtab = _builder->Scope().CurrentSymtab();
  Is_True(symtab > GLOBAL_SYMTAB,
          ("invalid scope for function param"));
  ST *init_p = New_ST(symtab);
  STR_IDX init_p_str = Save_Str("__initialize_p");
  ST_Init(init_p, init_p_str, CLASS_VAR, SCLASS_FORMAL,
          EXPORT_LOCAL, MTYPE_To_TY(MTYPE_I4));
  Set_ST_is_value_parm(init_p);
  WN_formal(pu_tree, 0) = WN_CreateIdname(0, ST_st_idx(init_p));
  ST *priority = New_ST(symtab);
  STR_IDX priority_str = Save_Str("__priority");
  ST_Init(priority, priority_str, CLASS_VAR, SCLASS_FORMAL,
          EXPORT_LOCAL, MTYPE_To_TY(MTYPE_I4));
  Set_ST_is_value_parm(priority);
  WN_formal(pu_tree, 1) = WN_CreateIdname(0, ST_st_idx(priority));

  // create __initialize_p cond wn
  WN *block = WN_CreateBlock();
  WN *cond_wn = WN_Relational(OPR_EQ, MTYPE_I4,
                              WN_Ldid(MTYPE_I4, 0, init_p, ST_type(init_p)),
                              WN_Intconst(Boolean_type, 1));
  WN *if_wn = WN_CreateIf(cond_wn, block, WN_CreateBlock());
  WN_Set_Linenum(if_wn, ST_Srcpos(st_idx));
  WN_INSERT_BlockLast(body, if_wn);

  // One IF per priority holding its variables' initializations, as wgen
  // makes __static_initialization_and_destruction_0.
  std::map<int, std::pair<WN *, SRCPOS> > prio_blocks;

  for (const VarDecl *decl : Deferred_globals_in_order(_builder->Context())) {
    WN *stmt = WhirlBlockUtil::nwBlock();

    const Expr *init_expr = decl->getInit();
    SRCPOS spos = SetSrcPos(getLocation(init_expr));
    bool has_ctor_call = false;
    bool has_dtor_call = false;

    int priority_size = 65535;
    // get priority
    if (auto *ipa = decl->getAttr<InitPriorityAttr>()) {
      priority_size = ipa->getPriority();
    }

    // Constant objects already contain their ABI data; register destruction
    // without running their constructors a second time.
    if (!_builder->IsInitialized(_builder->SB().GetST(decl))) {
    // handle ExprWithCleanups
    if (isa<ExprWithCleanups>(init_expr)) {
      const ExprWithCleanups *cleanups = cast<ExprWithCleanups>(init_expr);
      if (isa<CXXConstructExpr>(cleanups->getSubExpr()))
        init_expr = cleanups->getSubExpr();
      else if (isa<InitListExpr>(cleanups->getSubExpr()))
        init_expr = cleanups->getSubExpr();
    }

    // dtor temps created in cpnvert init_expr
    WhirlStmtBuilder stmt_bldr(_builder);
    stmt_bldr.pop_dtor_for_copy_ctor_stack(stmt);

    // ctor call
    if (isa<CXXConstructExpr>(init_expr) &&
        _builder->DeclBuilder().GetNonTrivialInitializer(init_expr)) {
      WhirlStmtBuilder stmt_bldr(_builder);
      WN *ctor_call = stmt_bldr.Emit_cxx_constructor_call(decl);
      if (ctor_call) {
        WN_INSERT_BlockLast(stmt, ctor_call);
        WN_Set_Linenum(ctor_call, spos);
      }
      has_ctor_call = true;
    }

    // dtor temps created in Emit_cxx_constructor_call
    stmt_bldr.pop_dtor_for_copy_ctor_stack(stmt);

    // handle other init expr
    if (!has_ctor_call && !isa<CXXConstructExpr>(init_expr)) {
      ST_IDX var_st = _builder->SB().GetST(decl);
      Is_True(var_st, ("bad var st"));
      Result target = Result::nwSym(var_st, ST_type(var_st));
      if (decl->getType()->isReferenceType())
        target.SetRef();
      WhirlExprBuilder bldr(_builder);
      Result init = bldr.ConvertExpr(init_expr, target);
      if (init.isNode() || init.isSym() && init.Sym() != var_st) {
        TY_IDX var_ty = ST_type(var_st);
        WN *ldid_wn = init_expr->isGLValue() ? init.GetLValue()
                                             : init.GetRValue();
        if (isa<StringLiteral>(init_expr) && TY_kind(var_ty) == KIND_ARRAY) {
          WN *addr_wn = WN_Lda(Pointer_Mtype, 0, ST_ptr(var_st));
          Set_ST_addr_saved(ST_ptr(var_st));
          UINT len = cast<StringLiteral>(init_expr)->getByteLength();
          GenMstoreForString(addr_wn, ldid_wn, var_ty, len, 0, spos);
        } else {
          WN *init_wn = WN_Stid(TY_mtype(var_ty), 0, ST_ptr(var_st),
                                var_ty, ldid_wn);
          WN_INSERT_BlockLast(stmt, init_wn);
          WN_Set_Linenum(init_wn, spos);
        }
      }
      // dtor temps created in cpnvert init_expr
      WhirlStmtBuilder stmt_bldr(_builder);
      stmt_bldr.pop_dtor_for_copy_ctor_stack(stmt);
    }

    }

    // dtor call
    // (a __tcf exists for objects with a destructor, and for temporaries
    // bound to references)
    if (ST_IDX dtor_st_idx = _builder->DeclBuilder().GetTcfST(decl)) {
      WN *atexit_call = Emit_dtor_call(dtor_st_idx);
      if (atexit_call) {
        WN_INSERT_BlockLast(stmt, atexit_call);
        WN_Set_Linenum(atexit_call, spos);
      }
      has_dtor_call = true;
    }

    WhirlBlockUtil::popCurrentBlock();
    if (prio_blocks.count(priority_size) == 0)
      prio_blocks[priority_size] = std::make_pair(WN_CreateBlock(), spos);
    WN_INSERT_BlockLast(prio_blocks[priority_size].first, stmt);
  }

  for (std::map<int, std::pair<WN *, SRCPOS> >::iterator pit =
         prio_blocks.begin(); pit != prio_blocks.end(); ++pit) {
    cond_wn = WN_Relational(OPR_EQ, MTYPE_I4,
                            WN_Ldid(MTYPE_I4, 0, priority, ST_type(priority)),
                            WN_Intconst(Boolean_type, pit->first));
    WN *body_blk = WN_CreateIf(cond_wn, pit->second.first, WN_CreateBlock());
    WN_INSERT_BlockLast(block, body_blk);
    WN_Set_Linenum(body_blk, pit->second.second);
  }

  // The RETURN keeps the stores to globals live: without it WOPT has no
  // exit using memory, and dead-store elimination dropped the last
  // initialization that nothing after it in the function reads.
  WN_INSERT_BlockLast(body, WGEN_CreateReturn(ST_Srcpos(st_idx)));

  // the landing pads of the initializers
  WhirlBlockUtil::pushBlock(body);
  WhirlStmtBuilder handlers(_builder);
  handlers.Do_handlers();
  if (emit_exceptions)
    handlers.Build_eh_type_info();
  WhirlBlockUtil::popCurrentBlock();

  DBG_VERIFY_WHIRL_IR(pu_tree);
#if 0
  Is_True(_builder->Scope().CurrentDecl() == decl,
          ("invalid scope"));
#endif
  Set_PU_Info_tree_ptr (pu_info, pu_tree);
  //Set_PU_Info_pu_dst(pu_info, _builder->Scope().CurrentDst());
  Set_PU_Info_state (pu_info, WT_SYMTAB, Subsect_InMem);
  Set_PU_Info_state (pu_info, WT_TREE, Subsect_InMem);

  _builder->AddPUInfo(pu_info);

  Write_PU_Info(pu_info); 

  return pu_info;
}

void
WhirlFuncBuilder::EmitVTableFieldInitialization(WN *blk, const CXXRecordDecl *decl) {
  ST_IDX this_st = _builder->Scope().Get_this();
  TY_IDX this_ty = TY_pointed(ST_type(this_st));
  Is_True(this_st, ("'this' symbol must have created"));
  ST_IDX vt_st = _builder->DeclBuilder().GetVTableST(decl);
  Is_True(vt_st != (ST_IDX)0, ("Invalid vtable st"));
  ASTContext *ast_c = _builder->Context();
  ItaniumVTableContext *vtable_c = cast<ItaniumVTableContext>(ast_c->getVTableContext());
  const VTableLayout &layout = vtable_c->getVTableLayout(decl);

  ST_IDX incoming_vtt = _builder->Scope().Get_vtt();
  std::unique_ptr<VTTBuilder> vtt;
  if (incoming_vtt)
    vtt.reset(new VTTBuilder(*ast_c, decl, true));

  // prepare a vector to save the base info. A class and its primary bases
  // share a vtable; only one of them is known to the VTT.
  std::vector<const BaseSubobject*> base_info;
  base_info.resize(layout.getNumVTables());
  // ap's type is VTableLayout::AddressPointsMapTy::value_type, which is a pair of
  // <BaseSubobject, AddressPointLocation>
  for (auto &ap: layout.getAddressPoints()) {
    unsigned i = ap.second.VTableIndex;
    Is_True(i < layout.getNumVTables(), ("vtable index oob"));
    if (base_info[i] == NULL ||
        (vtt && vtt->getSecondaryVirtualPointerIndices().count(ap.first)))
      base_info[i] = &ap.first;
  }

  for (unsigned i = 0; i < layout.getNumVTables(); i++) {
    size_t begin = layout.getVTableOffset(i);
    size_t size = layout.getVTableSize(i);
    size_t idx = begin;
    for (unsigned j = begin; j < begin + size; j++) {
      idx++;
      if (layout.vtable_components()[j].getKind() == VTableComponent::CK_RTTI)
        break;
    }
    TYPE_ID machine_uint_ty = _builder->TB().GetUIntPtrMType();
    TY_IDX pointer_type = Make_Pointer_Type(MTYPE_To_TY(MTYPE_I8));
    // get addr to first virtual function in vtable
    WN *lda = WN_Lda(Pointer_Mtype, 0, ST_ptr(vt_st));
    Set_ST_addr_saved(ST_ptr(vt_st));
    WN *size_wn = WN_Intconst(machine_uint_ty, idx * TY_size(pointer_type));
    WN *init_wn = WN_Add(WN_rtype(lda), lda, size_wn);
    if (incoming_vtt) {
      UINT64 vtt_index = 0;
      bool use_vtt = i == 0;
      auto position = vtt->getSecondaryVirtualPointerIndices().find(*base_info[i]);
      if (position != vtt->getSecondaryVirtualPointerIndices().end()) {
        use_vtt = true;
        vtt_index = position->second;
      }
      if (use_vtt) {
        WN *table = WN_Ldid(Pointer_Mtype, 0, incoming_vtt, ST_type(incoming_vtt));
        init_wn = WN_Iload(Pointer_Mtype, vtt_index * TY_size(pointer_type),
                           pointer_type, table);
      }
    }
    // get this
    WN *ldid_wn = WN_Ldid(TY_mtype(ST_type(this_st)), 0, this_st, ST_type(this_st));
    // calculate istore offset
    INT64 ofst = base_info[i]->getBaseOffset().getQuantity();
    if (incoming_vtt && i != 0) {
      const ASTRecordLayout &record_layout = ast_c->getASTRecordLayout(decl);
      for (const CXXBaseSpecifier &base : decl->vbases()) {
        const CXXRecordDecl *virtual_base = base.getType()->getAsCXXRecordDecl();
        INT64 begin = record_layout.getVBaseClassOffset(virtual_base).getQuantity();
        INT64 length = ast_c->getASTRecordLayout(virtual_base).getNonVirtualSize().getQuantity();
        if (ofst < begin || ofst >= begin + length)
          continue;
        WN *table = WN_Ldid(Pointer_Mtype, 0, incoming_vtt, ST_type(incoming_vtt));
        WN *primary = WN_Iload(Pointer_Mtype, 0, pointer_type, table);
        INT64 entry = vtable_c->getVirtualBaseOffsetOffset(decl, virtual_base).getQuantity();
        TYPE_ID offset_type = Mtype_TransferSign(MTYPE_I4, Pointer_Mtype);
        WN *actual_offset = WN_Iload(offset_type, entry, MTYPE_To_TY(offset_type), primary);
        ldid_wn = WN_Add(Pointer_Mtype, ldid_wn, actual_offset);
        ofst -= begin;
        break;
      }
    }
    // generate istore to set vptr
    WN* istore = WN_Istore(Pointer_Mtype, ofst,
                           Make_Pointer_Type(pointer_type), ldid_wn, init_wn);
    WN_INSERT_BlockLast(blk, istore);
    WN_Set_Linenum(istore, GetSrcPos());
  }
}

// Whether the conversion for DEST has built the object there.
static bool Built_in_place(const Result &r, const Result &dest) {
  return r.isNone() || r == dest ||
         (r.isNode() && dest.isNode() && r.Node() == dest.Node());
}

// Gives a function an empty label map, and the enclosing one its own back.
struct Function_labels {
  LABEL_IDX_MAP &map;
  LABEL_IDX_MAP saved;
  Function_labels(LABEL_IDX_MAP &m) : map(m) { map.swap(saved); }
  ~Function_labels() { map.swap(saved); }
};

PU_Info *
WhirlFuncBuilder::ConvertFunction(GlobalDecl gd, ST_IDX st_idx) {
  Function_labels labels(_builder->Label_map());
  Reset_conditional_temporary_guards();
  const FunctionDecl *decl = cast<FunctionDecl>(gd.getDecl());
  Begin_constructor_cleanups(isa<CXXConstructorDecl>(decl));
  Is_True(_builder->Scope().CurrentDecl() == decl,
          ("invalid scope"));
//  Is_True(_builder->Lang_C(), ("TODO: C++ functions"));

  if (!decl->doesThisDeclarationHaveABody()) {
    return NULL;
  }
  // adjust export calss when we have body, the body may not generated by ast when
  // symbol created
  if(ST_sclass(ST_ptr(st_idx)) != SCLASS_TEXT) {
    Set_ST_sclass(ST_ptr(st_idx), SCLASS_TEXT);
    // A declaration seen first had only its explicit visibility.
    if (ST_export(ST_ptr(st_idx)) == EXPORT_PREEMPTIBLE)
      Set_ST_export(ST_ptr(st_idx),
                    _builder->SB().VisibilityExport(decl, true));
  }
  _builder->SB().SetFunctionDefinitionLinkage(st_idx, decl);


  // __attribute__((constructor)) / ((destructor)): a pointer to the
  // function in .ctors / .dtors, as wgen makes it (its bug 11754); the
  // function is then kept whole and not inlined.
  if (decl->hasAttr<ConstructorAttr>() || decl->hasAttr<DestructorAttr>()) {
    bool is_ctor = decl->hasAttr<ConstructorAttr>();
    ST *fst = ST_ptr(st_idx);
    ST *init_st = New_ST(GLOBAL_SYMTAB);
    ST_Init(init_st, Save_Str2i(is_ctor ? "__ctors" : "__dtors", "_",
                                _ctor_name_suffix++),
            CLASS_VAR, SCLASS_FSTATIC, EXPORT_LOCAL,
            Make_Pointer_Type(ST_pu_type(fst)));
    Set_ST_is_initialized(init_st);
    INITV_IDX inv = New_INITV();
    INITV_Init_Symoff(inv, fst, 0);
    New_INITO(init_st, inv);
    ST_ATTR_IDX st_attr_idx;
    ST_ATTR &st_attr = New_ST_ATTR(GLOBAL_SYMTAB, st_attr_idx);
    ST_ATTR_Init(st_attr, ST_st_idx(init_st), ST_ATTR_SECTION_NAME,
                 Save_Str(is_ctor ? ".ctors" : ".dtors"));
    Set_PU_no_inline(Pu_Table[ST_pu(fst)]);
    Set_PU_no_delete(Pu_Table[ST_pu(fst)]);
    Set_ST_addr_saved(fst);
  }

  UINT i = 0;
  bool append_this = false;
  if (_builder->Lang_CPP() && (isa<CXXConstructorDecl>(decl) ||
                               isa<CXXDestructorDecl>(decl) || 
                               (isa<CXXMethodDecl>(decl) && 
                                !(cast<CXXMethodDecl>(decl))->isStatic())))
    append_this = true;
  CreateLocalSymtab(st_idx);
  PU_Info *pu_info = CreatePUInfo(st_idx);
  Set_PU_Info_pu_dst(pu_info, _builder->Scope().CurrentDst());
  WN *pu_tree = NULL;

  if (_builder->Lang_CPP() && emit_exceptions)
    Setup_entry_for_eh();

  // get srcpos from decl
  SRCPOS srcpos = SetSrcPos(getLocation(decl));

  // create entry
  WN *body = WhirlBlockUtil::nwBlock();
  WN_Set_Linenum(body, srcpos);
  WN *pragma = WN_CreatePragma(WN_PRAGMA_PREAMBLE_END, (ST_IDX)0, 0, 0);
  WN_INSERT_BlockLast(body, pragma);
  WN_Set_Linenum(pragma, srcpos);

  const CXXMethodDecl *method = dyn_cast<CXXMethodDecl>(decl);
  const bool has_vtt = method && method->getParent()->getNumVBases() &&
    ((isa<CXXConstructorDecl>(decl) && gd.getCtorType() == CXXCtorType::Ctor_Base) ||
     (isa<CXXDestructorDecl>(decl) && gd.getDtorType() == CXXDtorType::Dtor_Base));
  TY_IDX result_type = _builder->TB().ConvertType(decl->getReturnType());
  const bool memory_result = TY_return_in_mem(result_type);
  UINT num_of_param = decl->getNumParams();
  if (memory_result) num_of_param++;
  if (append_this) num_of_param++;
  if (has_vtt) num_of_param++;
  pu_tree = WN_CreateEntry(num_of_param, st_idx, body, NULL, NULL);
  WN_Set_Linenum(pu_tree, srcpos);

  if (memory_result) {
    ST *result = New_ST(_builder->Scope().CurrentSymtab());
    ST_Init(result, Save_Str(".return_object"), CLASS_VAR, SCLASS_FORMAL,
            EXPORT_LOCAL, Make_Pointer_Type(result_type));
    Set_ST_is_value_parm(result);
    WN_formal(pu_tree, i++) = WN_CreateIdname(0, result);
    _builder->Scope().Set_return_object(ST_st_idx(result));
  }

  // create st for *this in constructor & destructor
  const CXXRecordDecl *record_decl = NULL;
  ST *this_st = NULL;
  TY_IDX this_ty = TY_IDX_ZERO;
  TY_IDX this_ptr_ty = TY_IDX_ZERO;
  if (append_this) {
    if (isa<CXXConstructorDecl>(decl))
      record_decl = cast<CXXConstructorDecl>(decl)->getParent();
    else if (isa<CXXDestructorDecl>(decl))
      record_decl = cast<CXXDestructorDecl>(decl)->getParent();
    else if (isa<CXXMethodDecl>(decl))
      record_decl = cast<CXXMethodDecl>(decl)->getParent();
    this_ty = _builder->TB().ConvertType(record_decl->getTypeForDecl());
    Is_True(TY_kind(this_ty) == KIND_STRUCT, ("invalid ty"));
    this_ptr_ty = Make_Pointer_Type(this_ty);
    SYMTAB_IDX symtab = _builder->Scope().CurrentSymtab();
    Is_True(symtab > GLOBAL_SYMTAB,
            ("invalid scope for function param"));
    this_st = New_ST(symtab);
    STR_IDX str_idx = Save_Str("this");
    ST_Init(this_st, str_idx, CLASS_VAR, SCLASS_FORMAL, EXPORT_LOCAL, Make_Pointer_Type(this_ty));
    Set_ST_is_value_parm(this_st);
    WN_formal(pu_tree, i) = WN_CreateIdname(0, this_st);
    _builder->Scope().Set_this(ST_st_idx(this_st));
    i++;
  }

  // save current cap list in lambda helper. the cap list will be restored
  // in destructor
  WhirlLambdaContext ctx(_builder->LambdaHelper(),
                         record_decl && record_decl->isLambda());

  if(record_decl && record_decl->isLambda()) {
    // process capture list here
    CXXRecordDecl::field_iterator cur_fld = record_decl->field_begin();
    CXXRecordDecl::capture_const_iterator cur_cap = record_decl->captures_begin();
    for ( ; cur_fld != record_decl->field_end(); ++cur_fld, ++cur_cap) {
      if (cur_cap->capturesVariable())
        _builder->LambdaHelper().AddCapFld(cur_cap->getCapturedVar(), *cur_fld);
      else if(cur_cap->capturesThis())
        _builder->LambdaHelper().AddCapFld(record_decl, *cur_fld);
    }
    Is_True(cur_fld == record_decl->field_end() &&
            cur_cap == record_decl->captures_end(), ("Lambda Fld/Var mismatch"));
    _builder->LambdaHelper().SetLambdaPhase(IN_LAMBDA_BODY);
  }
  else {
    _builder->LambdaHelper().SetLambdaPhase(NOT_IN_LAMBDA);
  }

  if (has_vtt) {
    TY_IDX pointer = Make_Pointer_Type(MTYPE_To_TY(MTYPE_V));
    ST *vtt = New_ST(_builder->Scope().CurrentSymtab());
    ST_Init(vtt, Save_Str(".vtt"), CLASS_VAR, SCLASS_FORMAL,
            EXPORT_LOCAL, Make_Pointer_Type(pointer));
    Set_ST_is_value_parm(vtt);
    WN_formal(pu_tree, i++) = WN_CreateIdname(0, vtt);
    _builder->Scope().Set_vtt(ST_st_idx(vtt));
  }

  // formal list
  WN_VECTOR args;
  for (i; i < num_of_param; ++i) {
    UINT real_parm = i - (memory_result ? 1 : 0)
                       - (append_this ? 1 : 0) - (has_vtt ? 1 : 0);
    const ParmVarDecl *parm = decl->getParamDecl(real_parm);

    // If any of the arguments have a variably modified type,
    // make sure to emit the type size.
    QualType parm_type = parm->getOriginalType();
    if (parm_type->isVariablyModifiedType()) {
      _builder->EmitVariablyModifiedType(parm_type);
    }

    ST_IDX fst_idx = _builder->SB().ConvertSymbol(parm);
    TY_IDX fty_idx = ST_type(fst_idx);
    _builder->DstBuilder().CreateDstForParm(parm, fst_idx);
    WN_formal(pu_tree, i) = WN_CreateIdname(0, fst_idx);
    WN *ldid = WN_Ldid(TY_mtype(fty_idx), 0, ST_ptr(fst_idx), fty_idx);
    args.push_back(std::pair<WN *, TY_IDX>(ldid, fty_idx));
  }
  _builder->DstBuilder().CreateDstForVarargs(decl);

  // call field's constructor from initializer list, which is the order of declaration
  if (append_this && isa<CXXConstructorDecl>(decl)) {
    const CXXConstructorDecl *ctor_decl = cast<CXXConstructorDecl>(decl);
    WN *ctor_ret, *init_wn, *ld_wn;
    Expr *init;
    bool handle_vtable = false;
    for (const CXXCtorInitializer *I : ctor_decl->inits()) {
      bool need_zero_init = false;
      const CXXBaseSpecifier *base_spec = NULL;
      bool empty_base = false;
      // get field id
      UINT32 field_id = 0;
      if (I->isBaseInitializer()) {
        const CXXRecordDecl *base_decl = I->getBaseClass()->getAsCXXRecordDecl();
        Is_True(base_decl, ("not find base decl"));
        empty_base = base_decl->isEmpty();
        base_spec = Find_base(base_decl, record_decl);
        if (!base_spec)
          base_spec = Find_vbase(base_decl, record_decl);
        Is_True(base_spec, ("not find base spec"));
        field_id = _builder->TB().GetFieldIDFromDecl((const Decl*)base_spec);
        Is_True(field_id, ("wrong field id?"));
      }
      // (a member of an unnamed union or struct is found through its chain)
      const FieldDecl *member =
        I->isAnyMemberInitializer() ? I->getAnyMember() : NULL;
      if (I->isMemberInitializer()) {
        field_id = _builder->TB().GetFieldIDFromDecl(member);
        Is_True(field_id, ("wrong field id?"));
      }
      else if (I->isIndirectMemberInitializer()) {
        for (const NamedDecl *part : I->getIndirectMember()->chain()) {
          UINT32 part_id = _builder->TB().GetFieldIDFromDecl(part);
          Is_True(part_id, ("wrong field id?"));
          field_id += part_id;
        }
      }

      // create dest
      Result dest = Result::nwSym(ST_st_idx(this_st), this_ptr_ty);
      dest.SetRef();
      dest.SetFieldId(field_id);

      // handle initializer
      init = I->getInit();

      WhirlExprBuilder expr_bldr(_builder);
      // handle CXXInheritedCtorInitExpr
      if (init->getStmtClass() == Stmt::CXXInheritedCtorInitExprClass) {
        CXXInheritedCtorInitExpr *expr = cast<CXXInheritedCtorInitExpr>(init);
        // how to handle expr->inheritedFromVBase?
        // how to handle expr->constructsVBase?
        WN *call_wn = expr_bldr.EmitCXXConstructCall(expr->getConstructor(), dest,
                                                     CXXCtorType::Ctor_Base, args);
        WN_Set_Linenum(call_wn, srcpos);
        WN_INSERT_BlockLast(body, call_wn);
        continue;
      }

      // handle CXXConstructExpr
      const CXXConstructExpr *ctor_expr = NULL;
      if (init->getStmtClass() == Stmt::CXXConstructExprClass) {
        ctor_expr = cast<CXXConstructExpr>(init);
        if (ctor_expr->requiresZeroInitialization())
          need_zero_init = true;
        // a trivial default constructor does nothing; a trivial copy or
        // move constructor still copies (EmitCXXConstructCall)
        if (ctor_expr->getConstructor()->isTrivial() &&
            ctor_expr->getConstructor()->isDefaultConstructor() &&
            !need_zero_init)
          continue;
        if (base_spec && base_spec->isVirtual() &&
            gd.getCtorType() == CXXCtorType::Ctor_Base)
          continue;
      }

      // initial vtable field
      if (!base_spec && !handle_vtable &&
          _builder->DeclBuilder().HasVTable(record_decl)) {
        EmitVTableFieldInitialization(body, record_decl);
        handle_vtable = true;
      }

#if 0
      // If record type of this declration has base, it shoud be the first field.
      UINT64 offset = 0;
      UINT32 field_id = 0;
      //TY_IDX ld_ty = this_ty;
      if (TY_size(this_ty) > 0 && /*!record_decl->field_empty() &&*/ (I->getMember() || base_spec)) {
        UINT32 cur_field_id = 0;
        if (I->getMember()) {
          field_id = _builder->TB().GetFieldIDFromDecl(I->getMember());
          Is_True(field_id, ("wrong field id?"));
        }
        else if (base_spec) {
          field_id = _builder->TB().GetFieldIDFromDecl((const Decl*)base_spec);
          Is_True(field_id, ("wrong field id?"));
        }
        Is_True(field_id != 0, ("failed to get field id"));
        FLD_HANDLE fld = get_fld_and_offset(this_ty, field_id, cur_field_id, offset);
        Is_True(!fld.Is_Null(), ("not find the field"));
      }
#endif

      // get type
      TY_IDX fty_idx = _builder->TB().ConvertType(init->getType());
      if (init->isGLValue())
        fty_idx = Make_Pointer_Type(fty_idx);
      TY_IDX ptr_ty = Make_Pointer_Type(fty_idx);
      TYPE_ID mtype = TY_mtype(fty_idx);
      // handle need_zero_init
      if (need_zero_init && !empty_base) {
        WN *ctor_ret = NULL;
        if (mtype == MTYPE_M) {
          UINT size = TY_size(fty_idx);
          // a base class goes without its virtual bases and tail padding,
          // where other parts of the object may be
          if (base_spec)
            size = _builder->Context()->getASTRecordLayout(init->getType()->getAsCXXRecordDecl())
                     .getNonVirtualSize().getQuantity();
          if (size > 0) {
            const TY_IDX store_ty = size == TY_size(fty_idx)
              ? ptr_ty : Make_Pointer_Type(MTYPE_To_TY(MTYPE_U1));
            ctor_ret = WN_CreateMstore(0, store_ty,
                                       WN_Intconst(MTYPE_I8, 0),
                                       dest.GetLValue(),
                                       WN_Intconst(MTYPE_I8, size));
          }
        }
        else {
          ctor_ret = WN_Istore(mtype, 0, ptr_ty,
                               dest.GetLValue(), Gen_null_const(fty_idx));
        }
        if (ctor_ret) {
          WN_Set_Linenum(ctor_ret, srcpos);
          WN_INSERT_BlockLast(body, ctor_ret);
          if (mtype == MTYPE_M && !init->isGLValue())
            expr_bldr.EmitNullDataMembers(body, init->getType(), dest.GetLValue(), !base_spec, srcpos);
        }
      }
      if (need_zero_init && ctor_expr->getConstructor()->isTrivial()
          && ctor_expr->getConstructor()->isDefaultConstructor())
        continue;

      // push a block for code emitted in converting sub expr
      WN *blk = WhirlBlockUtil::nwBlock();
      if (ctor_expr != NULL) {
        CXXCtorType ctor = base_spec ? CXXCtorType::Ctor_Base
                                     : CXXCtorType::Ctor_Complete;
        Result r = expr_bldr.ConvertCXXConstructExpr(ctor_expr, dest, ctor);
        Is_True(r.isNode() || r.isSym(), ("not node"));
        init_wn = Built_in_place(r, dest) ? NULL : r.GetRValue();
      }
      else if (init->getType()->isRecordType() || init->getType()->isArrayType()) {
        Result r = expr_bldr.ConvertExpr(init, dest);
        init_wn = Built_in_place(r, dest) ? NULL
                  : init->isGLValue() ? r.GetLValue() : r.GetRValue();
      }
      else {
        init_wn = expr_bldr.ConvertToNode(init, dest);
      }
      WhirlStmtBuilder stmt_bldr(_builder);
      if (init_wn && OPERATOR_is_expression(WN_operator(init_wn))) {
        if (member && member->isBitField()) {
          UINT64 offset = 0;
          FLD_HANDLE field = dest.WideBitField(offset);
          if (field.Is_Null()) {
            init_wn = WN_Istore(MTYPE_BS, 0, this_ptr_ty,
                                dest.BitFieldBase(), init_wn, field_id);
          } else {
            Store_wide_bitfield(blk, dest.BitFieldBase(), offset, field, init_wn,
                                dest.BitFieldIsVolatile(field), srcpos, false);
            init_wn = NULL;
          }
        } else {
          init_wn = WN_Istore(mtype, 0, ptr_ty, dest.GetLValue(), init_wn);
        }
        if (init_wn) WN_Set_Linenum(init_wn, srcpos);
      }
      if (init_wn) {
        Is_True(OPERATOR_is_stmt(WN_operator(init_wn)), ("not stmt"));
        WN_INSERT_BlockLast(blk, init_wn);
      }

      WhirlBlockUtil::popCurrentBlock();
      // The initializer consumes its arguments before they are destroyed;
      // attach EH while those full-expression temporaries are still live.
      stmt_bldr.Append_eh_statements(body, blk);

      // Register only after successful initialization. A later initializer
      // or an escaping body exception destroys the completed prefix.
      QualType cleanup_type = member ? member->getType() : init->getType();
      const CXXRecordDecl *subobject = cleanup_type->getAsCXXRecordDecl();
      if (emit_exceptions && subobject && subobject->hasNonTrivialDestructor()) {
        CXXDtorType variant = base_spec ? CXXDtorType::Dtor_Base : CXXDtorType::Dtor_Complete;
        WN *cleanup = EmitDestructorCall(subobject->getDestructor(), variant, field_id, true);
        ST *key = Create_tmp_sym(MTYPE_To_TY(MTYPE_I4), ".ctor.cleanup", srcpos);
        Add_constructor_cleanup(cleanup_type, ST_st_idx(key), cleanup);
      }
      else if (emit_exceptions && member && cleanup_type->isConstantArrayType()) {
        if (WN *cleanup = Destroy_member_array(member, true, field_id)) {
          ST *key = Create_tmp_sym(MTYPE_To_TY(MTYPE_I4), ".ctor.cleanup", srcpos);
          Add_constructor_cleanup(cleanup_type, ST_st_idx(key), cleanup);
        }
      }
      WN *temporary_cleanup = WN_CreateBlock();
      stmt_bldr.pop_dtor_for_copy_ctor_stack(temporary_cleanup);
      if (!WN_block_empty(temporary_cleanup))
        WN_INSERT_BlockLast(body, temporary_cleanup);
    }
    // initial vtable field
    if (!handle_vtable &&
        _builder->DeclBuilder().HasVTable(record_decl)) {
      EmitVTableFieldInitialization(body, record_decl);
    }
  }

#if 0
  // clean captured field map
  _builder->LambdaHelper().CleanCapFld();
  if(record_decl && record_decl->isLambda()) {
    // process capture list here
    CXXRecordDecl::field_iterator cur_fld = record_decl->field_begin();
    CXXRecordDecl::capture_const_iterator cur_cap = record_decl->captures_begin();
    for ( ; cur_fld != record_decl->field_end(); ++cur_fld, ++cur_cap) {
      if (cur_cap->capturesVariable())
        _builder->LambdaHelper().AddCapFld(cur_cap->getCapturedVar(), *cur_fld);
      else if(cur_cap->capturesThis())
        _builder->LambdaHelper().AddCapFld(record_decl, *cur_fld);
    }
    Is_True(cur_fld == record_decl->field_end() &&
            cur_cap == record_decl->captures_end(), ("Lambda Fld/Var mismatch"));
    _builder->LambdaHelper().SetLambdaPhase(IN_LAMBDA_BODY);
  }
  else {
    _builder->LambdaHelper().SetLambdaPhase(NOT_IN_LAMBDA);
  }
#endif

  // The deleting destructor (D0): the complete destructor, then the
  // class's operator delete (Itanium C++ ABI 5.1.4), as Clang makes it.
  bool deleting = append_this && isa<CXXDestructorDecl>(decl) &&
                  gd.getDtorType() == CXXDtorType::Dtor_Deleting;
  if (deleting) {
    const CXXDestructorDecl *dd = cast<CXXDestructorDecl>(decl);
    WN *d1 = EmitDestructorCall(dd, CXXDtorType::Dtor_Complete, 0);
    if (d1)
      WN_INSERT_BlockLast(body, d1);
    if (const FunctionDecl *od = dd->getOperatorDelete()) {
      ST_IDX od_st = _builder->Get_func_st(od);
      ST_IDX this_st = _builder->Scope().Get_this();
      UINT nparm = od->getNumParams() >= 2 ? 2 : 1;
      WN *call = WN_Create(OPR_CALL, MTYPE_V, MTYPE_V, nparm);
      WN_st_idx(call) = od_st;
      WN_Set_Call_Default_Flags(call);
      WN_Set_Linenum(call, SetSrcPos(getEndLocation(decl)));
      TY_IDX vp_ty = Make_Pointer_Type(MTYPE_To_TY(MTYPE_V));
      WN_kid(call, 0) = WGEN_CreateParm(Pointer_Mtype,
                          WN_Ldid(Pointer_Mtype, 0, ST_ptr(this_st),
                                  ST_type(this_st)), vp_ty);
      if (nparm == 2) {   // operator delete(void *, size_t)
        INT64 size = _builder->Context()->getTypeSizeInChars(
                       _builder->Context()->getRecordType(record_decl))
                       .getQuantity();
        TY_IDX size_ty = _builder->TB().ConvertType(od->getParamDecl(1)->getType());
        TYPE_ID size_mtype = TY_mtype(size_ty);
        WN_kid(call, 1) = WGEN_CreateParm(size_mtype, WN_Intconst(size_mtype, size), size_ty);
      }
      WN_INSERT_BlockLast(body, call);
    }
  }

  // load vtable ptr if necessary
  if (!deleting && append_this && isa<CXXDestructorDecl>(decl) &&
      _builder->DeclBuilder().HasVTable(record_decl)) {
    EmitVTableFieldInitialization(body, record_decl);
  }

  // expand body
  if (deleting)
    ;
  else if (method && method->isLambdaStaticInvoker())
    EmitLambdaInvoker(method, body, args, srcpos);
  else if (Stmt *stmt = decl->getBody()) {
    WhirlStmtBuilder stmt_bldr(_builder);
    WN *ret = stmt_bldr.ConvertStmt(stmt);
    if (ret) WN_INSERT_BlockLast(body, ret); //TODO
  }
  else {
    Is_True(false, ("Other kind of func body"));
  }

  // call field's destructor in the inverted order of declaration
  if (!deleting && append_this && isa<CXXDestructorDecl>(decl)) {
    WN *dtor_ret = NULL;
    WN *dtor_blk = WhirlBlockUtil::nwBlock();
    const CXXRecordDecl *fld_decl = NULL;
    UINT32 field_id = 0;
    // call vbase's destructor if necessary
    if (gd.getDtorType() == CXXDtorType::Dtor_Complete) {
      for (const CXXBaseSpecifier &base: record_decl->vbases()) {
        field_id = _builder->TB().GetFieldIDFromDecl((const Decl*)&base);
        fld_decl = base.getType()->getAsCXXRecordDecl();
        if (fld_decl && fld_decl->hasNonTrivialDestructor() &&
            fld_decl->getDestructor()) {
          dtor_ret = EmitDestructorCall(fld_decl->getDestructor(),
                                        CXXDtorType::Dtor_Base, field_id);
          if (dtor_ret) WN_INSERT_BlockFirst(dtor_blk, dtor_ret);
        }
      }
    }
    // call base's destructor if necessary
    for (const CXXBaseSpecifier &base: record_decl->bases()) {
      if (base.isVirtual())
        continue;
      field_id = _builder->TB().GetFieldIDFromDecl((const Decl*)&base);
      fld_decl = base.getType()->getAsCXXRecordDecl();
      if (fld_decl && fld_decl->hasNonTrivialDestructor() &&
          fld_decl->getDestructor()) {
        dtor_ret = EmitDestructorCall(fld_decl->getDestructor(),
                                      CXXDtorType::Dtor_Base, field_id);
        if (dtor_ret) WN_INSERT_BlockFirst(dtor_blk, dtor_ret);
      }
    }
    // call field's destructor
    for (const FieldDecl *Field : record_decl->fields()) {
      // A union destructor only runs its user-written body. Anonymous unions
      // likewise have no member destructor for an enclosing class to invoke.
      // Named union members still call their explicitly defined destructor.
      if (record_decl->isUnion() ||
          (Field->isAnonymousStructOrUnion() && Field->getType()->isUnionType()))
        continue;
      if (Field->getType()->isConstantArrayType()) {
        dtor_ret = Destroy_member_array(Field, false);
        if (dtor_ret) WN_INSERT_BlockFirst(dtor_blk, dtor_ret);
        continue;
      }
      if (!Field->getType()->isRecordType())
        continue;
      fld_decl = Field->getType()->getAsCXXRecordDecl();
      field_id = _builder->TB().GetFieldIDFromDecl(Field);
      if (fld_decl && fld_decl->hasNonTrivialDestructor() &&
          fld_decl->getDestructor()) {
        dtor_ret = EmitDestructorCall(fld_decl->getDestructor(),
                                      CXXDtorType::Dtor_Complete, field_id);
        if (dtor_ret) WN_INSERT_BlockFirst(dtor_blk, dtor_ret);
      }
    }
    if (dtor_blk) WN_INSERT_BlockLast(body, dtor_blk);
    WhirlBlockUtil::popCurrentBlock();
  }
  // Insert a RETURN if it does not exist; reaching the end of main
  // returns 0 (C++ [basic.start.main], C99 5.1.2.2.3)
  WN *wn = WN_last(body);
  if (wn == NULL || WN_operator(wn) != OPR_RETURN &&
      WN_operator(wn) != OPR_RETURN_VAL) {
    const FunctionDecl *fd = dyn_cast<FunctionDecl>(decl);
    if (fd && fd->isMain() && fd->getReturnType()->isIntegerType()) {
      WN *ret0 = WN_CreateReturn_Val(OPR_RETURN_VAL, MTYPE_I4, MTYPE_V,
                                     WN_Intconst(MTYPE_I4, 0));
      WN_Set_Linenum(ret0, SetSrcPos(getEndLocation(decl)));
      WN_INSERT_BlockLast(body, ret0);
    }
    else
      WN_INSERT_BlockLast(body,
                          WGEN_CreateReturn(SetSrcPos(getEndLocation(decl))));
  }

  if (_builder->Lang_CPP()) {
    WhirlStmtBuilder stmt_bldr(_builder);
    stmt_bldr.Do_handlers();
    if (emit_exceptions)
      stmt_bldr.Build_eh_type_info();
  }

  WhirlBlockUtil::popCurrentBlock();

  // reset must_inline if we have set the PU no_inline
  if (PU_no_inline(Get_Current_PU()))
    Clear_PU_must_inline(Get_Current_PU());

  Is_True(pu_tree != NULL,
          ("invalid pu tree"));
  DBG_VERIFY_WHIRL_IR(pu_tree);
  Is_True(_builder->Scope().CurrentDecl() == decl,
          ("invalid scope"));
  Set_PU_Info_tree_ptr (pu_info, pu_tree);
  //Set_PU_Info_pu_dst(pu_info, _builder->Scope().CurrentDst());
  Set_PU_Info_state (pu_info, WT_SYMTAB, Subsect_InMem);
  Set_PU_Info_state (pu_info, WT_TREE, Subsect_InMem);
  
  _builder->AddPUInfo(pu_info);
  
  Write_PU_Info(pu_info);
  Begin_constructor_cleanups(false);
  return pu_info;
}

// Clang leaves the function that a captureless lambda converts to empty.  It
// calls the lambda's operator() with its own arguments, as they came in.
void
WhirlFuncBuilder::EmitLambdaInvoker(const CXXMethodDecl *invoker, WN *body,
                                    const std::vector<std::pair<WN *, TY_IDX> > &args,
                                    SRCPOS srcpos) {
  const CXXRecordDecl *lambda = invoker->getParent();
  const CXXMethodDecl *call_op = lambda->getLambdaCallOperator();
  if (lambda->isGenericLambda()) {
    // the operator() with the same template arguments
    const TemplateArgumentList *targs = invoker->getTemplateSpecializationArgs();
    void *pos = NULL;
    FunctionDecl *spec = call_op->getDescribedFunctionTemplate()
                           ->findSpecialization(targs->asArray(), pos);
    FmtAssert(spec != NULL, ("no operator() for this lambda conversion"));
    call_op = cast<CXXMethodDecl>(spec);
  }
  FmtAssert(!invoker->isVariadic(),
            ("lambda conversion to a variadic function is not supported"));

  TY_IDX return_ty = _builder->TB().ConvertType(invoker->getReturnType());
  const bool memory_result = TY_return_in_mem(return_ty);
  UINT i = 0;
  WN *call = WN_Create(OPR_CALL, memory_result ? MTYPE_V : TY_mtype(return_ty),
                       MTYPE_V, args.size() + 1 + memory_result);
  WN_Set_Linenum(call, srcpos);
  WN_st_idx(call) = _builder->Get_func_st(call_op);
  WN_Set_Call_Default_Flags(call);
  if (!_builder->DeclBuilder().Call_nothrow(call_op))
    Mark_call_region(call);

  if (memory_result) {
    ST *result = ST_ptr(_builder->Scope().Get_return_object());
    WN_kid(call, i++) = WGEN_CreateParm(Pointer_Mtype,
        WN_Ldid(Pointer_Mtype, 0, result, ST_type(result)), ST_type(result));
  }
  // nothing is captured, so operator() does not use its object
  TY_IDX lambda_ty = _builder->TB().ConvertType(lambda->getTypeForDecl());
  WN_kid(call, i++) = WGEN_CreateParm(Pointer_Mtype,
      WN_Intconst(Pointer_Mtype, 0), Make_Pointer_Type(lambda_ty));
  for (size_t k = 0; k < args.size(); ++k) {
    TY_IDX ty = args[k].second;
    WN_kid(call, i++) = WGEN_CreateParm(Mtype_comparison(TY_mtype(ty)),
                                        WN_COPY_Tree(args[k].first), ty);
  }

  WN *ret;
  if (memory_result || invoker->getReturnType()->isVoidType()) {
    WN_INSERT_BlockLast(body, call);
    ret = WN_CreateReturn();
  } else {
    TYPE_ID mtype = TY_mtype(return_ty);
    WN *blk = WN_CreateBlock();
    WN_INSERT_BlockLast(blk, call);
    ret = WN_CreateReturn_Val(OPR_RETURN_VAL, mtype, MTYPE_V,
        WGEN_CreateComma(Mtype_comparison(mtype), blk,
                         WN_Ldid(mtype, -1, Return_Val_Preg, return_ty)));
  }
  WN_Set_Linenum(ret, srcpos);
  WN_INSERT_BlockLast(body, ret);
}

// Append to block the adjustment that a thunk makes to the pointer in
// ptr_st: to its this-pointer (adjust_this) or to its result. Each can have
// a fixed part and a part that is read from the object's vtable.
void
WhirlFuncBuilder::EmitAdjustThunk(WN *block, ST *ptr_st, const ThunkInfo &thunk_info,
                                  BOOL adjust_this) {
  const TY_IDX ptr_ty = ST_type(ptr_st);
  const TYPE_ID ptr_mtype = TY_mtype(ptr_ty);
  const TYPE_ID word = _builder->TB().GetUIntPtrMType();
  const TY_IDX word_ty = MTYPE_To_TY(word);
  const INT64 fixed = adjust_this ? thunk_info.This.NonVirtual
                                  : thunk_info.Return.NonVirtual;
  const INT64 slot = adjust_this ? thunk_info.This.Virtual.Itanium.VCallOffsetOffset
                                 : thunk_info.Return.Virtual.Itanium.VBaseOffsetOffset;

  // The fixed part comes first for this, and last for the result.
  for (INT step = 0; step < 2; step++) {
    WN *adjust;
    if ((step == 0) == (adjust_this != FALSE)) {
      if (fixed == 0) continue;
      adjust = WN_Intconst(ptr_mtype, fixed);
    } else {
      if (slot == 0) continue;
      WN *vptr = WN_Iload(word, 0, word_ty, WN_Ldid(ptr_mtype, 0, ptr_st, ptr_ty));
      adjust = WN_Iload(word, slot, word_ty, vptr);
    }
    WN *store = WN_Stid(ptr_mtype, 0, ptr_st, ptr_ty,
                        WN_Add(ptr_mtype, WN_Ldid(ptr_mtype, 0, ptr_st, ptr_ty), adjust));
    WN_Set_Linenum(store, GetSrcPos());
    WN_INSERT_BlockLast(block, store);
  }
}

PU_Info *
WhirlFuncBuilder::EmitThunkFunction(const clang::ThunkInfo &ti, ST_IDX st_idx) {
  Is_True(!ti.isEmpty() && ti.Method, ("invalid ThunkInfo"));
  const GlobalDecl gd = GlobalDecl::getFromOpaquePtr((void*)ti.Method);
  const FunctionDecl *decl = cast<FunctionDecl>(gd.getDecl());
  Is_True(decl != NULL &&
          (isa<CXXMethodDecl>(decl) || isa<CXXDestructorDecl>(decl)),
          ("invalid decl"));
  Is_True(_builder->Scope().CurrentDecl() == decl,
          ("invalid scope"));

  if (!decl->doesThisDeclarationHaveABody()) {
    return NULL;
  }
  // adjust export calss when we have body,
  // the body may not generated by ast when
  // symbol created
  if(ST_sclass(ST_ptr(st_idx)) != SCLASS_TEXT) {
    Set_ST_sclass(ST_ptr(st_idx), SCLASS_TEXT);
    // A declaration seen first had only its explicit visibility.
    if (ST_export(ST_ptr(st_idx)) == EXPORT_PREEMPTIBLE)
      Set_ST_export(ST_ptr(st_idx),
                    _builder->SB().VisibilityExport(decl, true));
  }

  _builder->SB().SetFunctionDefinitionLinkage(st_idx, decl);

  // get the parent Decl CXXRecordDecl
  const CXXRecordDecl *record_decl = NULL;
  ST *this_st;
  TY_IDX this_ty;
  if (isa<CXXDestructorDecl>(decl)) {
    const CXXDestructorDecl *dtor = cast<CXXDestructorDecl>(decl);
    record_decl = dtor->getParent();
  } else if (isa<CXXMethodDecl>(decl)) {
    const CXXMethodDecl *md = cast<CXXMethodDecl>(decl);
    record_decl = md->getParent();
  }
  // get srcpos from record_decl
  SRCPOS srcpos = SetSrcPos(getLocation(record_decl));

  UINT i = 0;
  CreateLocalSymtab(st_idx);
  PU_Info *pu_info = CreatePUInfo(st_idx);
  DST_INFO_IDX func_dst = _builder->DstBuilder().CreateDstForFunc(st_idx, MTYPE_To_TY(MTYPE_V));
  _builder->Scope().SetCurrentDst(func_dst);
  Set_PU_Info_pu_dst(pu_info, func_dst);
  WN *pu_tree = NULL;

  if (_builder->Lang_CPP() && emit_exceptions)
    Setup_entry_for_eh();

  // create entry
  WN *body = WhirlBlockUtil::nwBlock();
  WN *pragma = WN_CreatePragma(WN_PRAGMA_PREAMBLE_END, (ST_IDX)0, 0, 0);
  WN_INSERT_BlockLast(body, pragma);
  WN_Set_Linenum(pragma, srcpos);
  WN_Set_Linenum(body, srcpos);

  TY_IDX return_ty = _builder->TB().ConvertType(decl->getReturnType());
  const bool memory_result = TY_return_in_mem(return_ty);
  UINT num_of_param = decl->getNumParams() + 1 + memory_result;
  pu_tree = WN_CreateEntry(num_of_param, st_idx, body, NULL, NULL);
  ST *result_pointer = NULL;
  if (memory_result) {
    result_pointer = New_ST(_builder->Scope().CurrentSymtab());
    ST_Init(result_pointer, Save_Str(".return_object"), CLASS_VAR, SCLASS_FORMAL,
            EXPORT_LOCAL, Make_Pointer_Type(return_ty));
    Set_ST_is_value_parm(result_pointer);
    WN_formal(pu_tree, i++) = WN_CreateIdname(0, result_pointer);
  }
  WN_Set_Linenum(pu_tree, srcpos);

  // create the fake first parm .arg0 (this ptr)
  this_ty = _builder->TB().ConvertType(record_decl->getTypeForDecl());
  Is_True(TY_kind(this_ty) == KIND_STRUCT, ("invalid ty"));
  SYMTAB_IDX symtab = _builder->Scope().CurrentSymtab();
  Is_True(symtab > GLOBAL_SYMTAB,
          ("invalid scope for function param"));
  this_st = New_ST(symtab);
  STR_IDX str_idx = Save_Str(".arg0");
  ST_Init(this_st, str_idx, CLASS_VAR,
          SCLASS_FORMAL, EXPORT_LOCAL,
          Make_Pointer_Type(this_ty));
  Set_ST_is_value_parm(this_st);

  WN_formal(pu_tree, i) = WN_CreateIdname(0, this_st);
  i++;
  ST_IDX real_st = _builder->SB().GetST(decl);
  Is_True(real_st, ("bad thunk st"));

  WN *ldid_wn = WN_Ldid(TY_mtype(ST_type(this_st)), 0,
                        this_st, ST_type(this_st));

  // adjust *this, get offset from ThunkInfo
  EmitAdjustThunk(body, this_st, ti, TRUE);

  // generate call wn
  WN *call_wn = WN_Create(OPR_CALL, memory_result ? MTYPE_V : TY_mtype(return_ty),
                          MTYPE_V, num_of_param);
  WN_Set_Linenum(call_wn, srcpos);
  WN_st_idx(call_wn) = real_st;
  WN_Set_Call_Default_Flags(call_wn);
  if (!_builder->DeclBuilder().Call_nothrow(decl))
    Mark_call_region(call_wn);

  // first parm
  TY_IDX parm_ty = WN_type(ldid_wn);
  WN *parm_first = WGEN_CreateParm(TY_mtype(parm_ty),
                                   WN_COPY_Tree(ldid_wn), parm_ty);
  if (memory_result)
    WN_kid(call_wn, 0) = WGEN_CreateParm(Pointer_Mtype,
        WN_Ldid(Pointer_Mtype, 0, result_pointer, ST_type(result_pointer)), ST_type(result_pointer));
  WN_kid(call_wn, memory_result ? 1 : 0) = parm_first;

  // formal list
  for (i; i < num_of_param; ++i) {
    UINT real_parm = i - 1 - memory_result;
    const ParmVarDecl *parm = decl->getParamDecl(real_parm);
    TY_IDX fst_ty = _builder->TB().ConvertType(parm->getType());
    ST *fst = New_ST(symtab);
    ST_Init(fst, Save_Str2i(".arg", "", i),
            CLASS_VAR, SCLASS_FORMAL, EXPORT_LOCAL,
            fst_ty);
    ST_IDX fst_idx = ST_st_idx(fst);
    WN_formal(pu_tree, i) = WN_CreateIdname(0, fst_idx);
    WN *ldid = WN_Ldid(TY_mtype(fst_ty), 0, fst_idx, fst_ty);
    WN *parm_wn = WGEN_CreateParm(Mtype_comparison(TY_mtype(fst_ty)),
                                  ldid, fst_ty);
    WN_kid(call_wn, i) = parm_wn;
  }

  // insert return WN at last
  WN *return_wn;
  if (memory_result || decl->getReturnType()->isVoidType()) {
    WN_INSERT_BlockLast(body, call_wn);
    return_wn = WN_CreateReturn();
  } else {
    TYPE_ID ret_mtype = TY_mtype(return_ty);
    WN *blk = WN_CreateBlock();
    WN_INSERT_BlockLast(blk, call_wn);
    WN *ret = WN_Ldid(ret_mtype, -1, Return_Val_Preg, return_ty);
    WN *wn = WGEN_CreateComma(Mtype_comparison(ret_mtype), blk, ret);

    if (!ti.Return.isEmpty()) {
      // adjust the return result
      TY_IDX ret_type = MTYPE_To_TY(ret_mtype);
      ST *ret_st = Gen_Temp_Symbol(ret_type, "__thunk_base");
      wn = WN_Stid (ret_mtype, 0, ret_st, ret_type, wn);
      WN_INSERT_BlockLast(body, wn);
      WN_Set_Linenum(wn, srcpos);
      if (decl->getReturnType()->isPointerType()) {
        // a null pointer stays null
        WN *test = WN_NE(ret_mtype,
                         WN_Ldid(ret_mtype, 0, ret_st, ret_type),
                         WN_Intconst(ret_mtype, 0));
        WN *then_block = WN_CreateBlock();
        EmitAdjustThunk(then_block, ret_st, ti, FALSE);
        WN *if_stmt = WN_CreateIf(test, then_block, WN_CreateBlock());
        WN_INSERT_BlockLast(body, if_stmt);
        WN_Set_Linenum(if_stmt, srcpos);
      } else {
        EmitAdjustThunk(body, ret_st, ti, FALSE);
      }
      wn = WN_Ldid(ret_mtype, 0, ret_st, ret_type);
    }
    return_wn = WN_CreateReturn_Val(OPR_RETURN_VAL, ret_mtype,
                                    MTYPE_V, wn);
  }
  WN_INSERT_BlockLast(body, return_wn);
  WN_Set_Linenum(return_wn, srcpos);
  WhirlBlockUtil::popCurrentBlock();

  Is_True(pu_tree != NULL,
          ("invalid pu tree"));
  DBG_VERIFY_WHIRL_IR(pu_tree);
  Is_True(_builder->Scope().CurrentDecl() == decl,
          ("invalid scope"));
  Set_PU_Info_tree_ptr (pu_info, pu_tree);
  Set_PU_Info_state (pu_info, WT_SYMTAB, Subsect_InMem);
  Set_PU_Info_state (pu_info, WT_TREE, Subsect_InMem);

  _builder->AddPUInfo(pu_info);

  Write_PU_Info(pu_info);

  return pu_info;
}


}
