// A 32-bit variable whose value is used both as it is and extended to 64 bits,
// and a constant of more than 32 bits that is stored in a 32-bit variable.  The
// first lost its sign extension, the second was not truncated.

#include <cassert>

#define N __attribute__((noinline))

int g;

N unsigned long both(long a)
{
    unsigned v = 0;
    if (a) g = a;
    v = (unsigned long)g >> 1;
    if (1u & 2) g = a;
    return (g >> 8) + (unsigned long)v << 2;
}

N unsigned long constant(long a, unsigned* q, unsigned* m)
{
    if (a) *q = ((unsigned long)(unsigned)a | 2147483647u) << 2;
    m[1] = *q;
    return m[1];
}

int main()
{
    static const long v[] = { 1, 0x7fffffff, 0x80000000L, 0xffffffffL,
                              0x100000005L, -7, 0x123456789abcdef0L };
    for (int i = 0; i < 7; i++) {
        const int low = (int)v[i];
        const unsigned half = (unsigned)((unsigned long)(long)low >> 1);
        assert(both(v[i]) == ((unsigned long)(long)(low >> 8) + half) << 2);
        unsigned q = 4, m[2] = { 7, 8 };
        assert(constant(v[i], &q, m) == 0xfffffffcUL);
        assert(q == 0xfffffffcU && m[1] == 0xfffffffcU);
    }
    unsigned q = 4, m[2] = { 7, 8 };
    assert(constant(0, &q, m) == 4);
    return 0;
}
