// Results of calls inside larger expressions, and comparisons and divisions of
// unsigned values in 64-bit expressions.  At -O0 the return register could be
// reused before the value was read, or the compiler aborted.
#include <cassert>
#include <cmath>

#define NI __attribute__((noinline))
typedef unsigned U;
typedef long L;

NI bool odd(int x) { return x & 1; }
NI int inc(int x) { return x + 1; }
NI U mul(int x) { return x * 2000003u; }
NI signed char low(int x) { return x; }

NI bool sign_and_rem(double *e, int i) { return e[i] == 0 && !std::signbit(e[i]) == (i % 3 != 1); }
NI int branch(int x, int i) { if (!odd(x) == (i % 3 != 1)) return 1; return 2; }
NI int select(int x, int i) { return !odd(x) == (i % 3 != 1) ? x : i; }
NI int both(int a, int b) { return a == 0 && (!inc(a) - (inc(b) != 0)) == b / 7 - 1; }
NI L sum_not(int a, int b) { L s = b % 10; s += (U)!odd(a + 1) * (U)(mul(b - 2) != 0); return s; }
NI int loop(int a, int b) { int n = 0; for (int k = 0; k < 3 && !odd(a) == (b % 3 != 1); k++) { a += 2; n++; } return n; }

NI int ge(U u) { if ((L)u >= 33) return 1; return 2; }
NI L lt(U u, int a) { return (L)u < (L)(a != 0); }
NI L ge_mem(U *p) { return (L)*p >= (L)!p[1]; }
NI L big(int a) { return (L)(a != 0) < 4294967000L; }
NI L mixed(U u, int i) { return (L)u > (L)i; }
NI L both_u(U u, U v) { return (L)u < (L)v; }
NI L shifted(int a, int b) { L k = 0; for (; k < 3 && (L)((U)low(a) >> (b & 15)) >= (L)!odd(b); k++); return k; }

NI U mul_rem(int a) { return 33 * (U)a % 3; }
NI U mul_rem2(int a) { return 12 * (U)a % 4; }
NI L two_rems(U a, U b) { L s = a % 4294967287u; s += b % 4294967287u; return s; }
NI L two_divs(U a, U b) { return (L)(a / 4000000000u) * 10 + b / 4000000000u; }

int main() {
  double z[3] = {0.0, 0.0, -0.0};
  volatile int zero = 0;
  assert(sign_and_rem(z, zero) && !sign_and_rem(z, zero + 1) && !sign_and_rem(z, zero + 2));
  assert(branch(2, 3) == 1 && branch(3, 3) == 2 && branch(3, 4) == 1 && branch(2, 4) == 2);
  assert(select(2, 3) == 2 && select(3, 3) == 3 && select(5, 4) == 5 && select(2, 4) == 4);
  assert(both(0, 3) && !both(0, 8) && !both(1, 3));
  assert(sum_not(1, 25) == 6 && sum_not(2, 25) == 5 && sum_not(1, 2) == 2);
  assert(loop(2, 3) == 3 && loop(3, 3) == 0 && loop(3, 4) == 3);

  assert(ge(4294967295u) == 1 && ge(33) == 1 && ge(32) == 2 && ge(0) == 2);
  assert(!lt(4000000000u, 1) && lt(0, 1) && !lt(0, 0));
  U p[2] = {4000000000u, 0}, q[2] = {0, 0};
  assert(ge_mem(p) && !ge_mem(q));
  assert(big(0) && big(1));
  assert(mixed(4000000000u, -1) && mixed(0, -1) && mixed(4000000000u, 5) && !mixed(3, 5));
  assert(both_u(5, 4000000000u) && !both_u(4000000000u, 5));
  assert(shifted(-1, 0) == 3 && shifted(0, 2) == 0 && shifted(0, 1) == 3);

  volatile U big_product = 33 * 1500000000u;
  assert(mul_rem(1500000000) == big_product % 3 && mul_rem(1) == 0);
  assert(mul_rem2(1500000001) == 0);
  assert(two_rems(4294967295u, 4294966297u) == 4294966305L);
  assert(two_rems(5, 4294967290u) == 8);
  assert(two_divs(4100000000u, 7) == 10 && two_divs(7, 4100000000u) == 1);
  return 0;
}
