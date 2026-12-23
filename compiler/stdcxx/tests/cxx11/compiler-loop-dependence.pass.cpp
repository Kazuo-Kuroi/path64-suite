// Loops in which one iteration writes or reads what another one writes. They
// must not be vectorized with the statements in their original order, and a value
// must not be carried over from an earlier iteration if a store may have changed
// it since.

#include <cassert>

#define NOINLINE __attribute__((noinline))

// Runs BODY as an optimized loop on local arrays, and again on volatile ones.
#define TEST(NAME, BODY)                                                      \
  template <class C, class D>                                                 \
  inline void NAME##_loop(C& c, D& d, int m, int g) {                         \
    for (int i = 0; i < m; ++i) { BODY }                                      \
  }                                                                           \
  NOINLINE void NAME(const int* x, int m, int g) {                            \
    int c[40], d[40];                                                         \
    volatile int vc[40], vd[40];                                              \
    for (int i = 0; i < 40; ++i) { c[i] = x[i]; d[i] = x[i] * 3 + 1; }        \
    for (int i = 0; i < 40; ++i) { vc[i] = x[i]; vd[i] = x[i] * 3 + 1; }      \
    NAME##_loop(c, d, m, g);                                                  \
    NAME##_loop(vc, vd, m, g);                                                \
    for (int i = 0; i < 40; ++i) assert(c[i] == vc[i] && d[i] == vd[i]);      \
  }

TEST(constants, c[i] = 5; c[i + 1] = g;)
TEST(counter, c[i] = i; c[i + 1] = g;)
TEST(output, c[i] = d[i] + 1; c[i + 1] = d[i] + 7;)
TEST(anti, c[i] = g + i; d[i] = c[i + 1];)
TEST(anti_op, c[i] = 5; d[i] = c[i + 1] + 2;)
TEST(flow, d[i] = c[i]; c[i + 1] = g;)
TEST(flow_two, d[i] = c[i] + 1; c[i + 2] = i;)
TEST(three, c[i] = 5; d[i] = g; c[i + 1] = i;)
TEST(forward, c[i] = g; d[i] = c[i];)
TEST(reversed, c[i + 1] = g; c[i] = d[i] + 1;)
TEST(far_apart, c[i] = 5; c[i + 8] = g;)
TEST(same_place, c[i] = 9; c[0] = c[0] * 2 + c[3 - (i & 3)];)

// *p is also p[i] in the first iteration, and q[i] in some later one.
template <class T>
NOINLINE void read_back(T* p, T* q, int m) {
  for (int i = 0; i < m; ++i) { p[i] = q[0]; *p = *p * 2 + 1; }
}
template <class T>
NOINLINE void write_back(T* p, T* q, int m) {
  for (int i = 0; i < m; ++i) { q[i] = 3; *p = *p * 2 + 1; }
}

// The use of v after the loop folds to 0, and so does the division. The loop
// optimizer must not look at the deleted expressions.
NOINLINE unsigned long folded_use(int b) {
  unsigned v = 0, w = 0;
  for (int i = 0; i < 3; ++i) { v += (unsigned long)(long)b; w += b; }
  return (unsigned long)((long)(unsigned long)v >> 32) + 0 / (w | 1) + 3;
}

template <class T>
void test_invariant() {
  for (int m = 0; m <= 8; ++m) {
    for (int o = 0; o <= 8; ++o) {
      T a[24], b[24];
      volatile T va[24], vb[24];
      for (int i = 0; i < 24; ++i) { a[i] = b[i] = i + 2; va[i] = vb[i] = i + 2; }
      read_back(a, a + o, m);
      write_back(b + o, b, m);
      for (int i = 0; i < m; ++i) {
        va[i] = va[o]; va[0] = va[0] * 2 + 1;
        vb[i] = 3; vb[o] = vb[o] * 2 + 1;
      }
      for (int i = 0; i < 24; ++i) assert(a[i] == va[i] && b[i] == vb[i]);
    }
  }
}

int main() {
  int x[40];
  for (int i = 0; i < 40; ++i) x[i] = i * 7 - 50;
  for (int m = 0; m <= 32; ++m) {
    constants(x, m, 9);
    counter(x, m, 9);
    output(x, m, 9);
    anti(x, m, 9);
    anti_op(x, m, 9);
    flow(x, m, 9);
    flow_two(x, m, 9);
    three(x, m, 9);
    forward(x, m, 9);
    reversed(x, m, 9);
    far_apart(x, m, 9);
    same_place(x, m, 9);
  }
  assert(folded_use(-5) == 3);
  test_invariant<int>();
  test_invariant<long>();
  test_invariant<float>();
  test_invariant<double>();
  return 0;
}
