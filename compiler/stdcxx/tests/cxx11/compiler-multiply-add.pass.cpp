// Sums of products of 16-bit integers are vectorized at -O3 with an
// instruction that multiplies signed values and adds pairs of products. Check
// the extreme values, unaligned arrays, every remainder, and operands that do
// not fit the instruction.

#include <cassert>

#define NOINLINE __attribute__((noinline))

static const int N = 80;
static short a[N + 8], b[N + 8];
static unsigned short u[N + 8];

NOINLINE int dot(const short *x, const short *y, int n) {
  int s = 0;
  for (int i = 0; i < n; i++) s += x[i] * y[i];
  return s;
}
NOINLINE unsigned dot_minus(const short *x, const short *y, int n, unsigned s) {
  for (int i = 0; i < n; i++) s -= x[i] * y[i];
  return s;
}
NOINLINE int sum(const short *x, int n) {
  int s = 5;
  for (int i = 0; i < n; i++) s += x[i];
  return s;
}
NOINLINE int scaled(const short *x, short c, int n) {
  int s = 0;
  for (int i = 0; i < n; i++) s += x[i] * c - x[i] * 3;
  return s;
}
// 40000 and an unsigned short are not signed 16-bit values
NOINLINE unsigned wide(const short *x, int n) {
  unsigned s = 0;
  for (int i = 0; i < n; i++) s += x[i] * 40000;
  return s;
}
NOINLINE unsigned mixed(const short *x, const unsigned short *y, int n) {
  unsigned s = 0;
  for (int i = 0; i < n; i++) s += x[i] * y[i];
  return s;
}
NOINLINE int two(const short *x, const short *y, int n, int *t) {
  int s0 = 1, s1 = 2;
  for (int i = 0; i < n; i++) { s0 += x[i] * y[i]; s1 -= y[i] * y[i + 1]; }
  *t = s1;
  return s0;
}

// One step at a time, through volatile, so that nothing is vectorized
static unsigned ref(const short *x, const short *y, int n) {
  volatile unsigned s = 0;
  for (int i = 0; i < n; i++) s = s + (unsigned) (x[i] * y[i]);
  return s;
}

int main() {
  // -32768 * -32768 twice in a pair is the one case that wraps
  for (int i = 0; i < N + 8; i++) a[i] = -32768;
  for (int n = 0; n <= 3; n++)
    assert(dot_minus(a, a, n, 0) == 0u - n * 0x40000000u);
  for (int n = 16; n <= 40; n++)
    assert(dot_minus(a, a, n, 7) == 7u - n * 0x40000000u);

  for (int i = 0; i < N + 8; i++) {
    a[i] = (short) (i * 397 % 2001 - 1000);
    b[i] = (short) (i * 211 % 1801 - 900);
    u[i] = (unsigned short) (65535 - i);
  }
  for (int o = 0; o < 3; o++)
    for (int n = 0; n <= N; n++) {
      const short *x = a + o, *y = b + 2 * o;
      volatile unsigned vs = 5, vc = 0, vw = 0, vm = 0, vt = 2;
      for (int i = 0; i < n; i++) {
        vs = vs + x[i];
        vc = vc + (unsigned) (x[i] * -290 - x[i] * 3);
        vw = vw + (unsigned) x[i] * 40000u;
        vm = vm + (unsigned) x[i] * u[i];
        vt = vt - (unsigned) (y[i] * y[i + 1]);
      }
      assert((unsigned) dot(x, y, n) == ref(x, y, n));
      assert(dot_minus(x, y, n, 9) == 9 - ref(x, y, n));
      assert((unsigned) sum(x, n) == vs);
      assert((unsigned) scaled(x, -290, n) == vc);
      assert(wide(x, n) == vw);
      assert(mixed(x, u, n) == vm);
      int t;
      assert((unsigned) two(x, y, n, &t) == 1 + ref(x, y, n));
      assert((unsigned) t == vt);
    }
  return 0;
}
