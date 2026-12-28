// Sums of 1- and 2-byte values with a loop-invariant operand of more than one
// operation.  The vectorizer did a part of it in 4-byte lanes, so that most of
// the elements were missing from the sum.

#include <cassert>

#define N __attribute__((noinline))

N unsigned char bits(int n, unsigned char k)
{
    unsigned char s = 5;
    for (int i = 0; i < n; i++) s += (100 | (1 & k));
    return s;
}

N short add(int n, short k, short m)
{
    short s = 5;
    for (int i = 0; i < n; i++) s += (k + m);
    return s;
}

N unsigned char copy(int n, const unsigned char* __restrict__ b,
                     unsigned char* __restrict__ c, unsigned char m, unsigned char q)
{
    unsigned char s = 5;
    for (int i = 0; i < n; i++) { s += ((m - q) + 7); c[i] = b[i]; }
    return s;
}

int main()
{
    unsigned char b[80], c[80];
    for (int i = 0; i < 80; i++) b[i] = i * 3;
    for (int n = 0; n < 80; n++) {
        for (int k = 0; k < 4; k++) {
            assert(bits(n, k) == (unsigned char)(5 + n * (100 | (k & 1))));
            assert(add(n, k, 300) == 5 + n * (k + 300));
            for (int i = 0; i < 80; i++) c[i] = 0;
            assert(copy(n, b, c, 40 * k, 9) == (unsigned char)(5 + n * (40 * k - 2)));
            for (int i = 0; i < 80; i++) assert(c[i] == (i < n ? b[i] : 0));
        }
    }
}
