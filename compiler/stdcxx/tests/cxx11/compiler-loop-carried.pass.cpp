// Values that a loop reuses from an earlier iteration instead of loading
// them again.  Each one needs its own value for the first iterations.
#include <cassert>

#define NI __attribute__((noinline))

// One value stored to two places: the compiler stopped with "conflicting
// prolog backpatch".
NI void two_stores(unsigned *p, int n) {
  for (int i = 1; i <= n; i++) { p[i+1] = p[i] + p[i+1]; p[i+2] = p[i+1]; }
}
NI void two_stores_ref(volatile unsigned *p, int n) {
  for (int i = 1; i <= n; i++) { p[i+1] = p[i] + p[i+1]; p[i+2] = p[i+1]; }
}

// The value reused for r[i+2] is itself stored and reused as q[i].
NI void chain(unsigned long *q, unsigned long *r, int n) {
  for (int i = 0; i < n; i++) { q[i+3] = r[i+2]; r[i+3] = q[i] - r[i]; }
}
NI void chain_ref(volatile unsigned long *q, volatile unsigned long *r, int n) {
  for (int i = 0; i < n; i++) { q[i+3] = r[i+2]; r[i+3] = q[i] - r[i]; }
}

// The sign of t alternates: this is not a sum.
NI int alternating(int *p, int t, int n) {
  for (int i = 0; i < n; i++) t = 3 + p[i] - t;
  return t;
}
NI int alternating_ref(volatile int *p, volatile int t, int n) {
  for (int i = 0; i < n; i++) t = 3 + p[i] - t;
  return t;
}

int main() {
  for (int n = 0; n < 20; n++) {
    unsigned a[32], b[32];
    unsigned long q[32], r[32], s[32], t[32];
    int c[32];
    for (int i = 0; i < 32; i++) {
      a[i] = b[i] = i * i + 1;
      q[i] = s[i] = i * 5 + 100;
      r[i] = t[i] = i * 3 + 1000;
      c[i] = i * i + 1;
    }
    two_stores(a, n); two_stores_ref(b, n);
    chain(q, r, n); chain_ref(s, t, n);
    for (int i = 0; i < 32; i++) assert(a[i] == b[i] && q[i] == s[i] && r[i] == t[i]);
    assert(alternating(c, 2, n) == alternating_ref(c, 2, n));
  }
  return 0;
}
