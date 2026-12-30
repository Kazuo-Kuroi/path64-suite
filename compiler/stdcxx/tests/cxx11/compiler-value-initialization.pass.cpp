// Value-initialization (T(), m(), new T()) of a class whose constructor is
// implicit clears the object before that constructor runs.  The default front
// end only called the constructor.  Clearing a base class must not reach its
// virtual bases or neighbours, which -fpsclang did.
#include <cassert>
#include <cstring>
#include <new>

#define NOINLINE __attribute__((noinline))

struct N { int z; N() : z(5) {} };
struct Q { int a; N n; int e; };
typedef int N::*PM;
struct P { int a; PM p; N n; PM q[2]; };
struct V { int a; virtual int f() { return a; } long b; };
struct Base { char c; N n; short s; };
struct Derived : Base { char t; Derived() : Base(), t(1) {} };
struct Virtual : virtual Q { Virtual() : Q() {} };
struct Members { Q q; P p; Q r[2]; Members() : q(), p(), r() {} };

// no constructor at all, but not a C struct
struct Plain { int x; PM m; };
struct Extended : Plain { int w; };
struct Base2 : Extended { int k; Base2() : Extended(), k(1) {} };

struct Seven { int v; Seven() : v(7) {} };
struct Inner : virtual Seven { int a, b; };
struct Five { int o; Five() : o(5) {} };
struct Outer : Five, Inner { char c; Outer() : Five(), Inner(), c(3) {} };
struct Last : Inner { int k; Last() : Inner(), k(4) {} };

NOINLINE void dirty() { volatile char b[2000]; for (int i = 0; i < 2000; ++i) b[i] = 0x5a; }
NOINLINE void check(const Q &q) { assert(q.a == 0 && q.n.z == 5 && q.e == 0); }
NOINLINE void check(const P &p) {
  assert(p.a == 0 && p.p == 0 && p.n.z == 5 && p.q[0] == 0 && p.q[1] == 0);
}
template <class T> NOINLINE T make() { return T(); }

NOINLINE void members() { Members m; check(m.q); check(m.p); check(m.r[0]); check(m.r[1]); }
NOINLINE void bases() { Derived d; assert(d.c == 0 && d.n.z == 5 && d.s == 0 && d.t == 1); }
NOINLINE void virtual_base() { Virtual v; check(v); }
NOINLINE void check(const Extended &e) { assert(e.x == 0 && e.m == 0 && e.w == 0); }
NOINLINE void base2() { Base2 b; check(b); assert(b.k == 1); }
NOINLINE void outer() { Outer o; assert(o.o == 5 && o.a == 0 && o.b == 0 && o.v == 7 && o.c == 3); }
NOINLINE void last() { Last l; assert(l.a == 0 && l.b == 0 && l.v == 7 && l.k == 4); }
NOINLINE void variable() { Q q = Q(); check(q); }
NOINLINE void polymorphic() { V v = V(); assert(v.a == 0 && v.b == 0 && v.f() == 0); }

int main() {
  dirty(); check(Q());
  dirty(); check(P());
  dirty(); check(make<Q>());
  dirty(); check(make<P>());
  dirty(); members();
  dirty(); bases();
  dirty(); virtual_base();
  dirty(); variable();
  dirty(); polymorphic();
  dirty(); check(Extended());
  dirty(); check(make<Extended>());
  dirty(); base2();
  dirty(); outer();
  dirty(); last();

  union { long align; char bytes[256]; } u;
  std::memset(u.bytes, 0x5a, sizeof u.bytes);
  check(*::new (u.bytes) Q());
  std::memset(u.bytes, 0x5a, sizeof u.bytes);
  check(*::new (u.bytes) P());
  for (int round = 0; round < 2; ++round) {
    Q *a = new Q[3]();
    check(a[0]);
    check(a[2]);
    std::memset(static_cast<void *>(a), 0x5a, 3 * sizeof(Q));
    delete[] a;
  }
  return 0;
}
