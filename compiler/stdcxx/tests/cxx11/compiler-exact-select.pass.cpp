// A float or double chosen by comparing integers.  The integers were converted
// to that type first, which makes 16777216 and 16777217 equal.
#include <cassert>

#define NOINLINE __attribute__((noinline))
enum { N = 8 };

template <class T, class F> NOINLINE void less(F* r, const T* x, const T* y) {
  for (long i = 0; i < N; i++) r[i] = x[i] < y[i] ? F(1.5) : F(2.5);
}
template <class T, class F> NOINLINE void equal(F* r, const T* x, const T* y) {
  for (long i = 0; i < N; i++) r[i] = x[i] == y[i] ? F(0) : F(2.5);
}
template <class T, class F> NOINLINE void constant(F* r, const T* x) {
  for (long i = 0; i < N; i++) r[i] = x[i] > T(16777217) ? F(1.5) : F(2.5);
}

template <class T, class F> void test(T big) {
  T x[N], y[N];
  F r[N];
  for (int i = 0; i < N; i++) {
    x[i] = big + T(i % 3);
    y[i] = big + T(i % 2);
  }
  less(r, x, y);
  for (int i = 0; i < N; i++) assert(r[i] == (i % 3 < i % 2 ? F(1.5) : F(2.5)));
  equal(r, x, y);
  for (int i = 0; i < N; i++) assert(r[i] == (i % 3 == i % 2 ? F(0) : F(2.5)));
  for (int i = 0; i < N; i++) x[i] = T(16777215 + i % 4);
  constant(r, x);
  for (int i = 0; i < N; i++) assert(r[i] == (i % 4 == 3 ? F(1.5) : F(2.5)));
}

int main() {
  test<int, float>(16777216);
  test<int, double>(16777216);
  test<unsigned, float>(4294967200u);
  test<unsigned, double>(4294967200u);
  test<long long, float>(9007199254740992LL);
  test<long long, double>(9007199254740992LL);
  test<unsigned long long, float>(18446744073709551000ULL);
  test<unsigned long long, double>(18446744073709551000ULL);
  return 0;
}
