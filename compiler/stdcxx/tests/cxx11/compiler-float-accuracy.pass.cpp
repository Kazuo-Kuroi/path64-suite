// Without -ffast-math, no optimization level may flush denormals to zero or
// ignore NaNs, infinities and the sign of zero.

#include <cassert>
#include <cmath>
#include <limits>

#define NOINLINE __attribute__((noinline))

template <class T> NOINLINE T times_zero(T x) { return x * T(0); }
template <class T> NOINLINE T plus_zero(T x) { return x + T(0); }
template <class T> NOINLINE T ratio(T x) { return x / x; }
template <class T> NOINLINE T half(T x) { return x * T(0.5); }
template <class T> NOINLINE T difference(T x, T y) { return x - y; }
template <class T> NOINLINE void halve(T* p, int n)
{ for (int i = 0; i < n; ++i) p[i] = p[i] * T(0.5); }

template <class T>
void test() {
  typedef std::numeric_limits<T> L;
  const T inf = L::infinity(), nan = L::quiet_NaN(), least = (L::min)();
  assert(std::isnan(times_zero(nan)) && std::isnan(times_zero(inf)));
  assert(std::signbit(times_zero(T(-1))));
  assert(!std::signbit(plus_zero(-T(0))));
  assert(std::isnan(ratio(T(0))) && std::isnan(ratio(inf)));
  assert(half(least) > 0 && half(least) * 2 == least);
  assert(half(L::denorm_min() * 2) == L::denorm_min());
  assert(difference(least * T(1.5), least) == least / 2);
  T a[9];
  for (int i = 0; i < 9; ++i) a[i] = least;
  halve(a, 9);
  for (int i = 0; i < 9; ++i) assert(a[i] > 0 && a[i] * 2 == least);
}

int main() {
  test<float>();
  test<double>();
  test<long double>();
  return 0;
}
