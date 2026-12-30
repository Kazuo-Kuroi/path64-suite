// Calls that return a pointer to a member function, in all kinds of places.
// With -m32 it is returned in memory, and the default front end stopped at
// calls whose result was unused, an argument or part of another expression.
// (check.py does not use -m32.)
#include <cassert>

#define NOINLINE __attribute__((noinline))

struct A { int a; };
struct B {
  int b;
  int f1(int x) { return b + x; }
  int f2(int x) { return b * x; }
  virtual int f3(int x) { return b - x; }
  B() : b(10) {}
};
struct D : A, B { int d; int f3(int x) { return d + x; } D() : d(1000) {} };
typedef int (B::*PB)(int);
typedef int (D::*PD)(int);
typedef PB (*F)(int);

int calls;
NOINLINE PB pick(int i) {
  ++calls;
  switch (i) { case 1: return &B::f1; case 2: return &B::f2; case 3: return &B::f3; }
  return 0;
}
NOINLINE int use(PB p) { D d; return p ? (d.*p)(5) : -1; }
NOINLINE int two(int x, PB p, PB q, int y) { return x * 1000000 + use(p) * 10000 + use(q) * 10 + y; }
struct T { int k; PB f; int e; };
struct TT { int x; T t[2]; };
struct H { int x; PB f; H(int i) : x(i), f(pick(i)) {} };
NOINLINE PB either(int i) { return i ? pick(i) : pick(1); }
NOINLINE PD convert(int i) { return pick(i); }
NOINLINE int indirect(F q, int i) { q(i); return use(q(i)); }
NOINLINE T aggregate(int i) { T t = { i, pick(i), i + 1 }; return t; }

int main() {
  pick(1); assert(calls == 1);
  assert(use(pick(1)) == 15 && use(pick(2)) == 50 && use(pick(3)) == 1005 && use(pick(0)) == -1);
  assert(two(1, pick(1), pick(2), 4) == 1150504);
  assert(use(either(0)) == 15 && use(either(2)) == 50);
  calls = 0; assert(indirect(pick, 3) == 1005 && calls == 2);
  for (int i = 0; i < 4; ++i) {
    PB p; calls = 0; p = i ? pick(i) : 0;
    assert(calls == (i != 0) && use(p) == use(pick(i)));
    calls = 0; assert((i > 1 && pick(i)) == (i > 1) && calls == (i > 1));
    PB q = (++calls, pick(i)); assert(use(q) == use(p));
  }
  T t = aggregate(2); assert(t.k == 2 && use(t.f) == 50 && t.e == 3);
  TT tt = { 7, { { 1, pick(2), 3 }, { 4, pick(3), 6 } } };
  assert(tt.x == 7 && tt.t[0].k == 1 && use(tt.t[0].f) == 50 && tt.t[0].e == 3);
  assert(tt.t[1].k == 4 && use(tt.t[1].f) == 1005 && tt.t[1].e == 6);
  PB a[3] = { pick(1), pick(3) }; assert(use(a[0]) == 15 && use(a[1]) == 1005 && a[2] == 0);
  H h(2); assert(h.x == 2 && use(h.f) == 50);
  B b; assert((b.*pick(1))(3) == 13);
  D d; assert((d.*convert(3))(3) == 1003);
  int n = 0; while (pick(n + 1)) ++n; assert(n == 3);
  return 0;
}
