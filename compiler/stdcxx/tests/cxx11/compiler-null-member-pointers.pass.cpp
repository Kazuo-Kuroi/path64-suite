// Path64: a null pointer to a data member is not all zero bits (it is -1), so
// zero-initialized objects that contain one need more than clearing.
#include <cassert>

struct B { int b1, b2; };
typedef int B::*M;
struct P { int a; M m; };
struct Derived : P { int w; };
struct Pair { P p; int c; M q[2]; };
struct Hold {
    M m; P p; P list[2];
    Hold() : m(), p(), list() {}
};

P global;
static P local;
P some = {1};
P table[3] = {{1, &B::b2}, {2}};
Pair pair;
M pointer, pointers[3] = {&B::b2};
Derived derived;

__attribute__((noinline)) void dirty() {
    volatile char b[2000];
    for (int i = 0; i < 2000; i++) b[i] = 0x5a;
}
__attribute__((noinline)) void check(const P &p, int a) { assert(p.a == a && p.m == 0); }
__attribute__((noinline)) void check(const Pair &p, int a, int c) {
    check(p.p, a);
    assert(p.c == c && p.q[0] == 0 && p.q[1] == 0);
}

__attribute__((noinline)) void locals(int x) {
    P p = P();
    P q = {x};
    P a[3] = {{x, &B::b2}, {x}};
    Pair r[2] = {{{x}, x}};
    M m[3] = {&B::b2};
    Derived d = Derived();
    static P s;
    static P t = {3};
    check(p, 0);
    check(q, x);
    assert(a[0].a == x && a[0].m == &B::b2);
    check(a[1], x);
    check(a[2], 0);
    check(r[0], x, x);
    check(r[1], 0, 0);
    assert(m[0] == &B::b2 && m[1] == 0 && m[2] == 0);
    check(d, 0);
    check(s, 0);
    check(t, 3);
}

__attribute__((noinline)) void members() {
    Hold h;
    assert(h.m == 0);
    check(h.p, 0);
    check(h.list[0], 0);
    check(h.list[1], 0);
    P *p = new P[2]();
    Pair *q = new Pair();
    check(p[0], 0);
    check(p[1], 0);
    check(*q, 0, 0);
    delete[] p;
    delete q;
}

int main() {
    dirty();
    locals(9);
    dirty();
    members();
    check(global, 0);
    check(local, 0);
    check(some, 1);
    assert(table[0].m == &B::b2);
    check(table[1], 2);
    check(table[2], 0);
    check(pair, 0, 0);
    assert(pointer == 0 && pointers[0] == &B::b2 && pointers[2] == 0);
    check(derived, 0);
    return 0;
}
