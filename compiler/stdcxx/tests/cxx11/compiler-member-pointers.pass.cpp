// Path64: pointers to members with several base classes, virtual functions,
// casts, comparisons and constant tables.
#include <cassert>

struct A { int a; virtual int f(int x) { return a + x; } int g(int x) { return a * x; } virtual ~A() {} };
struct B { int b; int c; virtual int h(int x) { return b - x; } int k(int x) { return c + x; } virtual ~B() {} };
struct D : A, B {
    int d;
    D() { a = 3; b = 50; c = 700; d = 9000; }
    int f(int x) { return d + x; }
    int h(int x) { return d - x; }
};
typedef int (A::*AF)(int);
typedef int (B::*BF)(int);
typedef int (D::*DF)(int);
typedef int B::*BM;
typedef int D::*DM;

const DF table[] = {&D::f, &D::h, &D::g, &D::k, 0};
const DM fields[] = {&D::a, &D::b, &D::c, &D::d, 0};
int evaluations;

D *once(D *d) { evaluations++; return d; }
__attribute__((noinline)) int call(D &d, DF f, int x) { return (d.*f)(x); }
__attribute__((noinline)) int base(B &b, BF f, int x) { return (b.*f)(x); }
__attribute__((noinline)) DF derive(BF f) { return f; }
__attribute__((noinline)) DM derive(BM m) { return m; }
__attribute__((noinline)) BF narrow(DF f) { return static_cast<BF>(f); }
__attribute__((noinline)) DF choose(bool second) { return second ? table[1] : table[2]; }

int main() {
    D d;
    assert(call(d, table[0], 1) == 9001 && call(d, table[1], 1) == 8999);
    assert(call(d, table[2], 2) == 6 && call(d, table[3], 1) == 701);
    assert(!table[4] && table[0] && table[0] != table[1]);
    assert(d.*fields[0] == 3 && d.*fields[1] == 50 && d.*fields[2] == 700);
    assert(d.*fields[3] == 9000 && !fields[4] && fields[0]);

    assert(call(d, derive(&B::h), 1) == 8999 && derive(&B::k) == table[3]);
    assert(derive(&B::k) != table[2] && derive(BF()) == 0);
    assert(d.*derive(&B::c) == 700 && derive(BM()) == 0);
    assert(base(d, narrow(table[3]), 5) == 705 && base(d, narrow(table[1]), 5) == 8995);

    assert((once(&d)->*choose(true))(1) == 8999 && evaluations == 1);
    assert((once(&d)->*choose(false))(2) == 6 && evaluations == 2);
    once(&d)->*fields[2] += 5;
    assert(d.c == 705 && evaluations == 3);
    AF f = &A::f;
    A &a = d;
    assert((a.*f)(4) == 9004);
    return 0;
}
