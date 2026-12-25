// Loops that work on elements of different sizes.
//
// Vectorized, a statement on wider elements than another one in the loop needs
// several vectors for one iteration.  They were computed out of order, all with
// the same values of the loop's index, and for a sum only the first one was
// made.  In the last loop, the value of b[i] was the one stored one iteration
// earlier, without its sign extension to 64 bits.

#include <cassert>

#define NOINLINE __attribute__ ((noinline))

const int N = 100;
int       a[N], b[N];
short     s[N], t[N];
char      c[N], d[N];
long long w[N];

NOINLINE void next_element (int* p, char* r, const char* q, int n)
{
    for (int i = 0; i < n; ++i) { p[i] = p[i + 2]; r[i] = q[i]; }
}

NOINLINE void add_index (int* p, short* r, const short* q, int n)
{
    for (int i = 0; i < n; ++i) { p[i] = p[i] + i; r[i] = q[i]; }
}

NOINLINE void store_index (int* p, char* r, const char* q, int n)
{
    for (int i = 0; i < n; ++i) { p[i] = i; r[i] = q[i]; }
}

NOINLINE int sum (const int* __restrict__ p, short* __restrict__ r,
                  const short* __restrict__ q, int n)
{
    int x = 0;
    for (int i = 0; i < n; ++i) { x += p[i]; r[i] = q[i]; }
    return x;
}

NOINLINE void widen (long long* __restrict__ p, int* __restrict__ q,
                     int k, int n)
{
    for (int i = 0; i < n; ++i) { p[i] = q[i]; q[i + 1] = k - q[i + 2]; }
}

int main ()
{
    for (int n = 0; n < 80; ++n) {
        int i;
        for (i = 0; i < N; ++i) { a[i] = i * 3; d[i] = char (i); c[i] = 0; }
        next_element (a, c, d, n);
        for (i = 0; i < N; ++i) {
            assert (a[i] == (i < n ? i + 2 : i) * 3);
            assert (c[i] == (i < n ? i : 0));
        }

        for (i = 0; i < N; ++i) { a[i] = i * 3; t[i] = short (i); s[i] = 0; }
        add_index (a, s, t, n);
        for (i = 0; i < N; ++i) {
            assert (a[i] == (i < n ? i * 4 : i * 3));
            assert (s[i] == (i < n ? i : 0));
        }

        for (i = 0; i < N; ++i) { a[i] = -1; c[i] = 0; }
        store_index (a, c, d, n);
        for (i = 0; i < N; ++i) {
            assert (a[i] == (i < n ? i : -1));
            assert (c[i] == (i < n ? i : 0));
        }

        for (i = 0; i < N; ++i) a[i] = i * 5;
        assert (sum (a, s, t, n) == n * (n - 1) / 2 * 5);

        for (i = 0; i < N; ++i) b[i] = i * 7;
        widen (w, b, 3, n);
        for (i = 0; i < n; ++i)
            assert (w[i] == (i == 0 ? 0 : 3 - (i + 1) * 7));
    }
    return 0;
}
