// d.*p may refer to d.b: -fpsclang -O2 took the member pointer as the base of
// the address and lost stores.  Null pointers to data members in static
// objects of classes with a vtable were 0 instead of -1.
#include <cassert>

#define NOINLINE __attribute__((noinline))

struct D { int a, b; };
typedef int D::*MD;

NOINLINE MD second() { return &D::b; }
NOINLINE int store(D *d, MD p) { d->b = 1; d->*p = 2; return d->b; }
NOINLINE int load(D *d, MD p) { d->b = 5; return d->*p; }

struct Poly { int z; virtual int f() { return 1; } virtual ~Poly() {} };
struct Holds { int z; MD m; };
struct E : Poly, Holds { int k; };
struct F { int i; E e[2]; };
E global;
F nested;

int main() {
  D d;
  d.a = 1;
  d.b = 7;
  MD p = second();
  assert(d.*p == 7);
  d.*p = 9;
  assert(d.b == 9);
  assert(store(&d, p) == 2);
  assert(load(&d, p) == 5);

  static E local;
  assert(global.m == 0 && local.m == 0);
  assert(nested.e[0].m == 0 && nested.e[1].m == 0);
  assert(global.k == 0 && local.k == 0 && nested.i == 0);
  assert(global.f() == 1 && nested.e[1].f() == 1);
  return 0;
}
