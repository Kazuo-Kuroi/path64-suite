// Integer operations with extreme constants.
// - x * (smallest 64-bit value): the compiler did not finish at -O2.
// - unsigned 64-bit x / c and x % c with c > 2^63: wrong at -O2.
// - int x / c with c < -2^30 or so: psclang passes c zero-extended, and the
//   compiler stopped with a division by zero.
#include <cassert>

#define N __attribute__((noinline))
typedef unsigned long long U;
typedef long long L;

static const L Min = -9223372036854775807LL - 1;

N L mul_min(L x) { return x * Min; }
N U div1(U x) { return x / 0xffffffff80000001ULL; }
N U rem1(U x) { return x % 0xffffffff80000001ULL; }
N U div2(U x) { return x / 18302628885633695741ULL; }
N U rem2(U x) { return x % 18302628885633695741ULL; }
N U div3(U x) { return x / 0x8000000000000001ULL; }
N int divi(int x) { return x / -2147483647; }
N int remi(int x) { return x % -2147483647; }
N int div3i(int x) { return x / -3; }

int main() {
  assert(mul_min(0) == 0);
  assert(mul_min(1) == Min);
  assert(mul_min(2) == 0);
  assert(mul_min(-3) == Min);
  const U all = ~0ULL;
  assert(div1(all) == 1 && div1(0xffffffff80000001ULL) == 1);
  assert(div1(0xffffffff80000000ULL) == 0 && div1(5) == 0);
  assert(rem1(all) == 0x7ffffffeULL && rem1(12345) == 12345);
  assert(div2(all) == 1 && div2(18302628885633695740ULL) == 0);
  assert(rem2(all) == 144115188075855874ULL);
  assert(div3(all) == 1 && div3(0x8000000000000000ULL) == 0);
  assert(divi(2147483647) == -1 && divi(-2147483647) == 1 && divi(5) == 0);
  assert(remi(2147483647) == 0 && remi(-7) == -7);
  assert(div3i(10) == -3 && div3i(-10) == 3);
  return 0;
}
