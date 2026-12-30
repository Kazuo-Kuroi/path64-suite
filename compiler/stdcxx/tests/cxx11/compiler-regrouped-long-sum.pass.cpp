// Path64: comparisons of signed 64-bit sums.  The compiler regroups such sums,
// and a part of the new sum may overflow even if the original does not.  The
// comparison must not be simplified as if it could not.

#include <cassert>
#include <climits>

#define NOINLINE __attribute__((noinline))
typedef long long LL;

// was x + z < 4294967303
NOINLINE bool less(LL x, LL z) { return x - (7 - z) < 4294967296LL; }
// was y + y > 5
NOINLINE bool greater(LL y) { return y - (-2 - y) > 7; }
// was 0 <= the wrapped constant
NOINLINE bool constants(LL x) { return -(LLONG_MAX - x) - 5 <= x; }
// was z >= z + z + y
NOINLINE bool negated(LL y, LL z) { return -z <= -z - (y + z); }
// (x + 2^61) * 8 is x * 8
NOINLINE bool product(LL x, LL z) { return ((x - 4) + (z + (1LL << 61))) * 8 != 0; }
// -(z / LLONG_MIN) was z / LLONG_MIN
NOINLINE bool quotient(LL x, LL z) { return x * 8 <= -(z / LLONG_MIN); }
// the constant -4 was an unsigned int
NOINLINE LL factor(LL y) {
  LL s = 0;
  for (int k = 0; k < 3; ++k) {
    LL t = y * -3;
    s += t != 12;
  }
  return s;
}
NOINLINE int count(LL y) {
  int n = 0;
  for (LL i = LLONG_MAX - y; i < LLONG_MAX - y + 3; ++i) ++n;
  return n;
}

int main() {
  assert(less(LLONG_MIN + 9, LLONG_MIN + 9 - LLONG_MIN - 9));
  assert(less(-5, LLONG_MIN + 3 + 9));
  assert(!less(LLONG_MAX, 7));
  assert(!less(LLONG_MAX - 3, 5));
  assert(!less(1, LLONG_MAX - 1));
  assert(greater((LL)1 << 61));
  assert(greater(LLONG_MAX / 2 - 1));
  assert(!greater(LLONG_MIN / 2 - 1));
  assert(!greater(2));
  assert(constants(5));
  assert(constants(LLONG_MAX));
  assert(!negated(0, 1LL << 62));
  assert(negated(0, 0));
  assert(!product(4, -(1LL << 61)));
  assert(product(5, -(1LL << 61)));
  assert(!quotient(0, LLONG_MIN));
  assert(quotient(0, 5));
  assert(factor(-4) == 0);
  assert(factor(4) == 3);
  assert(count(5) == 3);
  assert(count(LLONG_MAX) == 3);
  return 0;
}
