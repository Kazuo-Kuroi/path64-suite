// Vectorized loops on float and double at every alignment, and values that are
// kept in the same register as another one.

#include <cassert>

#define NOINLINE __attribute__((noinline))

template <class T> NOINLINE void axpy(T* d, const T* a, const T* b, T k, int n)
{ for (int i = 0; i < n; ++i) d[i] = a[i] + k * b[i]; }
template <class T> NOINLINE void update(T* d, const T* a, T k, int n)
{ for (int i = 0; i < n; ++i) d[i] -= k * a[i]; }
template <class T> NOINLINE void copy(T* d, const T* a, int n)
{ for (int i = 0; i < n; ++i) d[i] = a[i]; }
template <class T> NOINLINE T choose(T a, T b, int n) {
  T x = a, y = b;
  for (int i = 0; i < n; ++i) { T t = x; x = y; y = t + y; }
  return x * 2 - y;
}
NOINLINE void widen(double* d, const float* a, int n)
{ for (int i = 0; i < n; ++i) d[i] = a[i]; }
NOINLINE void narrow(float* d, const double* a, int n)
{ for (int i = 0; i < n; ++i) d[i] = static_cast<float>(a[i]); }

template <class T> void test() {
  T a[48], b[48], d[48];
  for (int n = 0; n < 24; ++n)
    for (int s = 0; s < 64; ++s) {
      const int x = s % 4, y = s / 4 % 4, z = s / 16;
      for (int i = 0; i < 48; ++i) { a[i] = i + 1; b[i] = 100 - i; d[i] = -7; }
      axpy(d + x, a + y, b + z, T(3), n);
      for (int i = 0; i < 48; ++i)
        assert(d[i] == (i >= x && i < x + n
                        ? T(i - x + y + 1) + 3 * T(100 - (i - x + z)) : T(-7)));
      update(d + x, a + y, T(2), n);
      for (int i = 0; i < n; ++i)
        assert(d[x + i] == 3 * T(100 - i - z) - T(i + y + 1));
      copy(d + x, b + y, n);
      for (int i = 0; i < n; ++i) assert(d[x + i] == T(100 - i - y));
    }
  assert(choose(T(1), T(2), 0) == 0 && choose(T(1), T(2), 5) == 13 * 2 - 21);
}

int main() {
  test<float>();
  test<double>();
  float f[32], g[32];
  double d[32];
  for (int i = 0; i < 32; ++i) f[i] = i * 0.5f;
  for (int x = 0; x < 4; ++x)
    for (int y = 0; y < 4; ++y) {
      widen(d + x, f + y, 21);
      narrow(g + y, d + x, 21);
      for (int i = 0; i < 21; ++i)
        assert(d[x + i] == (y + i) * 0.5 && g[y + i] == f[y + i]);
    }
  return 0;
}
