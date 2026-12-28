// Vectors that repeat a 1- or 2-byte constant.  The constants took 4 bytes in the
// assembly but had room for 2, so that the assembler rejected the file.

#include <cassert>

#define N __attribute__((noinline))

typedef unsigned short U2;
typedef unsigned char U1;

N void zero(int n, const U2* __restrict__ a, const U2* __restrict__ b,
            U2* __restrict__ c)
{
    for (int i = 0; i < n; i++) {
        c[i] = (((b[i] | b[i]) & (b[i] - b[i])) - ((b[i] ^ b[i]) ^ a[i]));
        c[i] += a[i];
    }
}

N U2 sum(int n, const U2* __restrict__ b, U2* __restrict__ c)
{
    U2 s = 5;
    for (int i = 0; i < n; i++) { s += 200; c[i] += b[i]; }
    return s;
}

N short difference(int n, const short* __restrict__ b, short* __restrict__ c)
{
    short s = 5;
    for (int i = 0; i < n; i++) { s -= 300; c[i] = b[i] + 77; }
    return s;
}

N U1 bytes(int n, const U1* __restrict__ b, U1* __restrict__ c)
{
    U1 s = 5;
    for (int i = 0; i < n; i++) { s += 9; c[i] = b[i] ^ 35; }
    return s;
}

int main()
{
    U2 b[80], c[80], z[80];
    short d[80], e[80];
    U1 f[80], g[80];
    for (int n = 0; n < 80; n++) {
        for (int i = 0; i < 80; i++) {
            b[i] = i * 91; c[i] = i * i; z[i] = 3;
            d[i] = i * 3; e[i] = 0;
            f[i] = i * 7; g[i] = 0;
        }
        zero(n, b, b, z);
        for (int i = 0; i < 80; i++) assert(z[i] == (i < n ? 0 : 3));
        assert(sum(n, b, c) == (U2)(5 + 200 * n));
        assert(difference(n, d, e) == (short)(5 - 300 * n));
        assert(bytes(n, f, g) == (U1)(5 + 9 * n));
        for (int i = 0; i < 80; i++) {
            assert(c[i] == (U2)(i * i + (i < n ? i * 91 : 0)));
            assert(e[i] == (i < n ? i * 3 + 77 : 0));
            assert(g[i] == (i < n ? (U1)((i * 7) ^ 35) : 0));
        }
    }
    return 0;
}
