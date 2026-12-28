// Path64: the elements of an array without an initializer of their own get
// the default member values of their class.
#include <cassert>

#if __cplusplus >= 201402L
struct P { int a; int b = 7; };
struct Q { int a = 5; P p[2] = {{1, 2}}; long l; };

__attribute__((noinline)) void test(int c) {
    P a[4] = {{c, 3}, {c}};
    Q q[3] = {{c}};
    P z[2][2] = {{{c}}};
    assert(a[0].a == c && a[0].b == 3 && a[1].a == c && a[1].b == 7);
    assert(a[2].a == 0 && a[2].b == 7 && a[3].a == 0 && a[3].b == 7);
    assert(q[0].a == c && q[0].p[0].b == 2 && q[0].p[1].b == 7 && q[0].l == 0);
    assert(q[2].a == 5 && q[2].p[0].a == 1 && q[2].p[1].b == 7 && q[2].l == 0);
    assert(z[0][0].a == c && z[0][1].b == 7 && z[1][0].b == 7 && z[1][1].b == 7);
}
#endif

struct Plain { int a; long b; };
__attribute__((noinline)) void plain(int c) {
    Plain p[5] = {{c, 2}, {c}};
    int i[2][3] = {{c}};
    assert(p[0].b == 2 && p[1].a == c && p[1].b == 0 && p[4].a == 0 && p[4].b == 0);
    assert(i[0][0] == c && i[0][2] == 0 && i[1][0] == 0 && i[1][2] == 0);
}

__attribute__((noinline)) void dirty() {
    volatile char b[1000];
    for (int i = 0; i < 1000; i++) b[i] = 0x5a;
}

int main() {
    dirty();
#if __cplusplus >= 201402L
    test(9);
    dirty();
#endif
    plain(4);
    return 0;
}
