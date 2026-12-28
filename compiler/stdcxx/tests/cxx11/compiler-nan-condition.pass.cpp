// Conditions in loops that are always true for integers, but not for a NaN.

#include <cassert>

#define N __attribute__((noinline))

double a[8], b[8];
float f[8], g[8];

N void doubles(int n, double k)
{
    for (int i = 0; i < n; i++) {
        double v = a[i] - 10;
        v = v >= v ? v : b[i] * k;
        a[i] = v;
    }
}

N void floats(int n, float k)
{
    for (int i = 0; i < n; i++) {
        float v = f[i];
        if (v >= v) v = g[i];
        f[i] = k - v;
    }
}

N int nested(double x, double y)
{
    int r = 0;
    for (int i = 0; i < 4; i++) {
        if (x < y) r += 1;
        else if (x >= y) r += 10;
        else r += 100;
        b[i] = r;
    }
    return r;
}

int main()
{
    volatile double zero = 0;
    const double nan = zero / zero;
    for (int i = 0; i < 8; i++) {
        a[i] = i & 1 ? nan : i;
        b[i] = 3;
        f[i] = i & 1 ? (float)nan : i;
        g[i] = 2;
    }
    doubles(8, 2);
    floats(8, 5);
    for (int i = 0; i < 8; i++) {
        assert(a[i] == (i & 1 ? 6 : i - 10));
        assert(i & 1 ? f[i] != f[i] : f[i] == 3);
    }
    assert(nested(1, 2) == 4);
    assert(nested(2, 1) == 40);
    assert(nested(nan, 1) == 400);
    return 0;
}
