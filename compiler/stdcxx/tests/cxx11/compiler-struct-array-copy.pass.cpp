// Struct copies into a local array that is read with a variable index lost the
// stores to the array at -O2.  The other functions read or compare bit-fields
// that were mistaken for each other, or for a part of themselves, at -O3.

#include <cassert>

struct S { int k; int f; int m; };
S g0 = { 1, 2, 3 };

__attribute__((noinline)) void pick(S *p, int n)
{ S x = *p, a[2]; a[0] = x; a[1] = g0; g0 = a[n & 1]; }

// two fields at the same offset are different
struct C { int k : 9; unsigned char f0 : 4; long f1 : 23; short f2 : 8; };

__attribute__((noinline)) int compare(C *p)
{
    C x = *p;
    for (int i = 0; i < 3; i++) { x.k += i; p->f2--; }
    if (x.k < x.f0) p->f1++;
    return x.k;
}

// a 26-bit value stored in an 8-bit field, and used
struct B { int k : 9; unsigned short f0 : 8; unsigned long f1 : 26;
           unsigned long f2 : 27; };

__attribute__((noinline)) int truncated(B *p, int n)
{ B x = *p; if (n == 86) x.f0++; else x = *p; return (int)(x.f0 = x.f1); }

// the low 32 bits of a 36-bit field do not stand for the whole field
struct L { int k : 9; unsigned long long f0 : 36; unsigned f1; };
L g1 = { -1, 0xfffffffffULL, 0 };

__attribute__((noinline)) int wide(L *p, L *out, int n, int zero)
{
    L x = *p, a[2]; int h;
    a[0] = x; a[1] = g1;
    x.f1 = a[n & 1].f0;
    h = (int)(a[n & 1].f0 ^= zero);
    out[0] = a[0]; out[1] = a[1]; out[2] = x;
    return h;
}

// the last field must not be read or written past the end of the array
struct E { int k : 9; signed char f0 : 5; unsigned char f1 : 3; };

__attribute__((noinline)) int last(E *p, int n)
{ E a[2]; a[0] = a[1] = *p; a[n & 1].f1 -= 3; return a[1].f1 * 8 + a[0].f1; }

// this stopped the compiler at -O2
struct D { int k : 9; long f0; signed char f1 : 7; unsigned short f2 : 1;
           int f3 : 16; bool f4 : 1; unsigned char f5 : 7; };
D g2 = { 1, 0, 40, 0, 5, true, 1 };

__attribute__((noinline)) void show(D *p) { assert(p->f1 == 39); }

__attribute__((noinline)) int saved(D *p, int n)
{
    D x = *p, a[2]; int h = 0;
    a[0] = a[1] = x;
    h = h * 31 + (int)(x.f1--);
    if ((n - 5) * (a[n & 1].f5 == 68)) { } else { x = *p; x.f1--; }
    if ((47 - n) - (x.f2 < g2.f0)) x.f0++;
    show(&x);
    return h + (int)x.f0;
}

int main()
{
    S v = { 4, 5, 6 };
    pick(&v, 0);
    assert(g0.k == 4 && g0.f == 5 && g0.m == 6);
    v.k = 7;
    pick(&v, 1);
    assert(g0.k == 4 && g0.f == 5 && g0.m == 6);

    C c = { -66, 1, 1, 0 };
    assert(compare(&c) == -63 && c.f1 == 2 && c.f2 == -3);

    B b = { 0, 1, 0x3ffff12, 0 };
    assert(truncated(&b, 0) == 0x12);

    L l = { -1, 0xfffffffffULL, 0 }, out[3];
    assert(wide(&l, out, 1, 0) == -1);
    assert(out[0].f0 == 0xfffffffffULL && out[1].f0 == 0xfffffffffULL);
    assert(out[2].f1 == 0xffffffffU && out[2].f0 == 0xfffffffffULL);

    E e = { 5, -3, 1 };
    assert(last(&e, 1) == 6 * 8 + 1 && last(&e, 0) == 8 + 6);

    D d = { 1, 0, 40, 0, 5, true, 1 };
    assert(saved(&d, 1) == 41);
    return 0;
}
