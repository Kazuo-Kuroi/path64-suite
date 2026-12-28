// The smaller and the larger of two unsigned 1- or 2-byte elements.  The vectorizer
// compared them as signed.

#include <cassert>

#define N __attribute__((noinline))

template <class T> N void smaller(int n, const T* a, const T* b, T* __restrict__ c)
{
    for (int i = 0; i < n; i++) c[i] = a[i] < b[i] ? +a[i] : +b[i];
}

template <class T> N void larger(int n, const T* a, const T* b, T* __restrict__ c)
{
    for (int i = 0; i < n; i++) c[i] = a[i] > b[i] ? +a[i] : +b[i];
}

unsigned char x[80], y[80], z[80];

N void globals(int n)
{
    for (int i = 0; i < n; i++) z[i] = x[i] < y[i] ? +x[i] : +y[i];
}

template <class T> void test()
{
    T a[80], b[80], c[80];
    for (int i = 0; i < 80; i++) { a[i] = i * 23093; b[i] = i * 31579 + 7; }
    smaller(80, a, b, c);
    for (int i = 0; i < 80; i++) assert(c[i] <= a[i] && c[i] <= b[i] && (c[i] == a[i] || c[i] == b[i]));
    larger(80, a, b, c);
    for (int i = 0; i < 80; i++) assert(c[i] >= a[i] && c[i] >= b[i] && (c[i] == a[i] || c[i] == b[i]));
}

int main()
{
    test<unsigned char>();
    test<signed char>();
    test<unsigned short>();
    test<short>();
    test<unsigned>();
    test<int>();
    for (int i = 0; i < 80; i++) { x[i] = i * 37; y[i] = i * 91 + 7; }
    globals(80);
    for (int i = 0; i < 80; i++) assert(z[i] <= x[i] && z[i] <= y[i] && (z[i] == x[i] || z[i] == y[i]));
    return 0;
}
