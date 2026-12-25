// At -O2, an expression of a sign-extended 32-bit variable was reused for the
// same expression of the zero-extended variable, and the other way round, when
// the variable could change in between.

#include <cassert>

typedef unsigned long long u64;
unsigned g;

__attribute__((noinline))
u64 neg(unsigned *t) { if (-(u64)(int)g & 2) *t = 0; return -(u64)g; }

__attribute__((noinline))
u64 neg_signed(unsigned *t) { if (-(u64)g & 2) *t = 0; return -(u64)(int)g; }

__attribute__((noinline))
u64 mul(unsigned *t) { if ((u64)(int)g * 3 & 2) *t = 0; return (u64)g * 3; }

__attribute__((noinline))
u64 shl(unsigned *t) { if ((u64)(int)g << 3 & 16) *t = 0; return (u64)g << 3; }

int main()
{
    const unsigned v[] = {1, 2, 3, 0x7fffffffu, 0x80000000u, 0x80000001u,
                          0x80000002u, 0xfffffffeu, 0xffffffffu};
    for (unsigned i = 0; i < sizeof v / sizeof *v; i++) {
        volatile unsigned x = v[i];
        for (int same = 0; same < 2; same++) {
            unsigned other;
            unsigned *t = same ? &g : &other;
            u64 e, r;

            g = x; r = neg(t); e = g;
            assert(r == 0 - e);
            assert((unsigned)(r >> 32) == (g ? 0xffffffffu : 0u));

            g = x; r = neg_signed(t);
            assert((unsigned)r == 0u - g);
            assert((unsigned)(r >> 32) ==
                   (g == 0 || g > 0x7fffffffu ? 0u : 0xffffffffu));

            g = x; r = mul(t); e = g;
            assert(r == e + e + e);

            g = x; r = shl(t);
            assert((unsigned)(r >> 32) == g >> 29 && (unsigned)r == g << 3);
        }
    }
}
