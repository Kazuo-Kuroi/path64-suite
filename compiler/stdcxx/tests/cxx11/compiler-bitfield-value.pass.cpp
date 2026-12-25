// The value of an assignment to a bit-field, and copies of structs that have
// them.  At -O2 the optimizer took a conversion to 31 bits for one to 32 bits
// and dropped it, and it deleted a struct copy whose fields were still read.

#include <cassert>

struct U { int k : 9; unsigned long f1 : 31; };
struct V { unsigned b : 7; signed c : 7; unsigned d : 15; };
struct S { int k : 9; unsigned long f0 : 1; long f1; int : 0; int f2 : 7;
           unsigned long f3 : 61; char f4; };

U u;
V v;
S s1 = { 1, 1, 1, 3, 0, 69 };
int i;
long l;
int seen;

__attribute__((noinline)) int whole(int n)
{ int h = (int)(u.f1 = (71 * u.k)); u.k += n; return h; }

__attribute__((noinline)) void stores(int *p, int n, int x)
{
    i = (int)(u.f1 = x);
    l = (long)(u.f1 = x);
    *p = (int)(u.f1 = x);
    p[n] = (int)(u.f1 = x);
}

__attribute__((noinline)) int narrow(int x)
{ signed char a = (signed char)(v.b = x); return a; }

__attribute__((noinline)) int narrow_signed(int *p)
{ unsigned char a = (unsigned char)(v.c = *p); return a; }

__attribute__((noinline)) int narrow_short(int *p)
{ short a = (short)(v.d = *p); return a; }

__attribute__((noinline)) void show(S *p) { seen = p->f2; }

__attribute__((noinline)) int copies(S *p, int n)
{
    S x = *p, a[2];
    int h = 0;
    a[0] = x;
    a[1] = s1;
    h = h * 31 + (int)(x.f2 = (a[n & 1].f1 * 91));
    h = h * 31 + (int)(++x.f4);
    x = *p;
    show(&x);
    return h;
}

int main()
{
    int a[3] = { 0, 0, 0 };

    u.k = -1;
    assert(whole(3) == 0x7fffffb9);
    assert(u.k == 2);

    stores(a, 2, -5);
    assert(i == 0x7ffffffb && l == 0x7ffffffb);
    assert(a[0] == 0x7ffffffb && a[2] == 0x7ffffffb);

    int n = -1;
    assert(narrow(n) == 127);
    assert(narrow_signed(&n) == 255);
    assert(narrow_short(&n) == 32767);
    n = 64;
    assert(narrow_signed(&n) == 192);

    S s = s1;
    s.f1 = 2;
    s.f4 = 20;
    // 91 * 2 is 54 in seven bits, 91 * 1 is -37
    assert(copies(&s, 0) == 54 * 31 + 21);
    assert(copies(&s, 1) == -37 * 31 + 21);
    assert(seen == 3);
    return 0;
}
