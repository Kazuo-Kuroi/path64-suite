// Loops in which one iteration writes or reads what another one writes. They
// must not be vectorized with the statements in their original order.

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
  }
  return 0;
}
