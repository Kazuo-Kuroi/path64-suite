// Branches on __builtin_expect and on comparisons with constants, floating
// point comparisons with NaN, shift counts that are masked, and prefetches,
// which must have no effect on the result.

#include <cassert>
#include <limits>

#define NOINLINE __attribute__((noinline))

template <class T> NOINLINE int likely_le(T x, T y) {
  if (__builtin_expect(!!(x <= y), 1))
    return 1;
  return 0;
}
template <class T> NOINLINE int unlikely_not_le(T x, T y) {
  if (!__builtin_expect(!!(x <= y), 1))
    return 0;
  return 1;
}
template <class T> NOINLINE int unlikely_not_lt(T x, T y) {
  if (__builtin_expect(x < y, 1) == 0)
    return 0;
  return 1;
}
template <class T> NOINLINE int unlikely_eq(T x, T y) {
  if (__builtin_expect(x == y, 0))
    return 1;
  return 0;
}
// The loop branches back if the comparison is true.
template <class T> NOINLINE int loop_le(T x, T y) {
  int n = 0;
  do {
    if (++n > 3)
      break;
  } while (x <= y);
  return n;
}

template <class T> void check() {
  const T values[] = {0, 1, 5, std::numeric_limits<T>::min(),
                      std::numeric_limits<T>::max()};
  for (T x : values)
    for (T y : values) {
      const bool less = x < y, equal = x == y;
      assert(likely_le(x, y) == (less || equal));
      assert(unlikely_not_le(x, y) == (less || equal));
      assert(unlikely_not_lt(x, y) == less);
      assert(unlikely_eq(x, y) == equal);
      assert(loop_le(x, y) == (less || equal ? 4 : 1));
    }
}

template <class T> void check_nan() {
  const T nan = std::numeric_limits<T>::quiet_NaN();
  const T pairs[][2] = {{nan, 1}, {1, nan}, {nan, nan}};
  for (const T (&p)[2] : pairs) {
    assert(likely_le(p[0], p[1]) == 0);
    assert(unlikely_not_le(p[0], p[1]) == 0);
    assert(unlikely_not_lt(p[0], p[1]) == 0);
    assert(unlikely_eq(p[0], p[1]) == 0);
    assert(loop_le(p[0], p[1]) == 1);
  }
}

NOINLINE int not_five(int x) { if (x != 5) return 1; return 0; }
NOINLINE int not_wide(unsigned long long x) {
  if (x != 0x123456789ULL) return 1;
  return 0;
}
NOINLINE int not_max(unsigned x) { if (x != 0xffffffffu) return 1; return 0; }

NOINLINE unsigned long long shl(unsigned long long x, int n) { return x << (n & 63); }
NOINLINE unsigned long long shr(unsigned long long x, int n) { return x >> ((64 - n) & 63); }
NOINLINE unsigned shl32(unsigned x, int n) { return x << (n & 31); }
NOINLINE unsigned shl15(unsigned x, int n) { return x << (n & 15); }

NOINLINE int sum(const int* p, int n) {
  int total = 0;
  for (int i = 0; i < n; ++i) {
    __builtin_prefetch(p + i + 16);
    __builtin_prefetch(p + i + 32, 0, 0);
    __builtin_prefetch(p + i + 64, 1, 2);
    total += p[i];
  }
  return total;
}

int main() {
  check<int>();
  check<unsigned>();
  check<long>();
  check<unsigned long>();
  check<signed char>();
  check<unsigned short>();
  check<float>();
  check<double>();
  check<long double>();
  check_nan<float>();
  check_nan<double>();
  check_nan<long double>();

  assert(!not_five(5) && not_five(0) && not_five(-5));
  assert(!not_wide(0x123456789ULL) && not_wide(0x23456789ULL));
  assert(!not_max(~0u) && not_max(0));

  for (int n = 0; n < 200; ++n) {
    assert(shl(3, n) == 3ULL << n % 64);
    assert(shr(~0ULL, n + 1) == ~0ULL >> (64 - (n + 1) % 64) % 64);
    assert(shl32(3, n) == 3u << n % 32);
    assert(shl15(3, n) == 3u << n % 16);
  }

  int values[10];
  for (int i = 0; i < 10; ++i)
    values[i] = i;
  assert(sum(values, 10) == 45);
  __builtin_prefetch(0);
  return 0;
}
