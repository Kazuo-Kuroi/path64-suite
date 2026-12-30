/* In C the type of a bit-field wider than int has as many bits as the bit-field,
   as in GCC. The default front end computed in 64 bits, but compared with
   constants cut to that width. (With -fpsclang such values have the declared
   type, as in clang.)
   Not run by check.py, which compiles C++. Compile with pathcc -O0 and -O2; the
   program returns 0. */
typedef unsigned long long U;
struct S { U a : 43; U b : 60; long long c : 43; U e : 33; } g = { 1, 3, -1, 0x1ffffffffull };
#define N __attribute__((noinline))
N int less(struct S* p) { return (p->a - p->b) < -20; }
N int less_var(struct S* p, int k) { return (p->a - p->b) < k; }
N int less_sum(struct S* p) { return (p->e + p->e) < -1; }
N U difference(struct S* p) { return p->a - p->b; }
N U product(struct S* p) { return p->e * p->e * p->a; }
N U shifted(struct S* p, int k) { return p->e << k; }
N U inverted(struct S* p) { return ~p->a; }
N U negated(struct S* p) { return -p->a; }
N U divided(struct S* p) { return (p->a - p->b) / 7; }
N int is_zero(struct S* p) { return !(p->e + 1); }
N U assigned(struct S* p, U v) { return (p->a = v) + 1; }
N long long assigned_signed(struct S* p, long long v) { return p->c = v; }

int main(void) {
  const U m33 = (1ull << 33) - 1, m43 = (1ull << 43) - 1, m60 = (1ull << 60) - 1;
  struct S s = g;
  if (less(&s) != ((m60 - 1) < (m60 - 19))) return 2;
  if (less_var(&s, -20) != less(&s)) return 3;
  if (!less_sum(&s)) return 4;
  if (difference(&s) != m60 - 1) return 5;
  if (product(&s) != 1) return 6;
  if (shifted(&s, 4) != (m33 & ~15ull)) return 7;
  if (inverted(&s) != m43 - 1) return 8;
  if (negated(&s) != m43) return 9;
  if (divided(&s) != (m60 - 1) / 7) return 10;
  if (!is_zero(&s)) return 11;
  if (assigned(&s, ~0ull) != 0 || s.a != m43 || s.b != 3) return 12;
  if (assigned_signed(&s, m43 >> 1 | 1ull << 50) != (long long)(m43 >> 1) || s.e != m33) return 13;
  if (assigned_signed(&s, m43) != -1) return 14;
  s.a = 1; s.b = 100;
  if (!less(&s) || !less_var(&s, -20)) return 15;
  return 0;
}
