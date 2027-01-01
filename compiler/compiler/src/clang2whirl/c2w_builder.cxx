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

#pragma push_macro("KEY")
#undef KEY
#include <clang/Sema/Sema.h>
#pragma pop_macro("KEY")
#include "c2w_builder.h"
#include "c2w_sym.h"
#include "c2w_decl.h"
#include "c2w_dst.h"
#include "c2w_func.h"
#include "c2w_expr.h"
#include "c2w_misc.h"
#include "c2w_omp.h"
#include "c2w_tracer.h"

// clang header files
#include "clanginc.h"
#include "clang/AST/StmtVisitor.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Basic/Builtins.h"

using namespace clang;

// Open64 header files
#include "open64inc.h"
#include "erglob.h"
#include "flags.h"   // Process_Command_Line_Group

// the error message tables, as wgen sets them up (without them ErrMsg
// crashes)
// (the front end's erauxdesc.h, which wgen gets from its own directory;
// be/com has one of the same name for the back end)
#include "../wgen/erauxdesc.h"
#define MODULE_NAME psclang
#include "err_host.tab"
#include <unistd.h>
#include <string.h>
#include <string>
#include <vector>

// Open64 globals
INT Debug_Level = 0;
INT trace_verbose = FALSE;
BOOL TARGET_64BIT;
static Output_File *Irb_Output_File = NULL;

// Options from psclang's cc1 (cc1_main.cxx), applied in Initialize.
bool C2W_No_Common = false;
static int C2W_Opt_Level = -1;
static int C2W_Debug_Level = 0;
static std::vector<std::string> C2W_Option_Groups;

void
C2W_Set_Path64_Options(int opt_level, int debug_level, bool no_common,
                       const std::vector<std::string> &groups) {
  C2W_No_Common = no_common;
  C2W_Opt_Level = opt_level;
  C2W_Debug_Level = debug_level;
  C2W_Option_Groups = groups;
}

void
Cleanup_Files(BOOL report, BOOL delete_dotofile) {
  Set_Error_Line(ERROR_LINE_UNKNOWN);

  /* Close and delete Irb file: */
  if (Irb_Output_File != NULL) {
    WN_close_file(Irb_Output_File);
    Irb_Output_File = NULL;
  }
  if (Irb_File_Name && unlink(Irb_File_Name)) {
    if (report) ErrMsg(EC_IR_Delete, Irb_File_Name, errno);
    Irb_File_Name = NULL;
  }
  Set_Error_File(NULL);
  Set_Error_Source(NULL);
}

namespace wgen {

// InitExprChecker
// walk VarDecl's init expr and check vars and functions used in init expr
//
class InitExprChecker : public ConstStmtVisitor<InitExprChecker> {
  WhirlBuilder *_builder;
  GLOBALDECL_SET _visited;

public:
  InitExprChecker(WhirlBuilder *bldr) : _builder(bldr) { }

  void VisitStmt(const Stmt *expr) {
    // visit all chiildren by default
    for (const Stmt *child : expr->children()) {
      if (child) Visit(child);
    }
  }

  void VisitCallExpr(const CallExpr *expr) {
    const FunctionDecl *callee = expr->getDirectCallee();
    // check direct callee
    if (callee != NULL) {
      if (!callee->isTrivial() &&
          callee->getBuiltinID() != 0)
        _builder->Get_func_st(GetGlobalDecl(callee));
      if (isa<CXXMethodDecl>(callee))
        if (!(cast<CXXMethodDecl>(callee)->isTrivial()))
          _builder->Get_func_st(GetGlobalDecl(callee));
    }
    // check indirect callee
    if (const Expr *ce = expr->getCallee())
      Visit(ce);
    // visit arguments
    for (const Stmt *arg : expr->arguments()) {
      if (arg) Visit(arg);
    }
  }

  void VisitCXXConstructExpr(const CXXConstructExpr *expr) {
    const CXXConstructorDecl *ctor = expr->getConstructor();
    // check constructor
    if (!ctor->isTrivial()) {
      _builder->Get_func_st(GlobalDecl(ctor, CXXCtorType::Ctor_Complete));
    }
    const CXXRecordDecl *record = ctor->getParent();
    // check destructor
    if (record && record->hasNonTrivialDestructor() &&
        record->getDestructor())
      _builder->Get_func_st(GlobalDecl(record->getDestructor(),
                                       CXXDtorType::Dtor_Complete));
    // visit argument
    for (const Stmt *arg : expr->arguments()) {
      if (arg) Visit(arg);
    }
  }

  void VisitCXXMemberCallExpr(const CXXMemberCallExpr *expr) {

    if (_visited.find((void *)expr) != _visited.end())
      return;
    _visited.insert((void *)expr);

    // check this
    if (const Expr *e = expr->getImplicitObjectArgument())
      Visit(e);
    // check method
    if (const CXXMethodDecl *m = expr->getMethodDecl())
      _builder->Get_func_st(GetGlobalDecl(m));
    // check as CallExpr
    VisitCallExpr(expr);
  }

  void VisitDeclRefExpr(const DeclRefExpr *expr) {
    const ValueDecl *value = expr->getDecl();
    value = cast<ValueDecl>(value->getCanonicalDecl());
    if (OMP_captured_expr(value))
      return;
    // check decl
    if (isa<FunctionDecl>(value) || isa<VarDecl>(value))
      _builder->Get_decl_st(value);
  }

  void VisitCXXDefaultArgExpr(const CXXDefaultArgExpr *expr) {
    // check expr
    Visit(expr->getExpr());
  }

  void VisitInitListExpr(const InitListExpr *expr) {
    // check filler
    if (const Expr *filler = expr->getArrayFiller())
      Visit(filler);

    const CXXRecordDecl *record = expr->getType()->getAsCXXRecordDecl();
    // check destructor
    if (record && record->hasNonTrivialDestructor() &&
        record->getDestructor())
      _builder->Get_func_st(GlobalDecl(record->getDestructor(),
                                       CXXDtorType::Dtor_Complete));

    // check as Stmt
    VisitStmt(expr);
  }

  void VisitMemberExpr(const MemberExpr *expr) {
    const ValueDecl *decl = expr->getMemberDecl();
    if (isa<VarDecl>(decl)) {
      // check static member
      _builder->Get_var_st(cast<VarDecl>(decl));
    }
    else {
      // visit base
      Visit(expr->getBase());
    }
  }

  void VisitCXXDeleteExpr(const CXXDeleteExpr *expr) {
    // check operator delete
    const FunctionDecl *func = expr->getOperatorDelete();
    _builder->Get_func_st(func);
    // check destructor
    const CXXRecordDecl *decl = expr->getDestroyedType()->getAsCXXRecordDecl();
    if (decl && decl->hasNonTrivialDestructor() &&
        decl->getDestructor())
      _builder->Get_func_st(GlobalDecl(decl->getDestructor(),
                                       CXXDtorType::Dtor_Complete));
    // visit argument
    Visit(expr->getArgument());
  }

  void VisitCXXNewExpr(const CXXNewExpr *expr) {
    // check operator new
    const FunctionDecl *func = expr->getOperatorNew();
    _builder->Get_func_st(func);
    // check placement args
    for (const Expr *parg : expr->placement_arguments()) {
      if (parg) Visit(parg);
    }
    // check constructor
    const CXXConstructExpr *ctor = expr->getConstructExpr();
    if (ctor)
      VisitCXXConstructExpr(ctor);
  }

  void VisitLambdaExpr(const LambdaExpr *expr) {
    // ignore lambda
  }
};


WhirlBuilder::WhirlBuilder(const INPUT_LANG lang, DiagnosticsEngine &diag)
  : _decl_builder(this),
    _sym_builder(this),
    _type_builder(this),
    _dst_builder(this),
    _scope(this),
    _pu_root(NULL),
    _pu_last(NULL),
    _saved_error_phase(NULL),
    _lang(lang),
    _decl_type(TOP_DECL),
    _Diags(diag),
    _Context(NULL),
    _Sema(NULL),
    _MC(NULL),
    _lambda_helper() {
}

WhirlBuilder::~WhirlBuilder() {
}

void
WhirlBuilder::Initialize(const char *infile, const char *outfile) {
  TRACE_FUNC();
  if (Context()->getTargetInfo().getPointerWidth(0) == 32) {
    TARGET_64BIT = FALSE;
    ABI_Name = "n32";
  }
  else {
    TARGET_64BIT = TRUE;
    ABI_Name = "n64";
  }
  MEM_Initialize();
//    MEM_POOL_Initialize(&_phase_pool, "Phase pool", FALSE);
//    MEM_POOL_Push(&_phase_pool);
  const char *const phase_name = "Whirl Builder";
  Set_Error_Tables(PHASES_NAME, ERRLIST_NAME);
  Set_Error_Phase(phase_name);
  Set_Error_File(NULL);
  Set_Error_Line(ERROR_LINE_UNKNOWN);
  
  Is_True(!_pu_root && !_pu_last,
          ("_pu_root/_pu_last already assigned?"));
  Src_File_Name = (char *) infile;
  Irb_File_Name = (char *) outfile;

  // As wgen's Process_Command_Line does, before configuring.
  if (C2W_Opt_Level >= 0)
    Opt_Level = C2W_Opt_Level;
  Debug_Level = C2W_Debug_Level;
  for (const std::string &group : C2W_Option_Groups) {
    char *flag = strdup(group.c_str());  // the option tables keep pointers
    Process_Command_Line_Group(flag + 1, Common_Option_Groups);
  }

  Preconfigure();
  Init_Controls_Tbl();
  Configure();
  Initialize_Symbol_Tables(TRUE); // reserve index zero
  IR_reader_init();
  Irb_Output_File = Open_Output_Info((char *) outfile);
  _saved_error_phase = Get_Error_Phase();
  Set_Error_Phase(phase_name);
  
  // initialize DST
  _dst_builder.Initialize();
  // initialize Scope
  _scope.Initialize();
  // initialize TypeBuilder
  _type_builder.Initialize();
  // initialize builtin table
  WhirlExprBuilder::InitializeBuiltinTable();
}

void
WhirlBuilder::Finalize() {
  TRACE_FUNC();
  // TODO: finalize PU tree

  // finalize Decl
  _decl_builder.Finalize();
  // finalize DST
  _dst_builder.Finalize();
  // finalize Scope
  _scope.Finalize();
  // TODO: verify Whirl IR & Symtab
  Verify_SYMTAB(GLOBAL_SYMTAB);
  
  Restore_Cmd_Line_Ctrls();
  Set_Error_Phase(_saved_error_phase);
  Write_Global_Info(_pu_root);
  Close_Output_Info();
  IR_reader_finish();
//    MEM_POOL_Pop(&_phase_pool);
}

STR_IDX
WhirlBuilder::EnterString(const llvm::StringRef &str) {
  return Save_Str(str.str().c_str());
}

STR_IDX
WhirlBuilder::EnterString(const char *str) {
  return Save_Str(str);
}

void
WhirlBuilder::AddPUInfo(PU_Info *pu_info) {
  TRACE_FUNC();
  Is_True(pu_info != NULL,
          ("try to add NULL pu_info"));
  if (_pu_root == NULL)
    _pu_root = pu_info;
  else
    PU_Info_next(_pu_last) = pu_info;
  _pu_last = pu_info;
}

void
WhirlBuilder::EmitTopLevelDecl(const Decl *D) {
  TRACE_FUNC();

  // ignore dependent declarations.
  if (isTemplatedDecl(D))
    return;

  // refer CodeGenModule::EmitTopLevelDecl CodeGenModule.cpp:3048
  // ignore dependent declarations.
  if (D->getDeclContext() && D->getDeclContext()->isDependentContext())
    return;

  // handle CXXRecordDecl:
  // emit any static data members, they may be definitions
  if (isa<CXXRecordDecl>(D)) {
    const CXXRecordDecl *record = cast<CXXRecordDecl>(D);
    for (auto *I : record->decls()) {
      if (isa<VarDecl>(I) || isa<CXXRecordDecl>(I)) {
        EmitTopLevelDecl(I);
      }
      else if (isa<FunctionDecl>(I)) {
        HandleFunctionDecl(cast<FunctionDecl>(I));
      }
    }
    return;
  }

  // handle NamespaceDecl
  if (isa<NamespaceDecl>(D)) {
    for (auto *I : cast<NamespaceDecl>(D)->decls())
      EmitTopLevelDecl(I);
    return;
  }

  // handle FunctionDecl
  if (isa<FunctionDecl>(D)) {
    HandleFunctionDecl(cast<FunctionDecl>(D));
    return;
  }

  if (isa<VarDecl>(D)) {
    const VarDecl *var = cast<VarDecl>(D);
    // (A variable with internal linkage is needed only if it is used, which
    // may have been through an earlier "extern" declaration.)
    ST_IDX used = MustBeEmitted(D) ? ST_IDX_ZERO : SB().GetST(var);
    if (MustBeEmitted(D) || D->hasAttr<AliasAttr>() ||
        (used != ST_IDX_ZERO && ST_sclass(ST_ptr(used)) == SCLASS_EXTERN &&
         var->isThisDeclarationADefinition()))
      AddDeferredVar(var);
    return;
  }

  // verify scope
  //Is_True(_scope.CurrentDecl() == reinterpret_cast<const Decl*>(WhirlScopeManager::TOP_SCOPE),
  //           ("invalid top scope"));
  //D->dump(llvm::outs());
  _decl_builder.ConvertDecl(D);
  //Is_True(_scope.CurrentDecl() == reinterpret_cast<const Decl*>(WhirlScopeManager::TOP_SCOPE),
  //           ("invalid top scope"));
}

bool
WhirlBuilder::HandleTopLevelDecl(DeclGroupRef D) {
  TRACE_FUNC();
  if (_Diags.hasErrorOccurred())
    return true;
  // set decl_type to TOP_DECL
  _decl_type = TOP_DECL;

  for (DeclGroupRef::iterator I = D.begin(), E = D.end(); I != E; ++I) {
    EmitTopLevelDecl(*I);
  }

  // set decl_type to DEFERRED_DECL
  _decl_type = DEFERRED_DECL;

  // handle local deferred decls
  HandleDeferredDecls(FALSE);

  return true;
}

void
WhirlBuilder::HandleTranslationUnit(ASTContext &Ctx) {
  TRACE_FUNC();
  if (_Diags.hasErrorOccurred()) {
    // TODO: do cleanup
    _deferred_funcs.clear();
    _global_deferred_funcs.clear();
    return;
  }

  // in case any functions in local list
  if (HasDeferredFuncs(FALSE))
    HandleDeferredFuncs(FALSE);

  // set decl_type to GLOBAL_DECL
  _decl_type = GLOBAL_DECL;

  // do an iteration to make sure no deferred vars, vtables and functions
  do {
    HandleDeferredDecls(TRUE);
    _decl_builder.EmitStaticDtors();
  } while (HasDeferredDecls(TRUE));

  // generate initializer for global vars
  _decl_builder.EmitGlobalInitializer();
  _decl_builder.EmitStaticDtors();

  Is_True(_deferred_vars.empty(), ("deferred vars is not empty"));
  Is_True(_deferred_vtables.empty(), ("deferred funcs is not empty"));
  Is_True(_deferred_funcs.empty(), ("local decls is not empty"));
  Is_True(_global_deferred_funcs.empty(), ("global decls is not empty"));
}

void
WhirlBuilder::HandleDeferredFuncs(BOOL global) {
  DeferredFuncList &list = global ? _global_deferred_funcs
                                  : _deferred_funcs;

  while (!list.empty()) {
    GlobalDecl gd = GlobalDecl::getFromOpaquePtr(list.front());
    list.pop_front();
    const FunctionDecl *decl = dyn_cast<FunctionDecl>(gd.getDecl());
    Is_True(decl != NULL, ("not a cxx method decl"));
    if (decl->getDefinition())
      decl = decl->getDefinition();
    if (!decl->doesThisDeclarationHaveABody()) {
      // find def decl if decl doesn't have body
      FUNCTION_DECL_MAP::iterator def = _func_decl_map.find(decl->getCanonicalDecl());
      if (def != _func_decl_map.end())
        decl = def->second;
    }

    if (!decl->doesThisDeclarationHaveABody()) {
      // if handling local list, add to global list
      if (!global)
        AddDeferredFunc(gd, TRUE);
      else if (decl->hasAttrs())
        _decl_builder.ConvertFunction(gd);
      continue;
    }

    Is_True(decl->doesThisDeclarationHaveABody(), ("decl does not have a body"));
    if (const CXXConstructorDecl *ctor = dyn_cast<CXXConstructorDecl>(decl)) {
      // convert ctor
      _decl_builder.ConvertCXXConstructor(ctor, gd.getCtorType());
    }
    else if (const CXXDestructorDecl *dtor = dyn_cast<CXXDestructorDecl>(decl)) {
      // convert dtor
      _decl_builder.ConvertCXXDestructor(dtor, gd.getDtorType());
    }
    else if (const FunctionDecl *func = dyn_cast<FunctionDecl>(decl)) {
      // convert function
      _decl_builder.ConvertFunction(func);
    }
    else {
      Is_True(FALSE, ("unknown decl"));
    }
  }
  // remove all items
  list.clear();
}

std::string
WhirlBuilder::SourceFileName() {
  const SourceManager &manager = Context()->getSourceManager();
  const FileID main = manager.getMainFileID();
  // The first line of a preprocessed file is: # 1 "name"
  llvm::StringRef text = manager.getBufferData(main);
  if (text.startswith("# 1 \"")) {
    std::string name;
    for (size_t i = 5; i < text.size() && text[i] != '"' && text[i] != '\n'; i++) {
      if (text[i] == '\\' && i + 1 < text.size())
        i++;
      name += text[i];
    }
    if (!name.empty())
      return name;
  }
  const FileEntry *entry = manager.getFileEntryForID(main);
  return entry ? entry->getName().str() : "<stdin>";
}

void
WhirlBuilder::HandleDeferredVars() {
  // (converting one can add others)
  for (size_t i = 0; i < _deferred_vars.size(); ++i)
    DeclBuilder().ConvertVar((const VarDecl *)_deferred_vars[i]);
  _deferred_vars.clear();
}

void
WhirlBuilder::HandleDeferredVTables() {
  for (size_t i = 0; i < _deferred_vtables.size(); ++i) {
    const CXXRecordDecl *rd = (const CXXRecordDecl *)_deferred_vtables[i];
    if (DeclBuilder().ShouldEmitVTable(rd))
      DeclBuilder().ConvertVTable(rd);
  }
  _deferred_vtables.clear();
}

void
WhirlBuilder::HandleDeferredThunks() {
  size_t sz = _deferred_thunks.size();
  ST_THUNK_MAP::iterator end = _deferred_thunks.end();
  for (ST_THUNK_MAP::iterator it = _deferred_thunks.begin();
       it != end; ++it) {
    Is_True(it->first != ST_IDX_ZERO && it->second.Method,
            ("bad thunk info"));
    ThunkInfo ti = it->second;
    GlobalDecl gd = GlobalDecl::getFromOpaquePtr((void*)ti.Method);
    const FunctionDecl *func = GetFunctionDefinition(cast<FunctionDecl>(gd.getDecl()));
    if (!func)
      continue;
    gd = GetGlobalDecl(func, gd);
    ti.Method = (CXXMethodDecl *)gd.getAsOpaquePtr();
    ScopeHelper<GlobalDecl> shlp(Scope(), gd);
    WhirlFuncBuilder func_bldr(this);
    func_bldr.EmitThunkFunction(ti, it->first);
  }
  Is_True(sz == _deferred_thunks.size(), ("size mismatch"));
  _deferred_thunks.clear();
}

void
WhirlBuilder::HandleDeferredDecls(BOOL global) {
  // handle deferred vars
  if (HasDeferredVars())
    HandleDeferredVars();

  // handle vtables
  if (HasDeferredVTables())
    HandleDeferredVTables();

  // handle global deferred decls for any new decls created above
  if (HasDeferredFuncs(TRUE))
    HandleDeferredFuncs(TRUE);

  // handle deferred thunk functions
  if (global && HasDeferredThunks())
    HandleDeferredThunks();
}

void
WhirlBuilder::HandleFunctionDecl(const clang::FunctionDecl *decl) {
  AddFunctionDecl(decl);
  // ignore decl which will be available externally
  //if (Context()->GetGVALinkageForFunction(decl) == GVA_AvailableExternally)
  //  return;
  // emit if it's must be emitted (an alias declaration always is, as in
  // Clang's CodeGen, though it has no body and nothing may use it)
  if (MustBeEmitted(decl) || decl->hasAttr<AliasAttr>() ||
      ((decl->hasAttr<ConstructorAttr>() || decl->hasAttr<DestructorAttr>()) &&
       decl->doesThisDeclarationHaveABody())) {
    _decl_builder.ConvertDecl(decl);
    // continue add ctor and dtor for ctor_base/ctor_base
    if (!isa<CXXConstructorDecl>(decl) && !isa<CXXDestructorDecl>(decl))
      return;
  }
}

const FunctionDecl *
WhirlBuilder::GetFunctionDefinition(const FunctionDecl *decl) const {
  const FunctionDecl *definition = decl->getDefinition();
  if (definition && definition->doesThisDeclarationHaveABody())
    return definition;
  auto position = _func_decl_map.find(decl->getCanonicalDecl());
  if (position != _func_decl_map.end() && position->second->doesThisDeclarationHaveABody())
    return position->second;
  return NULL;
}

void
WhirlBuilder::AddFunctionDecl(const clang::FunctionDecl* decl) {
  const clang::FunctionDecl* canon_decl = decl->getCanonicalDecl();
  if (_func_decl_map.find(canon_decl) == _func_decl_map.end() ||
      decl->doesThisDeclarationHaveABody())
    _func_decl_map[canon_decl] = decl;
  const CXXMethodDecl *method = dyn_cast<CXXMethodDecl>(decl);
  if (method && method->isVirtual() && decl->doesThisDeclarationHaveABody()) {
    const CXXRecordDecl *record = method->getParent();
    const CXXMethodDecl *key = Context()->getCurrentKeyFunction(record);
    if (key && key->getCanonicalDecl() == method->getCanonicalDecl()) {
      ST_IDX table = DeclBuilder().GetVTableST(record);
      if (!ST_is_initialized(ST_ptr(table)))
        AddDeferredVTable(record);
    }
  }
}

// Clang CodeGen's isTriviallyRecursive: a body that calls the builtin of
// its own name, like glibc's "extern inline" string and fortify wrappers
// (strlen calling __builtin_strlen), which would call itself if inlined.
namespace {
struct DirectRecursionFinder
    : public RecursiveASTVisitor<DirectRecursionFinder> {
  StringRef Name;
  bool Found = false;
  explicit DirectRecursionFinder(StringRef name) : Name(name) {}
  bool VisitCallExpr(const CallExpr *E) {
    const FunctionDecl *FD = E->getDirectCallee();
    if (!FD)
      return true;
    if (const AsmLabelAttr *Attr = FD->getAttr<AsmLabelAttr>()) {
      if (Attr->getLabel() == Name)
        Found = true;
    } else if (unsigned BuiltinID = FD->getBuiltinID()) {
      StringRef BuiltinName = FD->getASTContext().BuiltinInfo.getName(BuiltinID);
      if (BuiltinName.startswith("__builtin_") &&
          Name == BuiltinName.slice(strlen("__builtin_"), StringRef::npos))
        Found = true;
    }
    return !Found;
  }
};
}

static bool
IsTriviallyRecursive(const FunctionDecl *FD) {
  StringRef Name;
  if (const AsmLabelAttr *Attr = FD->getAttr<AsmLabelAttr>())
    Name = Attr->getLabel();
  else if (FD->getIdentifier())
    Name = FD->getName();
  else
    return false;
  DirectRecursionFinder Finder(Name);
  Finder.TraverseFunctionDecl(const_cast<FunctionDecl *>(FD));
  return Finder.Found;
}

void
WhirlBuilder::AddDeferredFunc(const GlobalDecl gd, BOOL force_global) {
  void *ptr = gd.getAsOpaquePtr();
  const FunctionDecl *decl = dyn_cast<FunctionDecl>(gd.getDecl());
  Is_True (!decl->isTrivial(), ("trivial decl"));
  if (const CXXDestructorDecl *dtor = dyn_cast<CXXDestructorDecl>(decl)) {
    Is_True(!dtor->getParent()->hasTrivialDestructor(), ("trivial dtor"));
  }
  // An inline-only body (C99 "inline", gnu89 "extern inline") is emitted
  // above -O0 for the inliner, as wgen and Clang's CodeGen do; the back
  // end does not emit it (PU_is_extern_inline).
  if (Context()->GetGVALinkageForFunction(decl) == GVA_AvailableExternally &&
      (Opt_Level == 0 || IsTriviallyRecursive(decl)))
    return;
  DeferredFuncList &list = (_decl_type == GLOBAL_DECL || force_global)
                              ? _global_deferred_funcs
                              : _deferred_funcs;
  DeferredFuncList::iterator end = list.end();
  if (std::find(list.begin(), end, ptr) == end)
    list.push_back(ptr);
}

void
WhirlBuilder::AddDeferredVar(const VarDecl *vd) {
  Is_True(!vd->isLocalVarDecl(), ("var must not be local"));
  if (Context()->GetGVALinkageForVariable(vd) == GVA_AvailableExternally)
    return;
  if (vd->hasInit()) {
    InitExprChecker ec(this);
    ec.Visit(vd->getInit());
  }
  _deferred_vars.insert((void*)vd);
}

void
WhirlBuilder::AddDeferredVTable(const CXXRecordDecl *rd) {
  Is_True(DeclBuilder().HasVTable(rd), ("no vtable for record"));
  _deferred_vtables.insert((void*)rd);
}

void
WhirlBuilder::AddDeferredThunk(ST_IDX st, const ThunkInfo &ti) {
  Is_True(ti.Method, ("no method in thunk"));
  _deferred_thunks[st] = ti;
}

BOOL
WhirlBuilder::MustBeEmitted(const Decl *decl) {
  return Context()->DeclMustBeEmitted(decl);
}

BOOL
WhirlBuilder::IsDeclHandled(const GlobalDecl gd) {
  void *ptr = gd.getCanonicalDecl().getAsOpaquePtr();
  if (_handled_decls.find(ptr) == _handled_decls.end()) {
    _handled_decls.insert(ptr);
    return FALSE;
  }
  return TRUE;
}

LABEL_IDX
WhirlBuilder::Get_label_idx(const LabelDecl *decl) {
  LABEL_IDX label_idx;
  LABEL_IDX_MAP::iterator it = _label_map.find(decl);
  if (it != _label_map.end())
    label_idx =  it->second;
  else {
    New_LABEL(CURRENT_SYMTAB, label_idx);
    _label_map[decl] = label_idx;
  }
  Is_True(label_idx != 0, ("label idx is NULL"));
  return label_idx;
}

// Capture all the sizes for the VLA expressions in
// the given variably-modified type and store them in _vla_size_map.
void WhirlBuilder::EmitVariablyModifiedType(QualType type) {
  Is_True(type->isVariablyModifiedType(),
          ("Must pass variably modified type to EmitVariablyModifiedType"));

  // We're going to walk down into the type and look for VLA
  // expressions.
  do {
    Is_True(type->isVariablyModifiedType(),
            ("should be variably modified type"));

    const Type *ty = type.getTypePtr();
    switch (ty->getTypeClass()) {
    // These types are never variably-modified.
    case Type::Builtin:
    case Type::Complex:
    case Type::Vector:
    case Type::ExtVector:
    case Type::Record:
    case Type::Enum:
    case Type::Elaborated:
    case Type::TemplateSpecialization:
    case Type::ObjCTypeParam:
    case Type::ObjCObject:
    case Type::ObjCInterface:
    case Type::ObjCObjectPointer:
      Is_True(false, ("type class is never variably-modified!"));

    case Type::Adjusted:
      type = cast<AdjustedType>(ty)->getAdjustedType();
      break;

    case Type::Decayed:
      type = cast<DecayedType>(ty)->getPointeeType();
      break;

    case Type::Pointer:
      type = cast<PointerType>(ty)->getPointeeType();
      break;

    case Type::BlockPointer:
      type = cast<BlockPointerType>(ty)->getPointeeType();
      break;

    case Type::LValueReference:
    case Type::RValueReference:
      type = cast<ReferenceType>(ty)->getPointeeType();
      break;

    case Type::MemberPointer:
      type = cast<MemberPointerType>(ty)->getPointeeType();
      break;

    case Type::ConstantArray:
    case Type::IncompleteArray:
      // Losing element qualification here is fine.
      type = cast<ArrayType>(ty)->getElementType();
      break;

    case Type::VariableArray: {
      const VariableArrayType *vat = cast<VariableArrayType>(ty);

      if (const Expr *size = vat->getSizeExpr()) {
        WhirlExprBuilder bldr(this);
        WN *wn = bldr.ConvertToNode(size);
        // Path64: store the bound whenever the array type refers to the
        // bound temporary, which is unless the size is an integer
        // literal (see ConvertVariableArrayType); upstream skipped any
        // size that folded to a constant and left the temporary unset.
        if (!isa<IntegerLiteral>(size)) {
          TYPE_ID mtyp = WN_rtype(wn);
          // get vla bound st for size expr
          ST_IDX tmp_st = Get_vla_bound_st(size);
          WN *st_wn = WN_Stid(mtyp, 0, ST_ptr(tmp_st), MTYPE_To_TY(mtyp),
                              WN_Sub(mtyp, wn, WN_Intconst(mtyp, 1)));
          WN_Set_Linenum(st_wn, ST_Srcpos(tmp_st));
          WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), st_wn);
        }
      }
      type = vat->getElementType();
      break;
    }

    case Type::FunctionProto:
    case Type::FunctionNoProto:
      type = cast<FunctionType>(ty)->getReturnType();
      break;

    case Type::Paren:
    case Type::TypeOf:
    case Type::UnaryTransform:
    case Type::Attributed:
    case Type::SubstTemplateTypeParm:
    case Type::PackExpansion:
      // Keep walking after single level desugaring.
      type = type.getSingleStepDesugaredType(*(Context()));
      break;

    case Type::Typedef:
    case Type::Decltype:
    case Type::Auto:
#if LLVM_VERSION_MAJOR >= 7
    case Type::DeducedTemplateSpecialization:
#endif
      // Stop walking: nothing to do.
      return;

    case Type::TypeOfExpr:
    {
      // Stop walking: emit typeof expression.
      WhirlExprBuilder bldr(this);
      bldr.ConvertToNode(cast<TypeOfExprType>(ty)->getUnderlyingExpr(),
                         Result::nwNone(), FALSE);
      return;
    }

    case Type::Atomic:
      type = cast<AtomicType>(ty)->getValueType();
      break;

    case Type::Pipe:
      type = cast<PipeType>(ty)->getElementType();
      break;

    default:
      Is_True(false, ("unexpected dependent type"));
    }
  } while (type->isVariablyModifiedType());
}

// Path64: the size in bytes of a (possibly variably modified) type, using
// the bounds saved by EmitVariablyModifiedType, so that the size is the
// one fixed when the declaration was reached.
WN *WhirlBuilder::Emit_vla_size(QualType type) {
  const TYPE_ID mt = MTYPE_U8;
  if (const VariableArrayType *vat = Context()->getAsVariableArrayType(type)) {
    WN *count;
    const Expr *size = vat->getSizeExpr();
    if (const IntegerLiteral *lit = dyn_cast<IntegerLiteral>(size))
      count = WN_Intconst(mt, lit->getValue().getZExtValue());
    else {
      ST_IDX bound = Get_vla_bound_st(size);
      TY_IDX bty = ST_type(bound);
      WN *ld = WN_Ldid(TY_mtype(bty), 0, bound, bty);
      if (MTYPE_byte_size(TY_mtype(bty)) < 8)
        ld = WN_Cvt(TY_mtype(bty), MTYPE_I8, ld);
      count = WN_Add(mt, ld, WN_Intconst(mt, 1));   // bound is size - 1
    }
    return WN_Mpy(mt, count, Emit_vla_size(vat->getElementType()));
  }
  if (type->isVariablyModifiedType())
    if (const ConstantArrayType *cat = Context()->getAsConstantArrayType(type))
      return WN_Mpy(mt, WN_Intconst(mt, cat->getSize().getZExtValue()),
                    Emit_vla_size(cat->getElementType()));
  // constant size (a pointer to a VLA is just a pointer)
  return WN_Intconst(mt, Context()->getTypeSizeInChars(type).getQuantity());
}

// Path64: allocate a local variable-length array, as wgen does: the
// storage comes from alloca and the array's symbol is based on the
// pointer to it. Call after EmitVariablyModifiedType. (The storage is
// released when the function returns, not at the end of the block.)
void WhirlBuilder::Emit_vla_alloca(const VarDecl *decl, ST_IDX st_idx, WN *block) {
  ST *st = ST_ptr(st_idx);
  ST *alloca_st = New_ST(CURRENT_SYMTAB);
  ST_Init(alloca_st, Save_Str2(ST_name(st), ".vla"), CLASS_VAR, SCLASS_AUTO,
          EXPORT_LOCAL, Make_Pointer_Type(ST_type(st), FALSE));
  Set_ST_is_temp_var(alloca_st);
  Set_ST_pt_to_unique_mem(alloca_st);
  Set_ST_base_idx(st, ST_st_idx(alloca_st));
  WN *wn = WN_CreateAlloca(Emit_vla_size(decl->getType()));
  wn = WN_Stid(Pointer_Mtype, 0, alloca_st, ST_type(alloca_st), wn);
  WN_Set_Linenum(wn, SetSrcPos(getLocation(decl)));
  WN_INSERT_BlockLast(block, wn);
  Set_PU_has_alloca(Get_Current_PU());
}

ST_IDX
WhirlBuilder::Get_vla_bound_st(const Expr *expr) {
  VLA_SIZE_MAP::iterator it = _vla_size_map.find(expr);
  if (it != _vla_size_map.end())
   return it->second;

  // gen temp sym for vla bound
  TY_IDX ty_idx = TB().ConvertType(expr->getType());
  ST *tmp_st = Gen_Temp_Symbol(ty_idx, "___vla_bound");
  Set_ST_Srcpos(*tmp_st, SetSrcPos(getLocation(expr)));
  ST_IDX tmp_st_idx = ST_st_idx(tmp_st);

  _vla_size_map[expr] = tmp_st_idx;
  return tmp_st_idx;
}

ST_IDX
WhirlBuilder::Get_thunk_st(const clang::GlobalDecl gd, clang::ThunkInfo ti) {
  STR_IDX name = DeclBuilder().ConvertName(gd, ti);
  ST_IDX st = SB().GetThunkST(name);
  if (st == ST_IDX_ZERO) {
    st = SB().ConvertThunkFunction(cast<NamedDecl>(gd.getDecl()), name);
    // Resolve the definition after all top-level declarations are available.
    ti.Method = (CXXMethodDecl *)gd.getAsOpaquePtr();
    AddDeferredThunk(st, ti);
  }
  return st;
}

ST_IDX
WhirlBuilder::Get_func_st(const clang::GlobalDecl gd) {
  ST_IDX st = SB().GetST(gd);
  if (st == ST_IDX_ZERO) {
    st = SB().ConvertSymbol(gd);
    AddDeferredFunc(gd);
  }
  return st;
}

ST_IDX
WhirlBuilder::Get_var_st(const clang::VarDecl *decl) {
  if (_Sema && decl->getTemplateSpecializationKind() == TSK_ImplicitInstantiation &&
      !decl->getDefinition()) {
    const VarDecl *pattern = decl->getInstantiatedFromStaticDataMember();
    if (pattern && pattern->getDefinition())
      _Sema->InstantiateVariableDefinition(decl->getLocation(),
                                           const_cast<VarDecl *>(decl), true);
  }
  ST_IDX st = SB().GetST(decl);
  if (st == ST_IDX_ZERO) {
    st = SB().ConvertSymbol(decl);
    // get the real definition if exist
    if (!decl->isLocalVarDecl()) {
      const VarDecl *definition;
      if (decl->getAnyInitializer(decl))
        AddDeferredVar(decl);
      else if (ST_sclass(ST_ptr(st)) == SCLASS_EXTERN &&
               (definition = decl->getDefinition()) != NULL)
        AddDeferredVar(definition);
    }
  }
  // (the lowering then gives this function each thread's copy)
  if (ST_is_thread_private(ST_ptr(st)) && CURRENT_SYMTAB != GLOBAL_SYMTAB) {
    Set_PU_has_mp(Get_Current_PU());
    Set_FILE_INFO_has_mp(File_info);
  }
  return st;
}

ST_IDX
WhirlBuilder::Get_decl_st(const clang::Decl *decl) {
  Is_True(isa<FunctionDecl>(decl) ||
          isa<VarDecl>(decl), ("not var or func"));
  if (isa<FunctionDecl>(decl))
    return Get_func_st(GetGlobalDecl(cast<FunctionDecl>(decl)));
  else if (isa<VarDecl>(decl))
    return Get_var_st(cast<VarDecl>(decl));
  else
    FmtAssert(FALSE, ("wrong decl"));
  return ST_IDX_ZERO;
}

} // namespace wgen

