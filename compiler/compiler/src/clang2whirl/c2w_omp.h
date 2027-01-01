/*
  Path64: OpenMP for psclang; see c2w_omp.cxx.

  This program is free software; you can redistribute it and/or modify it
  under the terms of version 2 of the GNU General Public License as
  published by the Free Software Foundation.
*/

#ifndef CLANG2WHIRL_OMP_H
#define CLANG2WHIRL_OMP_H

#include <functional>
#include "clangdecl.h"
#include "open64decl.h"
#include "clanginc.h"

namespace clang {
class OMPExecutableDirective;
class OMPThreadPrivateDecl;
}

namespace wgen {

class WhirlBuilder;
class WhirlStmtBuilder;

// The declaration that a reference to DECL means here: DECL, or a private copy.
const clang::ValueDecl *OMP_bound_decl(const clang::ValueDecl *decl);

// What Clang's name for an expression in a clause stands for, or NULL.
const clang::Expr *OMP_captured_expr(const clang::ValueDecl *decl);

WN *Convert_OMP_directive(WhirlBuilder *builder, WhirlStmtBuilder &stmt,
                          const clang::OMPExecutableDirective *dir);

// Report a construct that has no conversion, as an error of the compilation.
void OMP_unsupported(WhirlBuilder *builder, const char *what, clang::SourceLocation loc);

void Convert_OMP_threadprivate(WhirlBuilder *builder,
                               const clang::OMPThreadPrivateDecl *decl);

// While it lives, conversion starts afresh with cleanups and handlers, for the
// statements of a region that no exception leaves.
class MP_region_state {
  struct Saved;
  Saved *_saved;
  MP_region_state(const MP_region_state &);
  MP_region_state &operator=(const MP_region_state &);
public:
  MP_region_state();
  ~MP_region_state();
};

} // namespace wgen

#endif /* CLANG2WHIRL_OMP_H */
