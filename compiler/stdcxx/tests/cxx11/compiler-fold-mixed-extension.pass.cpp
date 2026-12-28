// 32-bit operations on two known values, one extended with its sign and the
// other with zeros.  The compiler stopped when it computed the result.

#include <cassert>

typedef unsigned long U8;

__attribute__((noinline)) U8 mix(int c, int* p)
{
    unsigned v = 0;
    if ((1u ^ (U8)c) & 64) *p = -8192;
    v = -5;
    return (((U8)v * (U8)*p) ^ ((U8)*p - (U8)*p)) + ((U8)v + ((U8)(int)v ^ (U8)*p));
}

int main()
{
    for (int i = 0; i < 200; i++) {
        int p = 77;
        const U8 r = mix(i, &p);
        const int q = i & 64 ? -8192 : 77;
        assert(p == q);
        assert(r == 4294967291UL * (U8)(long)q + 4294967291UL + ((U8)-5L ^ (U8)(long)q));
    }
    return 0;
}
