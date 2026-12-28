// Vectorized selects whose condition compares another type than the one selected.
// Doubles were compared as floats when they chose between 8-byte integers, and
// integers as floats when the result could be 0.0f.

#include <cassert>

#define N __attribute__((noinline))

double d[80];
float f[80], g[80];
int m[80], k[80], o[80];
long long a[80], b[80], c[80];

N void equal(int n)
{
    for (int i = 0; i < n; i++) { long long v = a[i]; if (d[i] == 7) v = -3; c[i] = v; }
}

N void negative(int n)
{
    for (int i = 0; i < n; i++) { long long v = a[i] + b[i]; if (d[i] < 0) v = a[i]; c[i] = v; }
}

N void zero(int n)
{
    for (int i = 0; i < n; i++) { float v = f[i]; if (m[i] == 7) v = 0; g[i] = v; }
}

N void clear(int n)
{
    for (int i = 0; i < n; i++) { float v = f[i]; if (m[i] > k[i]) v = 0; g[i] = v; }
}

N void integers(int n)
{
    for (int i = 0; i < n; i++) { int v = k[i]; if (m[i] > 7) v = -3; o[i] = v; }
}

int main()
{
    for (int i = 0; i < 80; i++) {
        d[i] = i % 5 == 0 ? 7 : i % 5 == 1 ? -2 : i - 40;
        f[i] = i + 1;
        m[i] = i % 4 == 0 ? 7 : i % 4 == 1 ? -5 - i : i % 4 == 2 ? 0x10000 * i : -0x7fffffff + i;
        k[i] = i % 3 ? -6 : 0x7fc00000 + i;
        a[i] = i * 0x123456789LL;
        b[i] = i * -0x3456789abLL;
    }
    equal(80);
    for (int i = 0; i < 80; i++) { volatile double x = d[i]; assert(c[i] == (x == 7 ? -3 : a[i])); }
    negative(80);
    for (int i = 0; i < 80; i++) { volatile double x = d[i]; assert(c[i] == (x < 0 ? a[i] : a[i] + b[i])); }
    zero(80);
    for (int i = 0; i < 80; i++) { volatile int x = m[i]; assert(g[i] == (x == 7 ? 0 : i + 1)); }
    clear(80);
    for (int i = 0; i < 80; i++) { volatile int x = m[i]; assert(g[i] == (x > k[i] ? 0 : i + 1)); }
    integers(80);
    for (int i = 0; i < 80; i++) { volatile int x = m[i]; assert(o[i] == (x > 7 ? -3 : k[i])); }
    return 0;
}
