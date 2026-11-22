// Original: copying or value-initializing an empty class that has an empty
// base must not store to its (shared) address. psclang copied one byte,
// overwriting the first byte of a subobject at the same offset (seen as a
// stateful allocator losing its value next to std::less in std::set).
#include <cassert>
struct E0 {};
struct C1 : E0 {};              // empty, with an empty base
struct C3 : C1 {};
struct A { int d; A(int x) : d(x) {} };
struct I1 : A, C1 { I1(const C1& c) : A(0x12345678), C1(c) {} };
struct I3 : A, C3 { I3() : A(7), C3() {} I3(const I3& o) : A(o), C3(o) {} };
struct M { C1 c; int k; M() : c(), k(3) {} };
struct H : C1 { int v; H(int x) : C1(), v(x) {} };
int main() {
    C1 c1;
    I1 i1(c1);
    assert(i1.d == 0x12345678);
    I3 i3;
    I3 i4(i3);
    assert(i3.d == 7 && i4.d == 7);
    M m;
    M m2 = m;
    assert(m.k == 3 && m2.k == 3);
    H h(9);
    H h2 = h;
    H h3(1);
    h3 = h;
    assert(h2.v == 9 && h3.v == 9);
    C1 a = c1, b(a);
    (void)b;
    return 0;
}
