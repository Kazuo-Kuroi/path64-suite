// A 64-bit value carried to a later iteration of a loop at -O3, in a register
// that otherwise holds a small constant, was cut to 32 bits.

#include <cassert>

__attribute__((noinline))
void step(long long *p, int k, int n)
{
    for (long long i = 0; i <= n; i++) {
        p[i] = p[i] + k;
        p[i + 2] = 3;
    }
}

__attribute__((noinline))
void step1(long long *p, long long k, int n)
{
    for (long long i = 0; i < n; i++) {
        p[i] = p[i] - k;
        p[i + 1] = -1;
    }
}

int main()
{
    const long long big = 0x123456789abcLL;
    for (int n = 0; n < 40; n++) {
        long long a[64], b[64];
        for (int i = 0; i < 64; i++)
            a[i] = b[i] = big * (i + 1);
        step(a, 1, n);
        step1(b, 5, n);
        for (int i = 0; i < 64; i++) {
            long long e = i < 2 ? big * (i + 1) : i <= n + 2 ? 3 : big * (i + 1);
            if (i <= n)
                e++;
            assert(a[i] == e);
            e = i == 0 || i > n ? big * (i + 1) : -1;
            if (i < n)
                e -= 5;
            assert(b[i] == e);
        }
    }
}
