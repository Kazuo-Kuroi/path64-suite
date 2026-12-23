// Loops over plain pointers are vectorized after a run-time test that their
// arrays do not overlap. Every distance between the arrays must give the result
// of the loop as written. Also checks bugs found with such loops: the bound of
// a vectorized loop with an unsigned index or few iterations, a value carried
// between iterations that was replaced by a constant, and two addresses that
// only differ in the scale of the index.
#include <cassert>

#define NOINLINE __attribute__((noinline))

template <class T> NOINLINE void saxpy(T* d, const T* a, const T* b, T k, int n) {
  for (int i = 0; i < n; i++) d[i] = a[i] + k * b[i];
}
template <class T> NOINLINE void two(T* p, T* q, const T* a, int n) {
  for (int i = 0; i < n; i++) { p[i] = a[i] + 1; q[i] = a[i] + 2; }
}
template <class T> NOINLINE void down(T* p, const T* q, int n) {
  for (int i = n - 1; i >= 0; i--) p[i] = q[i] + 1;
}
template <class T, class I> NOINLINE void copy(T* p, const T* q, I m, I n) {
  for (I i = m; i < n; i++) p[i] = q[i] + 1;
}
template <class T, class I> NOINLINE void upto(T* p, const T* q, I n) {
  for (I i = 0; i <= n; i++) p[i] = q[i];
}
float factor;
NOINLINE void scale(float* p, const float* q, int n) {
  for (int i = 0; i < n; i++) p[i] = q[i] + factor;
}
NOINLINE void carried(unsigned* p, const unsigned* q, int k, long m, int n) {
  for (long i = m; i < n; i++) { p[i] += q[i] + k; p[i + 1] = 200; }
}
NOINLINE void scales(int* p, int k, int m, int n) {
  for (long i = m; i <= n; i++) { p[i + 1] += k; p[i + m] = 1; }
}

// The same loops, one element at a time
#define STEP(p) (*(volatile __typeof__(p) *)&(p))

template <class T> struct Arrays {
  T x[160], y[160];
  Arrays() { for (int i = 0; i < 160; i++) x[i] = y[i] = T(i * 7 % 50); }
  void check() const { for (int i = 0; i < 160; i++) assert(x[i] == y[i]); }
};

template <class T> void overlaps() {
  for (int n = 0; n < 40; n++)
    for (int d = -41; d <= 41; d++) {
      { Arrays<T> a; T* p = a.y + 60;
        saxpy<T>(a.x + 60, a.x + 60 + d, a.x + 50, 3, n);
        for (int i = 0; i < n; i++) STEP(p[i]) = STEP(p[i + d]) + 3 * STEP(p[i - 10]);
        a.check(); }
      { Arrays<T> a; T* p = a.y + 60;
        two<T>(a.x + 60, a.x + 60 + d, a.x + 57, n);
        for (int i = 0; i < n; i++) {
          STEP(p[i]) = STEP(p[i - 3]) + 1;
          STEP(p[i + d]) = STEP(p[i - 3]) + 2;
        }
        a.check(); }
      { Arrays<T> a; T* p = a.y + 60;
        down<T>(a.x + 60, a.x + 60 + d, n);
        for (int i = n - 1; i >= 0; i--) STEP(p[i]) = STEP(p[i + d]) + 1;
        a.check(); }
    }
}

template <class I> void bounds() {
  for (int m = 0; m < 5; m++)
    for (int n = 0; n < 40; n++) {
      { Arrays<float> a;
        copy<float, I>(a.x, a.x + 80, m, n);
        for (int i = m; i < n; i++) a.y[i] = a.y[80 + i] + 1;
        a.check(); }
      { Arrays<short> a;
        copy<short, I>(a.x, a.x + 80, m, n);
        for (int i = m; i < n; i++) a.y[i] = a.y[80 + i] + 1;
        upto<short, I>(a.x + 40, a.x + 100, n);
        for (int i = 0; i <= n; i++) STEP(a.y[40 + i]) = STEP(a.y[100 + i]);
        a.check(); }
    }
}

int main() {
  overlaps<float>();
  overlaps<double>();
  overlaps<int>();
  overlaps<short>();

  bounds<int>();
  bounds<unsigned>();
  bounds<long>();
  bounds<unsigned long>();

  // The store may change the factor
  for (int n = 0; n < 20; n++) {
    float q[20], f = 1;
    for (int i = 0; i < 20; i++) q[i] = i;
    factor = 1;
    scale(&factor, q, n > 0);
    assert(factor == (n > 0 ? q[0] + f : f));
  }

  for (int n = 0; n < 40; n++)
    for (int d = -6; d <= 6; d++) {
      { Arrays<unsigned> a; unsigned* p = a.y + 60;
        carried(a.x + 60, a.x + 60 + d, 3, 0, n);
        for (int i = 0; i < n; i++) {
          STEP(p[i]) = STEP(p[i]) + STEP(p[i + d]) + 3;
          STEP(p[i + 1]) = 200;
        }
        a.check(); }
      { Arrays<int> a; int* p = a.y + 60;
        scales(a.x + 60, 3, d, n);
        for (int i = d; i <= n; i++) {
          STEP(p[i + 1]) = STEP(p[i + 1]) + 3;
          STEP(p[i + d]) = 1;
        }
        a.check(); }
    }
  return 0;
}
