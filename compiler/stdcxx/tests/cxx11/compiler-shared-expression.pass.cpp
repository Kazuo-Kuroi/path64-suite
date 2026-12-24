// Values that use the previous value twice, as in x ^= x << 13.  Copy
// propagation doubled the expression with every step, and the compiler did
// not finish at -O3.
#include <cassert>

typedef unsigned long Z;
static Z state = 88172645463325252UL;
static Z next() { state ^= state << 13; state ^= state >> 7; state ^= state << 17; return state; }
static long value() { return (long)(next() % (next() & 1 ? 13 : 401)) - (next() & 1 ? 6 : 200); }

long a[100], b[100], c[100], d[100], e[100], f[100];

__attribute__((noinline)) void fill() {
  for (int i = 0; i < 100; i++) {
    a[i] = value(); b[i] = value(); c[i] = value();
    d[i] = value(); e[i] = value(); f[i] = value();
  }
}

#define STEP(v) v ^= v << 13, v ^= v >> 7, v ^= v << 17
#define STEP4(v) STEP(v), STEP(v), STEP(v), STEP(v)

__attribute__((noinline)) Z in_step(Z s, int n) {
  Z t = 0;
  for (int i = 0; i < n; i++, STEP4(s), STEP4(s)) t += s;
  return t + s;
}

// The same without anything to propagate.
static Z plain(volatile Z &s) {
  Z v = s; v ^= v << 13; s = v;
  v = s; v ^= v >> 7; s = v;
  v = s; v ^= v << 17; s = v;
  return v;
}

int main() {
  volatile Z s = state;
  fill();
  long *all[6] = {a, b, c, d, e, f};
  for (int i = 0; i < 100; i++)
    for (int k = 0; k < 6; k++) {
      // the order of the calls in value() is not specified: check the range
      assert(all[k][i] >= -200 && all[k][i] <= 394);
    }
  for (int i = 0; i < 600 * 3; i++) plain(s);
  assert(s == state);

  s = 12345;
  Z t = 0;
  for (int i = 0; i < 20; i++) { t += s; for (int k = 0; k < 8; k++) plain(s); }
  assert(in_step(12345, 20) == t + s);
  return 0;
}
