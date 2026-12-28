// A 32-bit variable in memory that is loaded early for several uses, one of which
// wants it extended with zeros.  It was extended with its sign.

#include <cassert>

#define N __attribute__((noinline))

typedef unsigned long long U8;

N U8 last(int a, int* p)
{
    if (a & 64) *p = *p;
    return (unsigned)*p;
}

N U8 both(int a, int* p, unsigned* m)
{
    m[0] = (unsigned)*p ^ (U8)*p;
    if (a & 64) *p = *p;
    return (unsigned)*p;
}

int main()
{
    static const int v[] = { 0, 1, 0x7fffffff, -0x7fffffff - 1, -3 };
    for (int i = 0; i < 5; i++)
        for (int a = 0; a <= 64; a += 64) {
            int p = v[i];
            unsigned m = 7;
            assert(last(a, &p) == (U8)(unsigned)v[i]);
            assert(both(a, &p, &m) == (U8)(unsigned)v[i]);
            assert(p == v[i] && m == 0);
        }
    return 0;
}
