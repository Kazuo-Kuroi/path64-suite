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

#include "c2w_target.h"
#include "c2w_sym.h"
#include "c2w_builder.h"
#include "c2w_tracer.h"
#include <stdio.h>

// clang header files
#include "clanginc.h"
#include <clang/AST/VTableBuilder.h>

using namespace clang;

// open64 header files
#include "open64inc.h"

namespace wgen {

// specific functions which should not be inlined
#define NOINLINE_FUNC_MAX 20
const char *_noinline_func[NOINLINE_FUNC_MAX] = {
  "_Znwm", // operator new
  "_ZNSt3__123mersenne_twister_engineImLm32ELm624ELm397ELm31ELm2567483615ELm11ELm4294967295ELm7ELm2636928640ELm15ELm4022730752ELm18ELm1812433253EEC1Em", // mersenne_twister_engine
  "_ZNSt3__1lsINS_11char_traitsIcEEEERNS_13basic_ostreamIcT_EES6_PKc" // basic_ostream
};

static inline StringRef getDeclName(const clang::NamedDecl *decl) {
  if (decl->getIdentifier()) {
    return decl->getIdentifier()->getName();
  }
  return StringRef("annomous.");
}

// Gen mangled VTT name: return STR_IDX from given decl
ST_IDX
VTTSymConverter::Convert(const clang::CXXRecordDecl *decl) {
  ASTContext *ast_c = B()->Context();
  ItaniumMangleContext *mangle_c = cast<ItaniumMangleContext>(B()->MangleContext());
  Is_True(mangle_c != NULL, ("just support Itanium abi for creating vtable."));
  SmallString<256> name;
  llvm::raw_svector_ostream out(name);
  mangle_c->mangleCXXVTT(decl, out);

  ST *st = New_ST(GLOBAL_SYMTAB);
  TY_IDX ty_idx = B()->TB().ConvertVTTType(decl);
  ST_Init (st, Save_Str(out.str().str().c_str()),
           CLASS_VAR, SCLASS_DGLOBAL,
           EXPORT_PREEMPTIBLE, ty_idx);
  Set_ST_is_const_var(st);
  Set_ST_is_weak_symbol(st);
  if (!decl->isExternallyVisible())
    WhirlSymBuilder::SetInternalLinkage(st);

  SRCPOS spos = B()->SetSrcPos(decl->getLocation());
  Set_ST_Srcpos(*st, spos);

  return ST_st_idx(st);
}

ST_IDX VTableSymConverter::Convert(const clang::CXXRecordDecl *decl) {
  ASTContext *ast_c = B()->Context();
  ItaniumMangleContext *mangle_c = cast<ItaniumMangleContext>(B()->MangleContext());
  Is_True(mangle_c != NULL, ("just support Itanium abi for creating vtable."));
  SmallString<256> name;
  llvm::raw_svector_ostream o(name);
  mangle_c->mangleCXXVTable(decl, o);
#if 0
  ItaniumVTableContext *vtable_c = cast<ItaniumVTableContext>(ast_c->getVTableContext());
  const VTableLayout &layout = vtable_c->getVTableLayout(decl);
#endif
  ST *st = New_ST(GLOBAL_SYMTAB);
  TY_IDX ty_idx = B()->TB().ConvertVTableType(decl);
  ST_Init (st, Save_Str(o.str().str().c_str()), CLASS_VAR, SCLASS_EXTERN, EXPORT_PREEMPTIBLE, ty_idx);
  Set_ST_is_vtable(st);
  Set_ST_is_const_var(st);
  Set_ST_is_weak_symbol(st);

  SRCPOS spos = B()->SetSrcPos(decl->getLocation());
  Set_ST_Srcpos(*st, spos);

  return ST_st_idx(st);
}

WhirlSymBuilder::WhirlSymBuilder(WhirlBuilder *builder)
  : _vsc(builder), _vttsc(builder), _builder(builder) {
}

WhirlSymBuilder::~WhirlSymBuilder() {
}

void
WhirlSymBuilder::Initialize() {
  TRACE_FUNC();
}

void
WhirlSymBuilder::Finalize() {
  TRACE_FUNC();
}

ST_EXPORT
WhirlSymBuilder::VisibilityExport(const NamedDecl *decl, bool definition) {
  LinkageInfo lv = decl->getLinkageAndVisibility();
  if (!definition && !lv.isVisibilityExplicit())
    return EXPORT_PREEMPTIBLE;
  switch (lv.getVisibility()) {
    case HiddenVisibility:
      return EXPORT_HIDDEN;
    case ProtectedVisibility:
      return EXPORT_PROTECTED;
    default:
      return EXPORT_PREEMPTIBLE;
  }
}

void
WhirlSymBuilder::SetInternalLinkage(ST *st) {
  Set_ST_sclass(st, SCLASS_FSTATIC);
  Set_ST_export(st, EXPORT_LOCAL);
  Clear_ST_is_weak_symbol(st);
}

void
WhirlSymBuilder::SetFunctionDefinitionLinkage(ST_IDX symbol, const FunctionDecl *decl) {
  if (!_builder->Lang_CPP())
    return;
  GVALinkage linkage = _builder->Context()->GetGVALinkageForFunction(decl);
  // A member of an "extern template" is defined in another file; this body
  // is only for inlining. (It may not have existed when the symbol was made.)
  if (linkage == GVA_AvailableExternally) {
    Set_PU_is_extern_inline(Pu_Table[ST_pu(ST_ptr(symbol))]);
    Set_ST_export(ST_ptr(symbol), VisibilityExport(decl, true));
  }
  if (linkage == GVA_DiscardableODR || linkage == GVA_StrongODR) {
    Set_ST_is_weak_symbol(ST_ptr(symbol));
    Set_ST_export(ST_ptr(symbol), VisibilityExport(decl, true));
  }
}

bool
WhirlSymBuilder::IsCommonVar(const VarDecl *decl) {
  // Clang's isVarDeclStrongDefinition, for C (C++ has no tentative
  // definitions): a file-scope definition with no initializer and no
  // storage class, unless -fno-common, a section, TLS or weak says
  // otherwise.
  if (!_builder->Lang_C() || !decl->isFileVarDecl() ||
      decl->getStorageClass() != SC_None || decl->hasExternalStorage() ||
      decl->getAnyInitializer() != NULL)
    return false;
  if ((C2W_No_Common || decl->hasAttr<NoCommonAttr>()) &&
      !decl->hasAttr<CommonAttr>())
    return false;
  if (decl->hasAttr<SectionAttr>() || decl->getTLSKind() != VarDecl::TLS_None ||
      decl->hasAttr<WeakAttr>() || decl->hasAttr<WeakImportAttr>())
    return false;
  return true;
}

ST_EXPORT
WhirlSymBuilder::ExportClass(const FunctionDecl *decl) {
  if (decl->isExternallyVisible()) {
    // C++: inline functions, functions defined in class and implicit
    // instantiations are INTERNAL. (In C an inline function with
    // external linkage is an ordinary external definition, or not
    // emitted at all.)
    if (_builder->Lang_CPP() &&
        (decl->isInlineSpecified() ||
         (isa<CXXMethodDecl>(decl) && cast<CXXMethodDecl>(decl)->hasInlineBody()) ||
         decl->getTemplateSpecializationKind() == TSK_ImplicitInstantiation))
      return EXPORT_INTERNAL;
    return VisibilityExport(decl, decl->isDefined());
  } else {
    return EXPORT_LOCAL;
  }
}

ST_IDX
WhirlSymBuilder::ConvertFunction(const FunctionDecl *decl,
                                 STR_IDX mangled_name, FUNC_KIND kind) {
  SYMTAB_IDX symtab = _builder->Scope().CurrentSymtab();

  // No need to check symtab here for nested function decl,
  // since decl may didn't be handled before, because it has no body.

  STR_IDX str_idx;
  // mangled name exist for thunk function name
  if (mangled_name) {
    str_idx = mangled_name;
  } else {
    llvm::StringRef name = getDeclName(decl);
    if (decl->getBuiltinID() && name.startswith("__builtin_"))
      name = name.slice(sizeof("__builtin_") - 1, StringRef::npos);
    str_idx = _builder->DeclBuilder().ConvertName(decl, name);
  }

  // for function, ty_idx is pu_idx, if it's 0, create a new PU entry
  TY_IDX ty_idx;

  // FIXME: confused, why create pu in here?
  PU_IDX pu_idx;
  PU &pu = New_PU(pu_idx);

  TY_IDX pu_ty_idx;
  // C++ Method decl has implicit this, which should always be args[0].
  if (isa<CXXMethodDecl>(decl) &&
      !(cast<CXXMethodDecl>(decl)->isStatic())) {
    const clang::Type *record_type = cast<CXXMethodDecl>(decl)->getParent()->getTypeForDecl();
    pu_ty_idx = _builder->TB().ConvertType(decl->getType().getTypePtr(), FALSE, record_type);
  } else {
    pu_ty_idx = _builder->TB().ConvertType(decl->getType());
  }

  PU_Init(pu, pu_ty_idx, GLOBAL_SYMTAB + 1);
  if (_builder->Lang_C())
    Set_PU_c_lang(pu);
  else if (_builder->Lang_CPP())
    Set_PU_cxx_lang(pu);
  else
    Is_True(false, ("unknown language"));

  // Clang 4.0 only answers this for a definition (it asserts on an
  // inline function that is declared but has no body yet).
  GVALinkage linkage = GVA_StrongExternal;
  {
    const FunctionDecl *def = NULL;
    if (decl->doesThisDeclarationHaveABody())
      linkage = _builder->Context()->GetGVALinkageForFunction(decl);
    else if (decl->hasBody(def) && def->doesThisDeclarationHaveABody())
      linkage = _builder->Context()->GetGVALinkageForFunction(def);
  }
  BOOL hasAliasAttr = decl->hasAttr<AliasAttr>();
  BOOL hasInlineAttr = decl->hasAttr<AlwaysInlineAttr>();
  if (decl->isInlineSpecified() || decl->isInlined() || hasInlineAttr ||
      (decl->getStorageClass() == SC_Static)) {
    Set_PU_is_inline_function(pu);
    Set_PU_is_marked_inline(pu);
    if (linkage == GVA_AvailableExternally) {
      Set_PU_is_extern_inline(pu);
      // As wgen (its bug 2218): the body exists only for inlining, so
      // above -O0 make sure it is inlined rather than called.
      if (Opt_Level > 0)
        Set_PU_must_inline(pu);
    }
  }
  // As wgen: an instance of a template may be inlined, and counts as declared
  // inline if the template is. Clang does not copy that to the instance of a
  // member that is only declared inline where it is defined, outside its class.
  else if (decl->getTemplateSpecializationKind() == TSK_ImplicitInstantiation ||
           decl->getTemplateSpecializationKind() ==
             TSK_ExplicitInstantiationDefinition) {
    Set_PU_is_inline_function(pu);
    if (const FunctionDecl *pattern = decl->getTemplateInstantiationPattern()) {
      for (const FunctionDecl *redecl : pattern->redecls()) {
        if (redecl->isInlined()) {
          Set_PU_is_marked_inline(pu);
          break;
        }
      }
    }
  }

  if (decl->isMain()) {
    Set_PU_is_mainpu(pu);
    Set_PU_no_inline(pu);
  }

  if (kind == FUNC_CTOR)
    Set_PU_is_constructor(pu);

  ty_idx = (TY_IDX) pu_idx;
  ST *st = New_ST(GLOBAL_SYMTAB);
  ST_EXPORT st_exp = ExportClass(decl);

  BOOL isDefined = decl->isDefined();
  if (decl->getTemplateSpecializationInfo() != NULL) {
    isDefined = TRUE;
  }
  if (hasAliasAttr) {
    isDefined = FALSE;
    st_exp = EXPORT_PREEMPTIBLE;
  }
  if (hasInlineAttr) {
    Set_PU_must_inline(pu);
  }
  if (st_exp != EXPORT_LOCAL &&
      (linkage == GVA_DiscardableODR || linkage == GVA_StrongODR)) {
    // set export class to LOCAL so it can be deleted in inliner after inlining
    st_exp = EXPORT_LOCAL;
    Set_ST_is_odr(st);
  }

  // The linker may choose a different definition of a function that the user
  // made weak. (Other functions are weak only to merge their equivalent
  // copies, and can be inlined.)
  if (decl->hasAttr<NoInlineAttr>() || decl->hasAttr<WeakAttr>()) {
    Clear_PU_must_inline(pu);
    Set_PU_no_inline(pu);
  }

  // set no inline flag for specific functions
  for (int j = 0; j < NOINLINE_FUNC_MAX; j++) {
    const char *func_name = _noinline_func[j];
    if (!func_name)
      break;
    if (!strcmp(func_name, Index_To_Str(str_idx))) {
      Clear_PU_must_inline(pu);
      Set_PU_no_inline(pu);
      break;
    }
  }

  ST_Init(st, str_idx, CLASS_FUNC,
          isDefined ? SCLASS_TEXT : SCLASS_EXTERN,
          st_exp, ty_idx);
  if (kind == FUNC_THUNK) {
    Set_PU_is_thunk(pu);
  }

  // set weak
  const NamedDecl *named_decl = dyn_cast<NamedDecl>(decl);
  Is_True(named_decl != NULL, ("decl is not NamedDecl"));
  // (An alias is weak only if declared so; see WhirlDeclBuilder::Finalize.)
  if (named_decl->hasAttr<WeakAttr>() ||
      named_decl->isWeakImported())
    Set_ST_is_weak_symbol(st);

  return ST_st_idx(st);
}

ST_IDX
WhirlSymBuilder::ConvertParmVar(const ParmVarDecl *decl) {
  SYMTAB_IDX symtab = _builder->Scope().CurrentSymtab();
  Is_True(symtab > GLOBAL_SYMTAB,
          ("invalid scope for function param"));
  Is_True(_builder->Scope().CurrentDecl() != NULL &&
          (isa<FunctionDecl>(_builder->Scope().CurrentDecl())),
          ("invalid scope for function param"));
  ST *st = New_ST(symtab);
  STR_IDX str_idx = _builder->DeclBuilder().ConvertName(decl, getDeclName(decl));
  TY_IDX ty_idx = _builder->TB().ConvertType(decl->getType());
  if (WhirlTypeBuilder::IsIndirectArgument(decl->getType()))
    ty_idx = Make_Pointer_Type(ty_idx);
  ST_Init(st, str_idx, CLASS_VAR, SCLASS_FORMAL, EXPORT_LOCAL, ty_idx);
  Set_ST_is_value_parm(st);
  return ST_st_idx(st);
}

// Whether the function has a lambda or a local class.
static bool
Has_local_class(const DeclContext *func) {
  if (func != NULL)
    for (const Decl *member : func->decls())
      if (isa<CXXRecordDecl>(member))
        return true;
  return false;
}

ST_IDX
WhirlSymBuilder::ConvertVar(const VarDecl *decl) {
  GVALinkage linkage = _builder->Context()->GetGVALinkageForVariable(decl);
  const bool odr = linkage == GVA_DiscardableODR || linkage == GVA_StrongODR;
  ST_SCLASS sclass;
  ST_EXPORT eclass = EXPORT_PREEMPTIBLE;
  SYMTAB_IDX symtab = _builder->Scope().CurrentSymtab();
  STR_IDX str_idx = _builder->DeclBuilder().ConvertName(decl, getDeclName(decl));
  // (A declaration without "extern": a static member in its class, or
  // extern "C" int x; without braces.)
  if (decl->hasExternalStorage() ||
      (decl->isFileVarDecl() &&
       decl->isThisDeclarationADefinition() == VarDecl::DeclarationOnly &&
       !decl->getDefinition())) {
    sclass = SCLASS_EXTERN;
    symtab = GLOBAL_SYMTAB;
  } else {
    if (decl->isLocalVarDecl()) {
      eclass = EXPORT_LOCAL;
      symtab = CURRENT_SYMTAB;
      if (decl->isStaticLocal()) {
        sclass = odr ? SCLASS_UGLOBAL : SCLASS_PSTATIC;
        eclass = odr ? VisibilityExport(decl, true) : EXPORT_LOCAL;
        // the __tcf of an array refers to it from another function, and
        // so can a lambda or local class
        if (odr || Has_local_class(decl->getParentFunctionOrMethod()) ||
            (decl->getType()->isArrayType() &&
                    decl->getType().isDestructedType() == QualType::DK_cxx_destructor))
          symtab = GLOBAL_SYMTAB;
      } else
        sclass = SCLASS_AUTO;
    } else {
      symtab = GLOBAL_SYMTAB;
      // "static", but also const or in an unnamed namespace in C++, or a
      // static member of a class that has internal linkage itself
      if (!decl->isExternallyVisible()) {
        sclass = SCLASS_FSTATIC;
        eclass = EXPORT_LOCAL;
      } else {
        //After set INITO, set sclass to DGLOBAL
        sclass = IsCommonVar(decl) ? SCLASS_COMMON : SCLASS_UGLOBAL;
      }
    }
  }
  if (eclass != EXPORT_LOCAL)
    eclass = VisibilityExport(decl, sclass != SCLASS_EXTERN);
  ST *st = New_ST(symtab);
  TY_IDX ty_idx = _builder->TB().ConvertType(decl->getType());
  // Path64: alignment asked for on the declaration (_Alignas, alignas,
  // __attribute__((aligned))), as wgen does for DECL_USER_ALIGN. The
  // alignment is part of the TY_IDX, so this affects only this symbol.
  if (decl->hasAttr<AlignedAttr>()) {
    UINT align = _builder->Context()->getDeclAlign(decl).getQuantity();
    if (align > TY_align(ty_idx))
      Set_TY_align(ty_idx, align);
  }
  ST_Init(st, str_idx, CLASS_VAR, sclass, eclass, ty_idx);
  if (decl->hasAttr<WeakAttr>() || decl->isWeakImported())
    Set_ST_is_weak_symbol(st);
  if (odr && eclass != EXPORT_LOCAL) {
    Set_ST_is_weak_symbol(st);
    Set_ST_is_odr(st);
  }
  // register long x asm("r10"): keep the variable in this register, like wgen
  const AsmLabelAttr *label = decl->getAttr<AsmLabelAttr>();
  if (label && decl->isLocalVarDecl() && sclass == SCLASS_AUTO) {
    INT reg = AsmDecodeRegisterName(label->getLabel().str().c_str());
    PREG_NUM preg = reg >= 0 ? Map_Reg_To_Preg[reg] : -1;
    FmtAssert(preg >= 0, ("cannot map register %s", label->getLabel().str().c_str()));
    Set_TY_is_volatile(ty_idx);
    Set_ST_type(st, ty_idx);
    Set_ST_assigned_to_dedicated_preg(st);
    ST_ATTR_IDX attr_idx;
    ST_ATTR &attr = New_ST_ATTR(symtab, attr_idx);
    ST_ATTR_Init(attr, ST_st_idx(st), ST_ATTR_DEDICATED_REGISTER, preg);
  }
  _builder->DstBuilder().CreateDstForVar(decl, ST_st_idx(st));
  return ST_st_idx(st);
}

static void AddVTTParameter(ST_IDX symbol) {
  TY_IDX original = ST_pu_type(symbol);
  std::vector<TY_IDX> parameters;
  for (TYLIST_IDX index = TY_tylist(original); TYLIST_type(Tylist_Table[index]); ++index)
    parameters.push_back(TYLIST_type(Tylist_Table[index]));
  TY_IDX type;
  TY &copy = New_TY(type);
  copy = Ty_Table[original];
  TYLIST_IDX first = 0;
  for (unsigned i = 0; i < parameters.size(); ++i) {
    TYLIST_IDX index;
    Set_TYLIST_type(New_TYLIST(index), parameters[i]);
    if (!i)
      first = index;
    if (i == 1) {
      TY_IDX pointer = Make_Pointer_Type(MTYPE_To_TY(MTYPE_V));
      Set_TYLIST_type(New_TYLIST(index), Make_Pointer_Type(pointer));
    }
  }
  TYLIST_IDX end;
  Set_TYLIST_type(New_TYLIST(end), TY_IDX_ZERO);
  Set_TY_tylist(copy, first);
  Set_PU_prototype(Pu_Table[ST_pu(ST_ptr(symbol))], type);
}

ST_IDX
WhirlSymBuilder::ConvertCXXConstructor(const CXXConstructorDecl *decl, CXXCtorType ctor) {
  TRACE_FUNC();
  STR_IDX name = _builder->DeclBuilder().ConvertName(decl, ctor);
  FUNC_KIND kind = (ctor == CXXCtorType::Ctor_Complete)
                     ? FUNC_CTOR : FUNC_NORMAL;
  ST_IDX symbol = ConvertFunction(cast<FunctionDecl>(decl), name, kind);
  if (ctor == CXXCtorType::Ctor_Base && decl->getParent()->getNumVBases())
    AddVTTParameter(symbol);
  return symbol;
}

ST_IDX
WhirlSymBuilder::ConvertCXXDestructor(const CXXDestructorDecl *decl, CXXDtorType dtor) {
  TRACE_FUNC();
  STR_IDX name = _builder->DeclBuilder().ConvertName(decl, dtor);
  ST_IDX symbol = ConvertFunction(cast<FunctionDecl>(decl), name);
  if (dtor == CXXDtorType::Dtor_Base && decl->getParent()->getNumVBases())
    AddVTTParameter(symbol);
  return symbol;
}

ST_IDX
WhirlSymBuilder::ConvertCXXMethod(const CXXMethodDecl *decl) {
  TRACE_FUNC();
  return ConvertFunction(cast<FunctionDecl>(decl));
}

ST_IDX
WhirlSymBuilder::ConvertCXXConversion(const CXXConversionDecl *decl) {
  TRACE_FUNC();
  return ConvertFunction(cast<FunctionDecl>(decl));
}

ST_IDX
WhirlSymBuilder::ConvertCXXRecord(const CXXRecordDecl *decl) {
  TRACE_FUNC();
  SYMTAB_IDX symtab = _builder->Scope().CurrentSymtab();
  Is_True(symtab > GLOBAL_SYMTAB,
          ("invalid scope for function param"));
  Is_True(_builder->Scope().CurrentDecl() != NULL &&
          _builder->Scope().CurrentDecl()->getKind() == Decl::CXXRecord,
          ("invalid scope for function param"));
  ST *st = New_ST(symtab);
  STR_IDX str_idx = _builder->DeclBuilder().ConvertName(decl, getDeclName(decl));
  TY_IDX ty_idx = _builder->TB().ConvertType(decl->getTypeForDecl());
  ST_Init(st, str_idx, CLASS_VAR, SCLASS_FORMAL, EXPORT_LOCAL, ty_idx);
  Set_ST_is_value_parm(st);
  return ST_st_idx(st);
}

// emit symbol for pure virtual function
ST_IDX
WhirlSymBuilder::EmitCXXPureVirtualST() {
  TRACE_FUNC();
  TY_IDX ty_idx = _builder->TB().EmitCXXPureVirtualType();

  PU_IDX pu_idx;
  PU &pu = New_PU(pu_idx);
  TY_IDX pu_ty_idx = ty_idx;
  PU_Init(pu, pu_ty_idx, GLOBAL_SYMTAB + 1);
  Set_PU_cxx_lang(pu);
  ty_idx = (TY_IDX) pu_idx;
  ST *st = New_ST(GLOBAL_SYMTAB);
  ST_Init (st, Save_Str("__cxa_pure_virtual"), CLASS_FUNC,
           SCLASS_EXTERN, EXPORT_PREEMPTIBLE, ty_idx);
  return ST_st_idx(st);
}

ST_IDX
WhirlSymBuilder::ConvertSymbol(const NamedDecl *decl) {
  TRACE_FUNC();
  // find existing st_idx
  ST_IDX st_idx = GetST(decl);
  if (st_idx != ST_IDX_ZERO)
    return st_idx;

  // convert the decl
  switch (decl->getKind()) {
    case Decl::Function:
      st_idx = ConvertFunction(cast<FunctionDecl>(decl));
      break;
    case Decl::ParmVar:
      st_idx = ConvertParmVar(cast<ParmVarDecl>(decl));
      break;
    case Decl::Var:
    case Decl::VarTemplateSpecialization:
      st_idx = ConvertVar(cast<VarDecl>(decl));
      break;
    case Decl::CXXConstructor:
      // assume complete ctor
      st_idx = ConvertCXXConstructor(cast<CXXConstructorDecl>(decl),
                                     CXXCtorType::Ctor_Complete);
      break;
    case Decl::CXXDestructor:
      // assume complete dtor
      st_idx = ConvertCXXDestructor(cast<CXXDestructorDecl>(decl),
                                    CXXDtorType::Dtor_Complete);
      break;
    case Decl::CXXMethod:
      st_idx = ConvertCXXMethod(cast<CXXMethodDecl>(decl));
      break;
    case Decl::CXXConversion:
      st_idx = ConvertCXXConversion(cast<CXXConversionDecl>(decl));
      break;
    case Decl::CXXRecord:
      st_idx = ConvertCXXRecord(cast<CXXRecordDecl>(decl));
      break;
    default:
      st_idx = ST_IDX_ZERO;
      Is_True(false, ("unsupported decl: %s", decl->getDeclKindName()));
  }

  if (st_idx) {
    SRCPOS spos = _builder->SetSrcPos(decl->getLocation());
    Set_ST_Srcpos(*ST_ptr(st_idx), spos);
  }

  // add to map
  const Decl *canon_decl = decl->getCanonicalDecl();
  _st_map[canon_decl] = st_idx;

//    DST_INFO_IDX dst = _builder->DstBuilder().CreateDstForDecl(decl);
  
  return st_idx;
}

ST_IDX
WhirlSymBuilder::ConvertSymbol(const GlobalDecl gd) {
  TRACE_FUNC();

  // find existing st_idx
  ST_IDX st_idx = GetST(gd);
  if (st_idx != ST_IDX_ZERO)
    return st_idx;

  const Decl *decl = gd.getDecl();
  switch (decl->getKind()) {
  case Decl::CXXConstructor:
    st_idx = ConvertCXXConstructor(cast<CXXConstructorDecl>(decl),
                                   gd.getCtorType());
    break;
  case Decl::CXXDestructor:
    st_idx = ConvertCXXDestructor(cast<CXXDestructorDecl>(decl),
                                  gd.getDtorType());
    break;
  default:
    return ConvertSymbol(cast<NamedDecl>(decl));
  }

  if (st_idx) {
    SRCPOS spos = _builder->SetSrcPos(decl->getLocation());
    Set_ST_Srcpos(*ST_ptr(st_idx), spos);
  }

  // add to map
  Is_True(ST_IDX_level(st_idx) == GLOBAL_SYMTAB, ("not in global symtab"));
  decl = reinterpret_cast<const Decl *>(gd.getCanonicalDecl().getAsOpaquePtr());
  _st_map[decl] = st_idx;

  return st_idx;
}

ST_IDX
WhirlSymBuilder::ConvertThunkFunction(const NamedDecl *decl, STR_IDX mangled_name) {
  Is_True(isa<CXXMethodDecl>(decl), ("Thunk function should come from CXXMethodDecl"));
  Is_True(mangled_name != (STR_IDX)0, ("Invalid mangled name for thunk function"));

  // find existing st_idx
  ST_IDX st_idx = GetThunkST(mangled_name);
  if (st_idx != ST_IDX_ZERO)
    return st_idx;

  st_idx = ConvertFunction(cast<FunctionDecl>(decl), mangled_name,
                           FUNC_THUNK);
  _thunk_str_st_map[mangled_name] = st_idx;

  SRCPOS spos = _builder->SetSrcPos(decl->getLocation());
  Set_ST_Srcpos(*ST_ptr(st_idx), spos);
  return st_idx;
}

const ST_IDX
WhirlSymBuilder::GetThunkST(STR_IDX mangled_name) {
  THUNK_STR_ST_MAP::iterator it = _thunk_str_st_map.find(mangled_name);
  if (it != _thunk_str_st_map.end())
    return it->second;
  return (ST_IDX)0;
}

const ST_IDX
WhirlSymBuilder::GetST(const Decl *decl) {
  const Decl *canon_decl = decl->getCanonicalDecl();
  ST_IDX_MAP::iterator it = _st_map.find(canon_decl);
  if (it != _st_map.end())
    return it->second;
  return (ST_IDX)0;
}

const ST_IDX
WhirlSymBuilder::GetST(const GlobalDecl gd) {
  const Decl *decl = reinterpret_cast<const Decl *>(gd.getCanonicalDecl().getAsOpaquePtr());
  ST_IDX_MAP::iterator it = _st_map.find(decl);
  if (it != _st_map.end())
    return it->second;
  return (ST_IDX)0;
}

void
WhirlSymBuilder::RemoveLocalSymbol(SYMTAB_IDX level) {
  ST_IDX_MAP::iterator it;
  for (it = _st_map.begin(); it != _st_map.end(); ) {
    Is_True(ST_IDX_level(it->second) >= GLOBAL_SYMTAB &&
            ST_IDX_level(it->second) <= level, ("wrong level"));
    ST_IDX_MAP::iterator cur = it;
    ++ it;
    if (ST_IDX_level(cur->second) == level)
      _st_map.erase(cur);
  }
}

} // namespace wgen
