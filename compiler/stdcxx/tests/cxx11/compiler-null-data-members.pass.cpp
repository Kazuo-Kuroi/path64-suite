// Null pointers to data members are -1, also in objects that are cleared, in
// array elements without an initializer, in base classes, and after casts.
// The default front end stored 0 or adjusted -1 by the offset of the base.
#include <cassert>
#include <new>

#define NOINLINE __attribute__((noinline))

struct A { int a1; };
struct B { int b1, b2; };
struct D : A, B { int d1; };
typedef int B::*MB;
typedef int D::*MD;

struct P { int a; MB m; };
struct Nested { int q; P p[2]; int e; };
struct Bits { int a : 3; int : 5; MB m; int b : 4; };
struct Holds { P p[2]; Holds() : p() {} };
struct Poly { int z; virtual int f() { return 1; } };
struct Derived : A, P { int k; };

NOINLINE void dirty() { volatile char b[900]; for (int i = 0; i < 900; ++i) b[i] = 0x5a; }
NOINLINE void null(const P &p) { assert(p.a == 0); assert(p.m == 0); }
NOINLINE P make() { return P(); }
template <class T> NOINLINE T value() { return T(); }
NOINLINE MD up(MB m) { return m; }
NOINLINE MB down(MD m) { return static_cast<MB>(m); }

P table[3] = { { 1, &B::b2 }, { 2 } };
Nested nested[2];
Derived derived[2];
MB two[2] = { 0, &B::b2 };
int count;
NOINLINE MB *next() { return &two[count++]; }
MD global = (MB)0;

int main() {
  dirty(); P p = P(); null(p);
  dirty(); null(P());
  dirty(); null(make());
  dirty(); null(value<P>());
  dirty(); const P &r = P(); null(r);
  dirty(); Holds h; null(h.p[0]); null(h.p[1]);
  dirty(); Nested n = Nested(); null(n.p[0]); null(n.p[1]); assert(n.q == 0 && n.e == 0);
  dirty(); Bits b = Bits(); assert(b.a == 0 && b.m == 0 && b.b == 0);
  assert(value<MB>() == 0);

  assert(table[0].m == &B::b2 && table[1].m == 0 && table[2].m == 0);
  null(nested[1].p[0]); null(nested[1].p[1]); assert(nested[1].e == 0);
  null(derived[0]); null(derived[1]); assert(derived[1].k == 0);
  static P local[3]; null(local[0]); null(local[2]);

  char memory[256];
  for (unsigned i = 0; i < sizeof memory; ++i) memory[i] = 0x5a;
  typedef int Row[3];
  int (*rows)[3] = new Row[2]();
  for (int i = 0; i < 6; ++i) assert(rows[i / 3][i % 3] == 0);
  delete[] rows;
  typedef P Pair[2];
  P (*pairs)[2] = new Pair[3]();
  null(pairs[0][0]); null(pairs[2][1]);
  delete[] pairs;
  P *placed = new (memory) P(); null(*placed);

  assert(global == 0);
  assert(up(0) == 0 && up(&B::b1) != 0 && down(0) == 0);
  assert(down(up(&B::b2)) == &B::b2);
  assert(up(two[0]) == 0 && up(two[1]) == &B::b2);
  MD c = *next(); assert(c == 0 && count == 1);
  MD d = *next(); assert(d != 0 && count == 2);
  return 0;
}
