// -2 - x does not overflow for the smallest int, but -x does.  -O2 regrouped
// signed 32-bit sums and then widened or compared the parts.
#include <cassert>
#include <climits>

#define NOINLINE __attribute__((noinline))
typedef long long LL;

NOINLINE LL difference(int x) { return -2 - x; }
NOINLINE LL scaled(int x) { return (LL)(-2 - x) * 4; }
NOINLINE LL negated(int x) { return -(x + 2); }
NOINLINE LL two(int x, int y) { return -2 - (x - y); }
NOINLINE LL three(int x, int y, int z) { return (y - x) + z; }
NOINLINE LL constants(int x) { return 5 - (x + 7); }
NOINLINE LL moved(int x, int y) { return y - (x + 2); }
NOINLINE bool greater(int x) { return -2 - x > 5; }
NOINLINE bool less(int x, int y) { return -2 - x < y; }
NOINLINE int divided(int x) { return (-2 - x) / 3; }
NOINLINE double floating(int x) { return -2 - x; }
NOINLINE LL from_constant(int x, int y) { return -1073741828 - ((x - y) + 2); }
NOINLINE bool above(int y) { return -(2 - ((y - 2147483647) + 1)) >= 5; }
NOINLINE LL minus_smallest(int x, int y) {
  int t = (x - (y + 1)) + (((x - 1) - y) + ((1073741824 + y) - INT_MIN));
  return t;
}
NOINLINE LL product(int y, int z) {
  return (LL)(((z / 3 + INT_MAX) + -1) - (-(1000000 / 2) - (y - 2) * 4)) * 4;
}
// B - A overflows for A - B == INT_MIN, the quotients do not
NOINLINE int quotient(int a, int b, int c) { return (a - b) / (-c); }
NOINLINE int negated_quotient(int a, int b, int c) { return -((a - b) / c); }
NOINLINE int negated_divisor(int a, int b, int c) { return -(a / (b - c)); }
// the constants of the second part add up to more than INT_MAX
NOINLINE LL two_constants(int x, int y) {
  return ((y + -1073741824) - -x) - ((INT_MAX - 4) + (1073741824 - x));
}
// not a sum at all
NOINLINE int bits(int q) { return (128 & -q) & 3; }
NOINLINE LL sum(int first, int n) {
  LL s = 0;
  for (int i = 0; i < n; ++i) s += -2 - (first + i);
  return s;
}

int main() {
  const LL top = -2 - (LL)INT_MIN;
  assert(difference(INT_MIN) == top);
  assert(difference(3) == -5);
  assert(scaled(INT_MIN) == top * 4);
  assert(negated(INT_MIN) == top);
  assert(two(INT_MIN, 0) == top);
  assert(three(INT_MIN + 1, 0, -1) == INT_MAX - 1);
  assert(constants(INT_MIN) == top);
  assert(moved(INT_MIN, 0) == top);
  assert(greater(INT_MIN));
  assert(!less(INT_MIN, 0));
  assert(divided(INT_MIN) == (int)(top / 3));
  assert(floating(INT_MIN) == (double)top);
  assert(from_constant(-1, INT_MAX) == (LL)INT_MAX - 1073741829);
  assert(!above(INT_MAX));
  assert(!above(1));
  assert(minus_smallest(-1073741830, -1073741830) == 2147483640);
  assert(minus_smallest(-2000000000, -1500000000) == 721225470);
  assert(product(-2147483, -9) == 4 * (-3LL + INT_MAX - 1 + 500000 - 2147485LL * 4));
  assert(quotient(-1, INT_MAX, 3) == 715827882);
  assert(negated_quotient(-1, INT_MAX, 3) == 715827882);
  assert(negated_divisor(INT_MIN, -1, INT_MAX) == -1);
  assert(two_constants(2147483641, -214668997) == -214669006);
  assert(bits(5) == 0);
  assert(sum(INT_MIN, 4) == 4 * top - 6);
  return 0;
}
