/*
  Path64: OpenMP for psclang.

  Clang has parsed and checked the directives; this turns them into the MP
  regions and pragmas that the default front end makes (see
  src/wgen/wgen_omp_directives.cxx), which be/be/omp_lower.cxx and
  be/com/wn_mp.cxx lower.

  Clauses on plain variables become pragmas.  A private copy of an object with
  constructors, of a variable that is reached through a reference (or a
  closure, or "this"), and a reduction that the pragmas cannot express are made
  here instead: the copy is a variable of its own, and references to the
  original name it while the directive's statements are converted.

  This program is free software; you can redistribute it and/or modify it
  under the terms of version 2 of the GNU General Public License as
  published by the Free Software Foundation.
*/

#include "c2w_omp.h"
#include <map>
#include <set>
#include <vector>
#include "c2w_builder.h"
#include "c2w_expr.h"
#include "c2w_stmt.h"
#include "c2w_lambda.h"
#include "c2w_tracer.h"
#include "c2w_utils.h"

#include "clanginc.h"
#include "clang/AST/DeclOpenMP.h"
#include "clang/AST/OpenMPClause.h"
#include "clang/AST/StmtOpenMP.h"

using namespace clang;

#include "open64inc.h"

extern FILE_INFO File_info;

namespace wgen {

// What a name stands for while a directive is converted.  The entry is not
// looked up again: the original of a copy can have a copy of its own outside.
static std::map<const ValueDecl *, const ValueDecl *> bindings;

const ValueDecl *OMP_bound_decl(const ValueDecl *decl) {
  if (bindings.empty())
    return decl;
  std::map<const ValueDecl *, const ValueDecl *>::const_iterator found =
    bindings.find(cast<ValueDecl>(decl->getCanonicalDecl()));
  return found == bindings.end() ? decl : found->second;
}

const Expr *OMP_captured_expr(const ValueDecl *decl) {
  const OMPCapturedExprDecl *captured = dyn_cast<OMPCapturedExprDecl>(decl);
  return captured ? captured->getInit() : NULL;
}

namespace {

// Bindings made during its life end with it.
class Binding_scope {
  std::map<const ValueDecl *, const ValueDecl *> _saved;
public:
  Binding_scope() : _saved(bindings) { }
  ~Binding_scope() { bindings.swap(_saved); }
};

void Bind(const ValueDecl *from, const ValueDecl *to) {
  bindings[cast<ValueDecl>(from->getCanonicalDecl())] = to;
}

const VarDecl *Var_of(const Expr *expr) {
  const DeclRefExpr *ref = dyn_cast_or_null<DeclRefExpr>(expr ? expr->IgnoreParenImpCasts() : NULL);
  return ref ? dyn_cast<VarDecl>(ref->getDecl()) : NULL;
}

// A region under construction.
struct Region {
  WN *wn;
  UINT32 first_st;           // symbols from here on were made inside it
  bool parallel;
  std::set<ST_IDX> named;    // in a clause, or local to a region inside
};
std::vector<Region *> open_regions;

// Whether the parallel region around REGION (or around the directive) gives
// each thread its own ST.  The lowering wants no second copy then.
bool Private_in_parallel(ST_IDX st, const Region *region = NULL) {
  for (size_t i = open_regions.size(); i-- > 0; ) {
    const Region *outer = open_regions[i];
    if (outer == region || !outer->parallel)
      continue;
    return outer->named.count(st) ||
           (ST_IDX_level(st) == CURRENT_SYMTAB && ST_IDX_index(st) >= outer->first_st &&
            ST_sclass(ST_ptr(st)) == SCLASS_AUTO);
  }
  return false;
}

// A private copy made here rather than by a pragma.
struct Copy {
  const VarDecl *orig;       // as the clause names it
  const VarDecl *outer;      // what that means outside the directive
  const VarDecl *copy;
  const VarDecl *source;     // FIRSTPRIVATE: the name of the original in the
                             // initializer of the copy
  bool first, constructed;
  const Expr *last;          // LASTPRIVATE: assignment to the original,
  const VarDecl *last_dst, *last_src;
  const Expr *reduce;        // REDUCTION: the same
  const VarDecl *reduce_lhs, *reduce_rhs;
  Copy() : orig(NULL), outer(NULL), copy(NULL), source(NULL), first(false),
           constructed(false), last(NULL), last_dst(NULL), last_src(NULL),
           reduce(NULL), reduce_lhs(NULL), reduce_rhs(NULL) { }
};

} // namespace

typedef std::function<WN *()> Part;

class OMP_converter {
  WhirlBuilder *_builder;
  WhirlStmtBuilder &_stmt;
  const OMPExecutableDirective *_dir;
  SRCPOS _pos;
  Binding_scope _binding_scope;

  std::vector<WN *> _data;    // pragmas for the data clauses
  std::set<ST_IDX> _named;    // the variables in them
  std::vector<Copy> _copies;
  bool _failed;

public:
  OMP_converter(WhirlBuilder *builder, WhirlStmtBuilder &stmt,
                const OMPExecutableDirective *dir)
    : _builder(builder), _stmt(stmt), _dir(dir),
      _pos(builder->SetSrcPos(dir->getLocStart())), _failed(false) { }

  WN *Convert();

private:
  template <class T> bool Has() const { return _dir->hasClausesOfKind<T>(); }

  void Unsupported(const char *what, SourceLocation loc = SourceLocation());
  const Stmt *Body() const;

  // statements
  void Append(WN *wn) {
    if (wn == NULL) return;
    if (OPERATOR_is_expression(WN_operator(wn)))
      wn = WN_CreateEval(wn);
    WN_Set_Linenum(wn, _pos);
    WN_INSERT_BlockLast(WhirlBlockUtil::getCurrentBlock(), wn);
  }
  WN *Pragma(WN_PRAGMA_ID id, ST *st = NULL, INT32 arg1 = 0, INT32 arg2 = 0) {
    WN *wn = WN_CreatePragma(id, st, arg1, arg2);
    WN_set_pragma_omp(wn);
    WN_Set_Linenum(wn, _pos);
    return wn;
  }
  WN *Xpragma(WN_PRAGMA_ID id, WN *value) {
    WN *wn = WN_CreateXpragma(id, (ST_IDX) 0, 1);
    WN_kid0(wn) = value;
    WN_set_pragma_omp(wn);
    WN_Set_Linenum(wn, _pos);
    return wn;
  }
  WN *Scope(const std::vector<Part> &parts) { return _stmt.Convert_parts(parts, _dir); }
  WN *Ldid(ST *st) { return WN_Ldid(TY_mtype(ST_type(st)), 0, st, ST_type(st)); }
  void Store(ST *st, WN *value) {
    Append(WN_Stid(TY_mtype(ST_type(st)), 0, st, ST_type(st), value));
  }
  ST *Declare(const VarDecl *var);
  WN *Value(const Expr *expr, bool condition = false);
  WN *Address(const VarDecl *var);
  void Whole_barrier();
  WN *Critical(ST *name, const Part &body);

  // regions
  WN *Make_region(WN_PRAGMA_ID kind, const std::vector<WN *> &pragmas,
                  bool data, const Part &body);
  void Add_local(Region &region, ST_IDX st);

  // clauses
  bool By_pragma(const VarDecl *var, const VarDecl *outer);
  Copy &Get_copy(const VarDecl *var);
  void Data_pragma(WN_PRAGMA_ID id, const VarDecl *outer, OPERATOR opr = (OPERATOR) 0);
  void Data_clauses(bool region = true);
  void Parallel_pragmas(std::vector<WN *> &pragmas);
  void Loop_pragmas(std::vector<WN *> &pragmas);
  bool Has_last_copy() const;
  bool Has_reduce_copy() const;
  void Make_copies();
  void Last_assignments();
  WN *Reduce_copies();

  // directives
  WN *Region_with_copies(WN_PRAGMA_ID kind, std::vector<WN *> pragmas, const Part &body);
  WN *Work_with_copies(const std::function<WN *(bool nowait)> &work, bool nowait);
  WN *Parallel(const Part &body);
  WN *Loop(const OMPLoopDirective *loop, bool combined, bool nowait);
  bool Plain_loop(const OMPLoopDirective *loop, bool combined, bool nowait, WN *&result);
  WN *Counted_loop(const OMPLoopDirective *loop, bool combined, bool nowait);
  WN *Loop_directive(const OMPLoopDirective *loop, bool combined, bool nowait);
  WN *Split_parallel(const std::function<WN *(OMP_converter &)> &work);
  WN *Sections(bool combined, bool nowait);
  WN *Sections_directive(bool combined, bool nowait);
  WN *Single();
  WN *Atomic(const OMPAtomicDirective *atomic);
  WN *Sequential(bool copies);
};

void OMP_converter::Unsupported(const char *what, SourceLocation loc) {
  OMP_unsupported(_builder, what, loc.isValid() ? loc : _dir->getLocStart());
  _failed = true;
}

const Stmt *OMP_converter::Body() const {
  const Stmt *body = _dir->getAssociatedStmt();
  while (const CapturedStmt *captured = dyn_cast_or_null<CapturedStmt>(body))
    body = captured->getCapturedStmt();
  return body;
}

// Make a variable and initialize it, as a declaration statement does.
ST *OMP_converter::Declare(const VarDecl *var) {
  _builder->DeclBuilder().ConvertDecl(var);
  if (var->hasInit())
    Append(_stmt.Init_var_decl(var));
  return ST_ptr(_builder->Get_decl_st(var));
}

// Whether the value of WN can be computed again inside a region: there is
// nothing in it but constants and variables whose address is not known and
// which the region does not make private.
static bool Is_simple(WN *wn, const std::set<ST_IDX> &named) {
  switch (WN_operator(wn)) {
    case OPR_INTCONST:
      return true;
    case OPR_LDID:
      return WN_st(wn) != NULL && ST_class(WN_st(wn)) == CLASS_VAR &&
             (ST_sclass(WN_st(wn)) == SCLASS_AUTO || ST_sclass(WN_st(wn)) == SCLASS_FORMAL) &&
             !ST_addr_saved(WN_st(wn)) && !TY_is_volatile(WN_ty(wn)) &&
             !named.count(WN_st_idx(wn));
    case OPR_ADD: case OPR_SUB: case OPR_NEG: case OPR_CVT: case OPR_CVTL:
      for (INT i = 0; i < WN_kid_count(wn); i++)
        if (!Is_simple(WN_kid(wn, i), named))
          return false;
      return true;
    default:
      return false;
  }
}

// The value of an expression, computed in the current block.
WN *OMP_converter::Value(const Expr *expr, bool condition) {
  WN *wn;
  if (condition)
    wn = _stmt.Convert_condition(expr);
  else {
    WhirlExprBuilder expr_bldr(_builder);
    wn = expr_bldr.ConvertToNode(expr);
  }
  if (Is_simple(wn, _named))
    return wn;
  TY_IDX ty = MTYPE_To_TY(WN_rtype(wn) == MTYPE_B ? MTYPE_I4 : WN_rtype(wn));
  ST *st = Gen_Temp_Symbol(ty, "__omp_value");
  Store(st, wn);
  return Ldid(st);
}

WN *OMP_converter::Address(const VarDecl *var) {
  ASTContext &ctx = *_builder->Context();
  DeclRefExpr *ref = DeclRefExpr::Create(ctx, NestedNameSpecifierLoc(), SourceLocation(),
                                         const_cast<VarDecl *>(var), false,
                                         _dir->getLocStart(),
                                         var->getType().getNonReferenceType(), VK_LValue);
  WhirlExprBuilder expr_bldr(_builder);
  // (VAR says what is meant already)
  Binding_scope scope;
  bindings.erase(cast<ValueDecl>(var->getCanonicalDecl()));
  WN *addr = expr_bldr.ConvertExpr(ref).GetLValue();
  if (WN_operator(addr) == OPR_LDA)
    Set_ST_addr_saved(WN_st(addr));
  return addr;
}

void OMP_converter::Whole_barrier() {
  Append(Pragma(WN_PRAGMA_BARRIER));
}

WN *OMP_converter::Critical(ST *name, const Part &body) {
  std::vector<Part> parts;
  parts.push_back([&]() -> WN * {
    Append(Pragma(WN_PRAGMA_CRITICAL_SECTION_BEGIN, name));
    WN *barrier = WN_CreateBarrier(FALSE, 0);
    WN_set_pragma_omp(barrier);
    Append(barrier);
    return NULL;
  });
  parts.push_back(body);
  parts.push_back([&]() -> WN * {
    WN *barrier = WN_CreateBarrier(TRUE, 0);
    WN_set_pragma_omp(barrier);
    Append(barrier);
    Append(Pragma(WN_PRAGMA_CRITICAL_SECTION_END, name));
    return NULL;
  });
  return Scope(parts);
}

static ST *Critical_name(const char *name) {
  TCON tcon = Host_To_Targ_String(MTYPE_STRING, name, strlen(name));
  return Gen_String_Sym(&tcon, MTYPE_To_TY(MTYPE_STRING), FALSE);
}

// ---- regions

void OMP_converter::Add_local(Region &region, ST_IDX st) {
  if (region.named.insert(st).second && (region.parallel || !Private_in_parallel(st, &region)))
    WN_INSERT_BlockLast(WN_region_pragmas(region.wn),
                        Pragma(WN_PRAGMA_LOCAL, ST_ptr(st)));
}

static void Note_mp() {
  Set_PU_has_mp(Get_Current_PU());
  Set_FILE_INFO_has_mp(File_info);
  Set_PU_uplevel(Get_Current_PU());
}

// An MP region with the statements that BODY makes.  DATA: its clauses can
// name variables; the ones made inside are private then.
WN *OMP_converter::Make_region(WN_PRAGMA_ID kind, const std::vector<WN *> &pragmas,
                               bool data, const Part &body) {
  Note_mp();
  WN *block = WN_CreateBlock();
  WN *pragma_block = WN_CreateBlock();
  WN_Set_Linenum(block, _pos);
  WN_Set_Linenum(pragma_block, _pos);
  Region region;
  region.wn = WN_CreateRegion(REGION_KIND_MP, block, pragma_block, WN_CreateBlock(), -1, 0);
  region.first_st = ST_Table_Size(CURRENT_SYMTAB);
  region.parallel = kind == WN_PRAGMA_PARALLEL_BEGIN || kind == WN_PRAGMA_PARALLEL_DO ||
                    kind == WN_PRAGMA_PARALLEL_SECTIONS;
  WN_Set_Linenum(region.wn, _pos);
  WN_INSERT_BlockLast(pragma_block, Pragma(kind));
  for (WN *pragma : pragmas)
    WN_INSERT_BlockLast(pragma_block, pragma);
  if (data)
    region.named = _named;

  open_regions.push_back(&region);
  {
    // An exception does not leave the region, so nothing outside it is
    // destroyed, and no handler outside it is reached, from inside.
    MP_region_state state;
    WhirlBlockUtil::pushBlock(block);
    WN *stmts = body();
    if (stmts)
      WN_INSERT_BlockLast(block, stmts);
    WhirlBlockUtil::popCurrentBlock();
  }
  open_regions.pop_back();

  if (data) {
    const UINT32 end = ST_Table_Size(CURRENT_SYMTAB);
    for (UINT32 i = region.first_st; i < end; i++) {
      ST *st = &St_Table(CURRENT_SYMTAB, i);
      if (ST_class(st) != CLASS_VAR || ST_sclass(st) != SCLASS_AUTO ||
          ST_base_idx(st) != ST_st_idx(st))
        continue;
      if (region.named.insert(ST_st_idx(st)).second)
        WN_INSERT_BlockLast(pragma_block, Pragma(WN_PRAGMA_LOCAL, st));
      for (Region *outer : open_regions)
        outer->named.insert(ST_st_idx(st));
    }
    if (region.parallel && _builder->Lang_CPP() && PU_misc_info(Get_Current_PU())) {
      // the exception and its type, for handlers in the region
      INITV_IDX initv = INITO_val(PU_misc_info(Get_Current_PU()));
      Add_local(region, TCON_uval(INITV_tc_val(initv)));
      Add_local(region, TCON_uval(INITV_tc_val(INITV_next(initv))));
    }
  }
  return region.wn;
}

// ---- data clauses

// Whether a pragma can name the variable and give it a private copy.
bool OMP_converter::By_pragma(const VarDecl *var, const VarDecl *outer) {
  if (isa<OMPCapturedExprDecl>(outer) || outer->getType()->isReferenceType())
    return false;
  if (outer == var && _builder->LambdaHelper().IsInLambda() &&
      _builder->LambdaHelper().GetCapFld(cast<VarDecl>(var->getCanonicalDecl())))
    return false;
  if (isa<ParmVarDecl>(outer) && WhirlTypeBuilder::IsIndirectArgument(outer->getType()))
    return false;
  return outer->getType().isTrivialType(*_builder->Context());
}

Copy &OMP_converter::Get_copy(const VarDecl *var) {
  for (Copy &copy : _copies)
    if (copy.orig->getCanonicalDecl() == var->getCanonicalDecl())
      return copy;
  Copy copy;
  copy.orig = var;
  copy.outer = cast<VarDecl>(OMP_bound_decl(var));
  _copies.push_back(copy);
  return _copies.back();
}

void OMP_converter::Data_pragma(WN_PRAGMA_ID id, const VarDecl *outer, OPERATOR opr) {
  ST_IDX st = _builder->Get_decl_st(outer);
  _named.insert(st);
  if (id == WN_PRAGMA_LOCAL && !isOpenMPParallelDirective(_dir->getDirectiveKind()) &&
      Private_in_parallel(st))
    return;
  _data.push_back(Pragma(id, ST_ptr(st), 0, opr));
}

static OPERATOR Reduction_opr(const OMPReductionClause *clause, QualType type) {
  // (the pragma needs a whole register, and a type of the language)
  if (!type->isArithmeticType() || type->isAnyComplexType() || type->isBooleanType() ||
      type->isEnumeralType() || !(type->isIntegerType() || type->isFloatingType()))
    return OPERATOR_UNKNOWN;
  switch (clause->getNameInfo().getName().getCXXOverloadedOperator()) {
    case OO_Plus: return OPR_ADD;
    case OO_Minus: return OPR_SUB;
    case OO_Star: return OPR_MPY;
    case OO_Amp: return OPR_BAND;
    case OO_Pipe: return OPR_BIOR;
    case OO_Caret: return OPR_BXOR;
    case OO_AmpAmp: return OPR_CAND;
    case OO_PipePipe: return OPR_CIOR;
    default: return OPERATOR_UNKNOWN;
  }
}

// Collect the data clauses.  Without a REGION the statements run on the spot,
// once, so that only copies matter: last values and reductions are right
// already.
void OMP_converter::Data_clauses(bool region) {
  ASTContext &ctx = *_builder->Context();
  const char *vla = "a variable-length array in a data-sharing clause";
  for (const auto *clause : _dir->getClausesOfKind<OMPPrivateClause>()) {
    auto priv = clause->private_copies().begin();
    for (const Expr *item : clause->varlists()) {
      const VarDecl *var = Var_of(item), *copy_var = Var_of(*priv);
      ++priv;
      if (!var || !copy_var) { Unsupported("this item of a private clause", item->getExprLoc()); continue; }
      if (var->getType().getNonReferenceType()->isVariablyModifiedType()) { Unsupported(vla, item->getExprLoc()); continue; }
      const VarDecl *outer = cast<VarDecl>(OMP_bound_decl(var));
      if (region && By_pragma(var, outer))
        Data_pragma(WN_PRAGMA_LOCAL, outer);
      else
        Get_copy(var).copy = copy_var;
    }
  }
  // (the lowering has no variable that is both on a parallel loop)
  std::set<const Decl *> lasts;
  for (const auto *clause : _dir->getClausesOfKind<OMPLastprivateClause>())
    for (const Expr *item : clause->varlists())
      if (const VarDecl *var = Var_of(item))
        lasts.insert(var->getCanonicalDecl());
  for (const auto *clause : _dir->getClausesOfKind<OMPFirstprivateClause>()) {
    auto priv = clause->private_copies().begin();
    auto init = clause->inits().begin();
    for (const Expr *item : clause->varlists()) {
      const VarDecl *var = Var_of(item), *copy_var = Var_of(*priv), *source = Var_of(*init);
      ++priv; ++init;
      if (!var || !copy_var || !source) { Unsupported("this item of a firstprivate clause", item->getExprLoc()); continue; }
      if (var->getType().getNonReferenceType()->isVariablyModifiedType()) { Unsupported(vla, item->getExprLoc()); continue; }
      const VarDecl *outer = cast<VarDecl>(OMP_bound_decl(var));
      // Clang adds what a task only reads or writes itself
      if (outer->getType().isConstQualified() && !region)
        continue;
      if (region && !lasts.count(var->getCanonicalDecl()) && By_pragma(var, outer))
        Data_pragma(WN_PRAGMA_FIRSTPRIVATE, outer);
      else {
        if (copy_var->getType()->isArrayType() && !copy_var->getType().isTriviallyCopyableType(ctx)) {
          Unsupported("a firstprivate array of objects with constructors", item->getExprLoc());
          continue;
        }
        Copy &copy = Get_copy(var);
        copy.copy = copy_var;
        copy.source = source;
        copy.first = true;
      }
    }
  }
  if (!region)
    return;

  std::set<const Decl *> counters;
  if (const OMPLoopDirective *loop = dyn_cast<OMPLoopDirective>(_dir))
    for (const Expr *counter : loop->counters())
      if (const VarDecl *var = Var_of(counter))
        counters.insert(var->getCanonicalDecl());
  for (const auto *clause : _dir->getClausesOfKind<OMPLastprivateClause>()) {
    auto priv = clause->private_copies().begin();
    auto src = clause->source_exprs().begin();
    auto dst = clause->destination_exprs().begin();
    auto op = clause->assignment_ops().begin();
    for (const Expr *item : clause->varlists()) {
      const VarDecl *var = Var_of(item), *copy_var = Var_of(*priv);
      const VarDecl *src_var = Var_of(*src), *dst_var = Var_of(*dst);
      const Expr *assign = *op;
      ++priv; ++src; ++dst; ++op;
      // (Clang makes no copy where there is one from another clause or for a
      // loop variable)
      if (!var || !src_var || !dst_var) { Unsupported("this item of a lastprivate clause", item->getExprLoc()); continue; }
      if (var->getType().getNonReferenceType()->isVariablyModifiedType()) { Unsupported(vla, item->getExprLoc()); continue; }
      const VarDecl *outer = cast<VarDecl>(OMP_bound_decl(var));
      bool first_copy = false;
      for (const Copy &copy : _copies)
        first_copy |= copy.orig->getCanonicalDecl() == var->getCanonicalDecl();
      if (!first_copy && !counters.count(var->getCanonicalDecl()) &&
          By_pragma(var, outer)) {
        Data_pragma(WN_PRAGMA_LASTLOCAL, outer);
        continue;
      }
      if (src_var->getType()->isArrayType() && !src_var->getType().isTriviallyCopyableType(ctx)) {
        Unsupported("a lastprivate array of objects with assignment operators", item->getExprLoc());
        continue;
      }
      Copy &copy = Get_copy(var);
      if (copy.copy == NULL)
        copy.copy = copy_var;
      copy.last = assign;
      copy.last_src = src_var;
      copy.last_dst = dst_var;
    }
  }
  for (const auto *clause : _dir->getClausesOfKind<OMPReductionClause>()) {
    auto priv = clause->privates().begin();
    auto lhs = clause->lhs_exprs().begin();
    auto rhs = clause->rhs_exprs().begin();
    auto op = clause->reduction_ops().begin();
    for (const Expr *item : clause->varlists()) {
      const VarDecl *var = Var_of(item), *copy_var = Var_of(*priv);
      const VarDecl *lhs_var = Var_of(*lhs), *rhs_var = Var_of(*rhs);
      const Expr *reduce = *op;
      ++priv; ++lhs; ++rhs; ++op;
      if (!var || !copy_var || !lhs_var || !rhs_var) { Unsupported("this item of a reduction clause", item->getExprLoc()); continue; }
      if (copy_var->getType()->isArrayType()) { Unsupported("an array in a reduction clause", item->getExprLoc()); continue; }
      const CallExpr *call = dyn_cast<CallExpr>(reduce);
      if (call && isa<OpaqueValueExpr>(call->getCallee())) { Unsupported("a user-defined reduction", item->getExprLoc()); continue; }
      const VarDecl *outer = cast<VarDecl>(OMP_bound_decl(var));
      const OPERATOR opr = Reduction_opr(clause, copy_var->getType());
      if (opr != OPERATOR_UNKNOWN && ctx.getTypeSize(copy_var->getType()) >= 32 &&
          By_pragma(var, outer)) {
        Data_pragma(WN_PRAGMA_REDUCTION, outer, opr);
        continue;
      }
      Copy &copy = Get_copy(var);
      copy.copy = copy_var;
      copy.reduce = reduce;
      copy.reduce_lhs = lhs_var;
      copy.reduce_rhs = rhs_var;
    }
  }
}

bool OMP_converter::Has_last_copy() const {
  for (const Copy &copy : _copies)
    if (copy.last)
      return true;
  return false;
}

bool OMP_converter::Has_reduce_copy() const {
  for (const Copy &copy : _copies)
    if (copy.reduce)
      return true;
  return false;
}

// Declare and initialize the copies; from here on the names mean them.
void OMP_converter::Make_copies() {
  bool first_and_last = false;
  for (Copy &copy : _copies) {
    if (copy.constructed)
      continue;
    copy.constructed = true;
    const QualType type = copy.copy->getType();
    if (copy.first && type->isArrayType()) {
      _builder->DeclBuilder().ConvertDecl(copy.copy);
      ST *st = ST_ptr(_builder->Get_decl_st(copy.copy));
      TY_IDX ty = ST_type(st), ptr = Make_Pointer_Type(ty);
      WN *size = WN_Intconst(MTYPE_U4, TY_size(ty));
      WN *value = WN_CreateMload(0, ptr, Address(copy.outer), size);
      Append(WN_CreateMstore(0, ptr, value, WN_Lda(Pointer_Mtype, 0, st), WN_COPY_Tree(size)));
      Set_ST_addr_saved(st);
    }
    else {
      if (copy.source)
        Bind(copy.source, copy.outer);
      Declare(copy.copy);
    }
    first_and_last |= copy.first && copy.last;
  }
  for (const Copy &copy : _copies)
    Bind(copy.orig, copy.copy);
  // no thread may change an original before all have read it
  if (first_and_last)
    Whole_barrier();
}

static bool Is_array_copy(const Copy &copy) { return copy.copy->getType()->isArrayType(); }

// After the last iteration, or at the end of the last section.
void OMP_converter::Last_assignments() {
  for (const Copy &copy : _copies) {
    if (!copy.last)
      continue;
    if (Is_array_copy(copy)) {
      ST *st = ST_ptr(_builder->Get_decl_st(copy.copy));
      TY_IDX ty = ST_type(st), ptr = Make_Pointer_Type(ty);
      WN *size = WN_Intconst(MTYPE_U4, TY_size(ty));
      WN *value = WN_CreateMload(0, ptr, WN_Lda(Pointer_Mtype, 0, st), size);
      Append(WN_CreateMstore(0, ptr, value, Address(copy.outer), WN_COPY_Tree(size)));
      Set_ST_addr_saved(st);
      continue;
    }
    Bind(copy.last_src, copy.copy);
    Bind(copy.last_dst, copy.outer);
    Append(_stmt.ConvertStmt(copy.last));
  }
}

WN *OMP_converter::Reduce_copies() {
  if (!Has_reduce_copy())
    return NULL;
  return Critical(Critical_name("__omp_reduction"), [&]() -> WN * {
    std::vector<Part> parts;
    for (const Copy &copy : _copies)
      if (copy.reduce)
        parts.push_back([this, &copy]() -> WN * {
          Bind(copy.reduce_lhs, copy.outer);
          Bind(copy.reduce_rhs, copy.copy);
          return _stmt.ConvertStmt(copy.reduce);
        });
    return Scope(parts);
  });
}

// ---- other clauses

void OMP_converter::Parallel_pragmas(std::vector<WN *> &pragmas) {
  for (const auto *clause : _dir->getClausesOfKind<OMPIfClause>())
    if (clause->getNameModifier() == OMPD_unknown || clause->getNameModifier() == OMPD_parallel)
      pragmas.push_back(Xpragma(WN_PRAGMA_IF, Value(clause->getCondition(), true)));
  if (const auto *clause = _dir->getSingleClause<OMPNumThreadsClause>())
    pragmas.push_back(Xpragma(WN_PRAGMA_NUMTHREADS, Value(clause->getNumThreads())));
  for (const auto *clause : _dir->getClausesOfKind<OMPCopyinClause>())
    for (const Expr *item : clause->varlists()) {
      const VarDecl *var = Var_of(item);
      if (!var || !var->getType().isTriviallyCopyableType(*_builder->Context()))
        Unsupported("an object with a copy assignment operator in a copyin clause", item->getExprLoc());
      else
        pragmas.push_back(Pragma(WN_PRAGMA_COPYIN, ST_ptr(_builder->Get_decl_st(var))));
    }
}

void OMP_converter::Loop_pragmas(std::vector<WN *> &pragmas) {
  if (const auto *clause = _dir->getSingleClause<OMPOrderedClause>()) {
    if (clause->getNumForLoops())
      Unsupported("ordered with a number of loops", clause->getLocStart());
    pragmas.push_back(Pragma(WN_PRAGMA_ORDERED));
  }
  if (const auto *clause = _dir->getSingleClause<OMPScheduleClause>()) {
    WN_PRAGMA_SCHEDTYPE_KIND kind = WN_PRAGMA_SCHEDTYPE_SIMPLE;
    switch (clause->getScheduleKind()) {
      case OMPC_SCHEDULE_dynamic: kind = WN_PRAGMA_SCHEDTYPE_DYNAMIC; break;
      case OMPC_SCHEDULE_guided:  kind = WN_PRAGMA_SCHEDTYPE_GSS; break;
      case OMPC_SCHEDULE_runtime: kind = WN_PRAGMA_SCHEDTYPE_RUNTIME; break;
      default: break;    // static, and auto
    }
    pragmas.push_back(Pragma(WN_PRAGMA_MPSCHEDTYPE, NULL, kind));
    if (const Expr *chunk = clause->getChunkSize())
      pragmas.push_back(Xpragma(WN_PRAGMA_CHUNKSIZE, Value(chunk)));
  }
}

// ---- parallel, for, sections, single

// The copies live inside the region, with each thread.
WN *OMP_converter::Region_with_copies(WN_PRAGMA_ID kind, std::vector<WN *> pragmas,
                                      const Part &body) {
  pragmas.insert(pragmas.end(), _data.begin(), _data.end());
  _data.clear();
  return Make_region(kind, pragmas, true, [&]() -> WN * {
    std::vector<Part> parts;
    if (!_copies.empty())
      parts.push_back([&]() -> WN * { Make_copies(); return NULL; });
    parts.push_back(body);
    if (Has_reduce_copy())
      parts.push_back([&]() -> WN * { return Reduce_copies(); });
    return Scope(parts);
  });
}

// The region of a loop or of sections holds nothing else, so the copies live
// around it.
WN *OMP_converter::Work_with_copies(const std::function<WN *(bool nowait)> &work, bool nowait) {
  const bool late = Has_reduce_copy() || Has_last_copy();
  std::vector<Part> parts;
  if (!_copies.empty())
    parts.push_back([&]() -> WN * { Make_copies(); return NULL; });
  parts.push_back([&]() -> WN * { return work(nowait || late); });
  if (Has_reduce_copy())
    parts.push_back([&]() -> WN * { return Reduce_copies(); });
  if (late && !nowait)
    parts.push_back([&]() -> WN * { Whole_barrier(); return NULL; });
  return Scope(parts);
}

WN *OMP_converter::Parallel(const Part &body) {
  std::vector<WN *> pragmas;
  Parallel_pragmas(pragmas);
  return Region_with_copies(WN_PRAGMA_PARALLEL_BEGIN, pragmas, body);
}

// i + step, i += step, ++i ... of a loop: the step
static const Expr *Loop_step(const Expr *inc, const VarDecl *var, bool &negative, INT &constant) {
  constant = 0;
  negative = false;
  inc = inc->IgnoreParenImpCasts();
  if (const ExprWithCleanups *full = dyn_cast<ExprWithCleanups>(inc))
    inc = full->getSubExpr()->IgnoreParenImpCasts();
  if (const UnaryOperator *op = dyn_cast<UnaryOperator>(inc)) {
    if (!op->isIncrementDecrementOp() || Var_of(op->getSubExpr()) != var)
      return NULL;
    constant = op->isIncrementOp() ? 1 : -1;
    return inc;
  }
  const BinaryOperator *op = dyn_cast<BinaryOperator>(inc);
  if (!op || Var_of(op->getLHS()) != var)
    return NULL;
  if (op->getOpcode() == BO_AddAssign || op->getOpcode() == BO_SubAssign) {
    negative = op->getOpcode() == BO_SubAssign;
    return op->getRHS();
  }
  if (op->getOpcode() != BO_Assign)
    return NULL;
  op = dyn_cast<BinaryOperator>(op->getRHS()->IgnoreParenImpCasts());
  if (!op || (op->getOpcode() != BO_Add && op->getOpcode() != BO_Sub))
    return NULL;
  if (Var_of(op->getLHS()) == var) {
    negative = op->getOpcode() == BO_Sub;
    return op->getRHS();
  }
  if (op->getOpcode() == BO_Add && Var_of(op->getRHS()) == var)
    return op->getLHS();
  return NULL;
}

static bool Same_integer(const Expr *expr, QualType type) {
  return expr->getType()->isIntegerType() && !expr->getType()->isDependentType() &&
         expr->getType().getCanonicalType().getUnqualifiedType() ==
         type.getCanonicalType().getUnqualifiedType();
}

// A single loop over an int or long variable becomes a DO loop over that
// variable, as with the default front end; the optimizer knows these best.
bool OMP_converter::Plain_loop(const OMPLoopDirective *loop, bool combined, bool nowait,
                               WN *&result) {
  if (loop->getCollapsedNumber() != 1 || Has_last_copy())
    return false;
  const ForStmt *stmt = dyn_cast<ForStmt>(Body());
  if (!stmt || !stmt->getInit() || !stmt->getCond() || !stmt->getInc() ||
      stmt->getConditionVariable())
    return false;
  const VarDecl *var = NULL;
  const Expr *start = NULL;
  const bool declared = isa<DeclStmt>(stmt->getInit());
  if (declared) {
    const DeclStmt *decl = cast<DeclStmt>(stmt->getInit());
    var = decl->isSingleDecl() ? dyn_cast<VarDecl>(decl->getSingleDecl()) : NULL;
    start = var ? var->getInit() : NULL;
  }
  else if (const BinaryOperator *op = dyn_cast<BinaryOperator>(stmt->getInit()))
    if (op->getOpcode() == BO_Assign) {
      var = Var_of(op->getLHS());
      start = op->getRHS();
    }
  if (!var || !start)
    return false;
  const VarDecl *outer = cast<VarDecl>(OMP_bound_decl(var));
  const QualType type = outer->getType();
  if (!type->isSignedIntegerType() || type->isEnumeralType() || type.isVolatileQualified() ||
      (_builder->Context()->getTypeSize(type) != 32 && _builder->Context()->getTypeSize(type) != 64) ||
      !(outer->isLocalVarDecl() || isa<ParmVarDecl>(outer)) || outer->isStaticLocal() ||
      !By_pragma(var, outer) || !Same_integer(start, type))
    return false;
  const BinaryOperator *cond = dyn_cast<BinaryOperator>(stmt->getCond()->IgnoreParenImpCasts());
  if (!cond || !cond->isRelationalOp())
    return false;
  const Expr *lhs = cond->getLHS(), *end = cond->getRHS();
  BinaryOperatorKind compare = cond->getOpcode();
  if (Var_of(lhs) != var) {
    std::swap(lhs, end);
    compare = BinaryOperator::reverseComparisonOp(compare);
  }
  if (Var_of(lhs) != var || !Same_integer(lhs, type) || !Same_integer(end, type))
    return false;
  bool negative;
  INT constant;
  const Expr *step = Loop_step(stmt->getInc(), var, negative, constant);
  if (!step || (!constant && !Same_integer(step, type)))
    return false;

  std::vector<WN *> pragmas;
  if (combined)
    Parallel_pragmas(pragmas);
  WN *start_wn = Value(start), *end_wn = Value(end), *step_wn;
  const TYPE_ID mtype = _builder->Context()->getTypeSize(type) == 32 ? MTYPE_I4 : MTYPE_I8;
  if (constant)
    step_wn = WN_Intconst(mtype, constant);
  else {
    step_wn = Value(step);
    if (negative)
      step_wn = WN_Neg(mtype, step_wn);
  }
  Loop_pragmas(pragmas);
  if (nowait)
    pragmas.push_back(Pragma(WN_PRAGMA_NOWAIT));
  pragmas.insert(pragmas.end(), _data.begin(), _data.end());
  _data.clear();

  OPERATOR opr = compare == BO_LT ? OPR_LT : compare == BO_LE ? OPR_LE :
                 compare == BO_GT ? OPR_GT : OPR_GE;
  result = Make_region(combined ? WN_PRAGMA_PARALLEL_DO : WN_PRAGMA_PDO_BEGIN, pragmas, true,
                       [&]() -> WN * {
    if (declared)
      _builder->DeclBuilder().ConvertDecl(var);
    ST *index = ST_ptr(_builder->Get_decl_st(outer));
    Add_local(*open_regions.back(), ST_st_idx(index));
    WN *body = WN_CreateBlock();
    WN_Set_Linenum(body, _pos);
    std::vector<Part> parts;
    parts.push_back([&]() -> WN * { return _stmt.Convert_iteration(stmt->getBody()); });
    WN *stmts = Scope(parts);
    if (stmts)
      WN_INSERT_BlockLast(body, stmts);
    TY_IDX ty = ST_type(index);
    if (ST_addr_saved(index) || ST_addr_passed(index)) {
      // the body can take the variable's address, but not that of a DO index
      ST *user = index;
      index = Gen_Temp_Symbol(MTYPE_To_TY(mtype), "__omp_index");
      ty = ST_type(index);
      WN *set = WN_Stid(mtype, 0, user, ST_type(user), Ldid(index));
      WN_Set_Linenum(set, _pos);
      WN_INSERT_BlockFirst(body, set);
    }
    WN *init = WN_Stid(mtype, 0, index, ty, start_wn);
    WN *test = WN_CreateExp2(OPCODE_make_op(opr, MTYPE_I4, mtype),
                             WN_Ldid(mtype, 0, index, ty), end_wn);
    WN *next = WN_Stid(mtype, 0, index, ty,
                       WN_Add(mtype, WN_Ldid(mtype, 0, index, ty), step_wn));
    WN_Set_Linenum(init, _pos);
    WN_Set_Linenum(next, _pos);
    WN *wn = WN_CreateDO(WN_CreateIdname(0, index), init, test, next, body, NULL);
    WN_Set_Linenum(wn, _pos);
    return wn;
  });
  return true;
}

// Any other loop nest, over its iteration number.  Clang has made the
// expressions that compute the user's variables from that.
WN *OMP_converter::Counted_loop(const OMPLoopDirective *loop, bool combined, bool nowait) {
  ASTContext &ctx = *_builder->Context();
  std::vector<WN *> pragmas;
  if (combined)
    Parallel_pragmas(pragmas);

  // what the expressions share, computed once
  if (const DeclStmt *shared = dyn_cast_or_null<DeclStmt>(loop->getPreInits()))
    for (const Decl *decl : shared->decls()) {
      const VarDecl *var = cast<VarDecl>(decl);
      VarDecl *value = VarDecl::Create(ctx, const_cast<DeclContext *>(var->getDeclContext()),
                                       var->getLocation(), var->getLocation(),
                                       var->getIdentifier(), var->getType(), NULL, SC_None);
      value->setInit(const_cast<Expr *>(var->getInit()));
      Declare(value);
      Bind(var, value);
    }

  std::vector<ST_IDX> locals;
  for (size_t i = 0; i < loop->counters().size(); i++) {
    const VarDecl *var = Var_of(loop->counters()[i]);
    const VarDecl *copy = Var_of(loop->private_counters()[i]);
    // (an iterator class has its copy already, made by Loop_directive)
    if (!copy->getType()->isRecordType()) {
      _builder->DeclBuilder().ConvertDecl(copy);
      locals.push_back(_builder->Get_decl_st(copy));
      Bind(var, copy);
    }
  }
  for (const Expr *init : loop->inits())
    Append(_stmt.ConvertStmt(init));

  ST *count = Gen_Temp_Symbol(MTYPE_To_TY(MTYPE_I8), "__omp_count");
  WN *any = Value(loop->getPreCond(), true);
  Store(count, WN_Intconst(MTYPE_I8, 0));
  WN *then_block = WhirlBlockUtil::nwBlock();
  WN_Set_Linenum(then_block, _pos);
  WN *last;
  {
    WhirlExprBuilder expr_bldr(_builder);
    last = expr_bldr.ConvertToNode(loop->getLastIteration());
  }
  if (MTYPE_byte_size(WN_rtype(last)) < 8)
    last = WN_Cvt(WN_rtype(last), MTYPE_I8, last);
  Store(count, WN_Add(MTYPE_I8, last, WN_Intconst(MTYPE_I8, 1)));
  WhirlBlockUtil::popCurrentBlock();
  WN *else_block = WN_CreateBlock();
  WN_Set_Linenum(else_block, _pos);
  Append(WN_CreateIf(any, then_block, else_block));

  Loop_pragmas(pragmas);
  if (nowait)
    pragmas.push_back(Pragma(WN_PRAGMA_NOWAIT));
  pragmas.insert(pragmas.end(), _data.begin(), _data.end());
  _data.clear();
  return Make_region(combined ? WN_PRAGMA_PARALLEL_DO : WN_PRAGMA_PDO_BEGIN, pragmas, true,
                     [&]() -> WN * {
    for (ST_IDX st : locals)
      Add_local(*open_regions.back(), st);
    ST *index = Gen_Temp_Symbol(MTYPE_To_TY(MTYPE_I8), "__omp_iteration");
    WN *body = WN_CreateBlock();
    WN_Set_Linenum(body, _pos);
    std::vector<Part> parts;
    parts.push_back([&]() -> WN * {
      const VarDecl *var = Var_of(loop->getIterationVariable());
      _builder->DeclBuilder().ConvertDecl(var);
      ST *st = ST_ptr(_builder->Get_decl_st(var));
      Store(st, Ldid(index));
      return NULL;
    });
    for (const Expr *update : loop->updates())
      parts.push_back([this, update]() -> WN * { return _stmt.ConvertStmt(update); });
    parts.push_back([&]() -> WN * { return _stmt.Convert_iteration(loop->getBody()); });
    if (Has_last_copy())
      parts.push_back([&]() -> WN * {
        WN *block = WhirlBlockUtil::nwBlock();
        WN_Set_Linenum(block, _pos);
        // a loop variable has the value that the serial loop leaves it
        for (size_t i = 0; i < loop->counters().size(); i++)
          for (const Copy &copy : _copies)
            if (copy.last && copy.orig->getCanonicalDecl() ==
                             Var_of(loop->counters()[i])->getCanonicalDecl())
              Append(_stmt.ConvertStmt(loop->finals()[i]));
        Last_assignments();
        WhirlBlockUtil::popCurrentBlock();
        WN *none = WN_CreateBlock();
        WN_Set_Linenum(none, _pos);
        return WN_CreateIf(WN_EQ(MTYPE_I8, WN_Add(MTYPE_I8, Ldid(index), WN_Intconst(MTYPE_I8, 1)),
                                 Ldid(count)), block, none);
      });
    WN *stmts = Scope(parts);
    if (stmts)
      WN_INSERT_BlockLast(body, stmts);
    TY_IDX ty = ST_type(index);
    WN *init = WN_Stid(MTYPE_I8, 0, index, ty, WN_Intconst(MTYPE_I8, 0));
    WN *next = WN_Stid(MTYPE_I8, 0, index, ty,
                       WN_Add(MTYPE_I8, Ldid(index), WN_Intconst(MTYPE_I8, 1)));
    WN_Set_Linenum(init, _pos);
    WN_Set_Linenum(next, _pos);
    WN *wn = WN_CreateDO(WN_CreateIdname(0, index), init,
                         WN_LT(MTYPE_I8, Ldid(index), Ldid(count)), next, body, NULL);
    WN_Set_Linenum(wn, _pos);
    return wn;
  });
}

WN *OMP_converter::Loop(const OMPLoopDirective *loop, bool combined, bool nowait) {
  WN *result = NULL;
  if (Plain_loop(loop, combined, nowait, result))
    return result;
  return Counted_loop(loop, combined, nowait);
}

WN *OMP_converter::Loop_directive(const OMPLoopDirective *loop, bool combined, bool nowait) {
  for (const auto *clause : _dir->getClausesOfKind<OMPLinearClause>())
    for (const Expr *item : clause->varlists())
      Unsupported("a linear clause on a parallel loop", item->getExprLoc());
  Data_clauses();
  // The last value of a loop variable comes from the copy the loop uses.
  for (size_t i = 0; i < loop->counters().size(); i++) {
    const VarDecl *var = Var_of(loop->counters()[i]);
    const VarDecl *counter = Var_of(loop->private_counters()[i]);
    if (!var || !counter) {
      Unsupported("this loop variable", loop->counters()[i]->getExprLoc());
      continue;
    }
    bool named = false;
    for (Copy &copy : _copies)
      if (copy.orig->getCanonicalDecl() == var->getCanonicalDecl()) {
        copy.copy = counter;
        copy.constructed = !counter->getType()->isRecordType();
        named = true;
      }
    if (!named && counter->getType()->isRecordType())
      Get_copy(var).copy = counter;
  }
  if (_failed)
    return NULL;

  if (combined && !_copies.empty())
    return Split_parallel([loop](OMP_converter &inner) -> WN * {
      return inner.Loop_directive(loop, false, true);
    });
  if (combined) {
    std::vector<Part> parts;
    parts.push_back([&]() -> WN * { return Loop(loop, true, false); });
    return Scope(parts);
  }
  return Work_with_copies([&](bool skip) -> WN * { return Loop(loop, false, skip); }, nowait);
}

// A parallel region with a loop or sections in it, for a combined directive
// that needs copies made between the two.
WN *OMP_converter::Split_parallel(const std::function<WN *(OMP_converter &)> &work) {
  _copies.clear();
  _data.clear();
  _named.clear();
  std::vector<Part> parts;
  parts.push_back([&]() -> WN * {
    return Parallel([&]() -> WN * {
      OMP_converter inner(_builder, _stmt, _dir);
      return work(inner);
    });
  });
  return Scope(parts);
}

WN *OMP_converter::Sections(bool combined, bool nowait) {
  std::vector<const Stmt *> sections;
  for (const Stmt *stmt : cast<CompoundStmt>(Body())->body()) {
    if (const OMPSectionDirective *section = dyn_cast<OMPSectionDirective>(stmt))
      stmt = section->getAssociatedStmt();
    while (const CapturedStmt *captured = dyn_cast<CapturedStmt>(stmt))
      stmt = captured->getCapturedStmt();
    sections.push_back(stmt);
  }
  if (sections.empty()) {
    if (!combined && !nowait)
      Whole_barrier();
    return NULL;
  }
  std::vector<WN *> pragmas;
  if (combined)
    Parallel_pragmas(pragmas);
  if (nowait)
    pragmas.push_back(Pragma(WN_PRAGMA_NOWAIT));
  pragmas.insert(pragmas.end(), _data.begin(), _data.end());
  _data.clear();
  return Make_region(combined ? WN_PRAGMA_PARALLEL_SECTIONS : WN_PRAGMA_PSECTION_BEGIN,
                     pragmas, true, [&]() -> WN * {
    for (size_t i = 0; i < sections.size(); i++) {
      Append(Pragma(WN_PRAGMA_SECTION));
      std::vector<Part> parts;
      parts.push_back([&]() -> WN * { return _stmt.ConvertStmt(sections[i]); });
      if (i + 1 == sections.size() && Has_last_copy())
        parts.push_back([&]() -> WN * { Last_assignments(); return NULL; });
      Append(Scope(parts));
    }
    return NULL;
  });
}

WN *OMP_converter::Sections_directive(bool combined, bool nowait) {
  Data_clauses();
  if (_failed)
    return NULL;
  if (combined && !_copies.empty())
    return Split_parallel([](OMP_converter &inner) -> WN * {
      return inner.Sections_directive(false, true);
    });
  if (combined) {
    std::vector<Part> parts;
    parts.push_back([&]() -> WN * { return Sections(true, false); });
    return Scope(parts);
  }
  return Work_with_copies([&](bool skip) -> WN * { return Sections(false, skip); }, nowait);
}

WN *OMP_converter::Single() {
  // For copyprivate of an object that a pragma cannot copy, the thread that
  // ran the block sends the others the address of its own.
  struct Sent {
    const VarDecl *outer, *address, *src, *dst;
    const Expr *assign;
  };
  std::vector<Sent> sent;
  ASTContext &ctx = *_builder->Context();
  std::vector<WN *> pragmas;
  Data_clauses();
  for (const auto *clause : _dir->getClausesOfKind<OMPCopyprivateClause>()) {
    auto src = clause->source_exprs().begin();
    auto dst = clause->destination_exprs().begin();
    auto op = clause->assignment_ops().begin();
    for (const Expr *item : clause->varlists()) {
      const VarDecl *var = Var_of(item);
      Sent one = { NULL, NULL, Var_of(*src), Var_of(*dst), *op };
      ++src; ++dst; ++op;
      if (!var || !one.src || !one.dst) { Unsupported("this item of a copyprivate clause", item->getExprLoc()); continue; }
      const QualType type = var->getType().getNonReferenceType();
      if (type->isVariablyModifiedType()) { Unsupported("a variable-length array in a copyprivate clause", item->getExprLoc()); continue; }
      one.outer = cast<VarDecl>(OMP_bound_decl(var));
      if (By_pragma(var, one.outer)) {
        pragmas.push_back(Pragma(WN_PRAGMA_COPYPRIVATE, ST_ptr(_builder->Get_decl_st(one.outer))));
        continue;
      }
      if (type->isArrayType()) { Unsupported("this array in a copyprivate clause", item->getExprLoc()); continue; }
      one.address = VarDecl::Create(ctx, const_cast<DeclContext *>(var->getDeclContext()),
                                    _dir->getLocStart(), _dir->getLocStart(),
                                    &ctx.Idents.get("__omp_sent"),
                                    ctx.getLValueReferenceType(type), NULL, SC_None);
      sent.push_back(one);
    }
  }
  if (_failed)
    return NULL;
  if (Has<OMPNowaitClause>())
    pragmas.push_back(Pragma(WN_PRAGMA_NOWAIT));

  std::vector<Part> parts;
  parts.push_back([&]() -> WN * {
    for (const Sent &one : sent) {
      _builder->DeclBuilder().ConvertDecl(one.address);
      pragmas.push_back(Pragma(WN_PRAGMA_COPYPRIVATE, ST_ptr(_builder->Get_decl_st(one.address))));
    }
    return Region_with_copies(WN_PRAGMA_SINGLE_PROCESS_BEGIN, pragmas, [&]() -> WN * {
      std::vector<Part> inside;
      inside.push_back([&]() -> WN * { return _stmt.ConvertStmt(Body()); });
      inside.push_back([&]() -> WN * {
        for (const Sent &one : sent)
          Store(ST_ptr(_builder->Get_decl_st(one.address)), Address(one.outer));
        return NULL;
      });
      return Scope(inside);
    });
  });
  for (const Sent &one : sent)
    parts.push_back([&]() -> WN * {
      Binding_scope scope;
      Bind(one.src, one.address);
      Bind(one.dst, one.outer);
      WN *block = WhirlBlockUtil::nwBlock();
      WN_Set_Linenum(block, _pos);
      Append(_stmt.ConvertStmt(one.assign));
      WhirlBlockUtil::popCurrentBlock();
      WN *none = WN_CreateBlock();
      WN_Set_Linenum(none, _pos);
      return WN_CreateIf(WN_NE(Pointer_Mtype, Ldid(ST_ptr(_builder->Get_decl_st(one.address))),
                               Address(one.outer)), block, none);
    });
  if (!sent.empty())
    parts.push_back([&]() -> WN * { Whole_barrier(); return NULL; });
  return Scope(parts);
}

// ---- atomic

// Put copies of VALUE in place of the loads of ST.
static WN *Substitute(WN *wn, ST *st, WN *value) {
  if (WN_operator(wn) == OPR_LDID && WN_st(wn) == st)
    return WN_COPY_Tree(value);
  for (INT i = 0; i < WN_kid_count(wn); i++)
    WN_kid(wn, i) = Substitute(WN_kid(wn, i), st, value);
  return wn;
}

static bool Has_store_or_call(WN *wn) {
  if (WN_operator(wn) == OPR_COMMA || WN_operator(wn) == OPR_RCOMMA ||
      WN_operator(wn) == OPR_BLOCK)
    return true;
  for (INT i = 0; i < WN_kid_count(wn); i++)
    if (Has_store_or_call(WN_kid(wn, i)))
      return true;
  return false;
}

WN *OMP_converter::Atomic(const OMPAtomicDirective *atomic) {
  if (Has<OMPCaptureClause>()) {
    Unsupported("atomic capture");
    return NULL;
  }
  const Expr *x = atomic->getX()->IgnoreParenImpCasts();
  const QualType type = x->getType();
  const TYPE_ID mtype = TY_mtype(_builder->TB().ConvertType(type));
  // What the lowering can do without a lock, or with its own for the small
  // types, whose reads and writes are single instructions anyway.
  bool native = !x->refersToBitField();
  switch (mtype) {
    case MTYPE_I1: case MTYPE_I2: case MTYPE_I4:
    case MTYPE_U1: case MTYPE_U2: case MTYPE_U4: case MTYPE_F4:
      break;
    case MTYPE_I8: case MTYPE_U8: case MTYPE_F8:
      native &= !Is_Target_32bit();
      break;
    default:
      native = false;
  }
  Note_mp();
  const bool access = Has<OMPReadClause>() || Has<OMPWriteClause>();
  std::vector<Part> parts;
  if (!native)
    parts.push_back([&]() -> WN * {
      return Critical(Critical_name("__omp_atomic"),
                      [&]() -> WN * { return _stmt.ConvertStmt(Body()); });
    });
  else if (access) {
    // the barriers keep the access where it is
    parts.push_back([&]() -> WN * { Append(WN_CreateBarrier(TRUE, 0)); return NULL; });
    parts.push_back([&]() -> WN * { return _stmt.ConvertStmt(Body()); });
    parts.push_back([&]() -> WN * { Append(WN_CreateBarrier(FALSE, 0)); return NULL; });
  }
  else {
    // the address and the operand are computed before the operation
    ST *address = NULL, *direct = NULL, *old = NULL, *operand = NULL;
    TY_IDX x_ty = _builder->TB().ConvertType(type);
    const BinaryOperator *update =
      cast<BinaryOperator>(atomic->getUpdateExpr()->IgnoreParenImpCasts());
    const OpaqueValueExpr *lhs = cast<OpaqueValueExpr>(update->getLHS()->IgnoreImpCasts());
    const OpaqueValueExpr *rhs = cast<OpaqueValueExpr>(update->getRHS()->IgnoreImpCasts());
    if (!atomic->isXLHSInRHSPart())
      std::swap(lhs, rhs);
    parts.push_back([&]() -> WN * {
      WhirlExprBuilder expr_bldr(_builder);
      WN *addr = expr_bldr.ConvertExpr(x).GetLValue();
      if (WN_operator(addr) == OPR_LDA && WN_lda_offset(addr) == 0 &&
          ST_class(WN_st(addr)) == CLASS_VAR && ST_type(WN_st(addr)) == x_ty)
        direct = WN_st(addr);
      else {
        if (WN_operator(addr) == OPR_LDA)
          Set_ST_addr_saved(WN_st(addr));
        address = Gen_Temp_Symbol(Make_Pointer_Type(x_ty), "__omp_address");
        Store(address, addr);
      }
      TY_IDX ty = _builder->TB().ConvertType(rhs->getType());
      operand = Gen_Temp_Symbol(ty, "__omp_operand");
      Store(operand, expr_bldr.ConvertToNode(atomic->getExpr()));
      return NULL;
    });
    parts.push_back([&]() -> WN * {
      old = Gen_Temp_Symbol(x_ty, "__omp_old");
      _builder->DeclBuilder().AddOpaqueValue(lhs, ST_st_idx(old));
      _builder->DeclBuilder().AddOpaqueValue(rhs, ST_st_idx(operand));
      WhirlExprBuilder expr_bldr(_builder);
      WN *value = expr_bldr.ConvertToNode(atomic->getUpdateExpr());
      FmtAssert(!Has_store_or_call(value), ("statement in the value of an atomic update"));
      const TY_IDX ptr = Make_Pointer_Type(x_ty);
      WN *load = direct ? Ldid(direct)
                        : WN_Iload(mtype, 0, x_ty, WN_Ldid(Pointer_Mtype, 0, address, ptr));
      value = Substitute(value, old, load);
      WN *store = direct ? WN_Stid(mtype, 0, direct, x_ty, value)
                         : WN_Istore(mtype, 0, ptr, WN_Ldid(Pointer_Mtype, 0, address, ptr), value);
      Append(Pragma(WN_PRAGMA_ATOMIC));
      return store;
    });
  }
  return Scope(parts);
}

// ---- directives that run on the spot: simd and task

WN *OMP_converter::Sequential(bool copies) {
  if (copies)
    Data_clauses(false);
  if (_failed)
    return NULL;
  std::vector<Part> parts;
  if (!_copies.empty())
    parts.push_back([&]() -> WN * { Make_copies(); return NULL; });
  parts.push_back([&]() -> WN * { return _stmt.ConvertStmt(Body()); });
  return Scope(parts);
}

WN *OMP_converter::Convert() {
  const Part body = [&]() -> WN * { return _stmt.ConvertStmt(Body()); };
  const bool nowait = Has<OMPNowaitClause>();
  std::vector<Part> parts;
  switch (_dir->getDirectiveKind()) {
    case OMPD_parallel:
      Data_clauses();
      if (_failed)
        return NULL;
      parts.push_back([&]() -> WN * { return Parallel(body); });
      return Scope(parts);
    case OMPD_for:
    case OMPD_for_simd:
      return Loop_directive(cast<OMPLoopDirective>(_dir), false, nowait);
    case OMPD_parallel_for:
    case OMPD_parallel_for_simd:
      return Loop_directive(cast<OMPLoopDirective>(_dir), true, false);
    case OMPD_sections:
      return Sections_directive(false, nowait);
    case OMPD_parallel_sections:
      return Sections_directive(true, false);
    case OMPD_single:
      return Single();
    case OMPD_master:
      parts.push_back([&]() -> WN * {
        return Make_region(WN_PRAGMA_MASTER_BEGIN, std::vector<WN *>(), false,
                           [&]() -> WN * { return Scope(std::vector<Part>(1, body)); });
      });
      return Scope(parts);
    case OMPD_critical: {
      Note_mp();
      const DeclarationNameInfo &name = cast<OMPCriticalDirective>(_dir)->getDirectiveName();
      return Critical(name.getName() ? Critical_name(name.getAsString().c_str()) : NULL, body);
    }
    case OMPD_ordered:
      if (!_dir->hasAssociatedStmt()) {
        Unsupported("ordered with a depend clause");
        return NULL;
      }
      Note_mp();
      parts.push_back([&]() -> WN * {
        Append(Pragma(WN_PRAGMA_ORDERED_BEGIN));
        Append(WN_CreateBarrier(FALSE, 0));
        return NULL;
      });
      parts.push_back(body);
      parts.push_back([&]() -> WN * {
        Append(WN_CreateBarrier(TRUE, 0));
        Append(Pragma(WN_PRAGMA_ORDERED_END));
        return NULL;
      });
      return Scope(parts);
    case OMPD_barrier:
      Note_mp();
      return Pragma(WN_PRAGMA_BARRIER);
    case OMPD_flush:
      Append(WN_CreateBarrier(TRUE, 0));
      Append(WN_Create_Intrinsic(OPC_VINTRINSIC_CALL, INTRN_SYNCHRONIZE, 0, NULL));
      return WN_CreateBarrier(FALSE, 0);
    case OMPD_atomic:
      return Atomic(cast<OMPAtomicDirective>(_dir));
    case OMPD_simd:
    case OMPD_task:
    case OMPD_taskgroup:
      return Sequential(true);
    // a task is finished where it is met
    case OMPD_taskwait:
    case OMPD_taskyield:
      return NULL;
    default:
      Unsupported((std::string("the directive '") +
                   getOpenMPDirectiveName(_dir->getDirectiveKind()) + "'").c_str());
      return NULL;
  }
}

WN *Convert_OMP_directive(WhirlBuilder *builder, WhirlStmtBuilder &stmt,
                          const OMPExecutableDirective *dir) {
  OMP_converter converter(builder, stmt, dir);
  return converter.Convert();
}

void OMP_unsupported(WhirlBuilder *builder, const char *what, SourceLocation loc) {
  DiagnosticsEngine &diags = builder->DiagEngine();
  const unsigned id = diags.getCustomDiagID(DiagnosticsEngine::Error,
                        "OpenMP: %0 is not supported by this compiler");
  diags.Report(loc, id) << what;
}

void Convert_OMP_threadprivate(WhirlBuilder *builder, const OMPThreadPrivateDecl *decl) {
  for (const Expr *item : decl->varlists()) {
    const VarDecl *var = Var_of(item);
    if (var == NULL)
      continue;
    if (!var->getType().isTrivialType(*builder->Context())) {
      DiagnosticsEngine &diags = builder->DiagEngine();
      const unsigned id = diags.getCustomDiagID(DiagnosticsEngine::Error,
        "OpenMP: a threadprivate object with a constructor or destructor is not supported by this compiler");
      diags.Report(item->getExprLoc(), id);
      continue;
    }
    Set_ST_is_thread_private(ST_ptr(builder->Get_var_st(var)));
  }
}

} // namespace wgen
