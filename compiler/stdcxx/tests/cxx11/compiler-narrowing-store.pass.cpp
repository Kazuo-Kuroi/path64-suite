// A 64-bit value that is stored in a 32-bit (or narrower) object is truncated,
// and has to be extended again according to the type it is read as. The
// optimizer and the code generator used to forward the untruncated value, or
// to extend it the wrong way.

#include <cassert>

#define NOINLINE __attribute__((noinline))

typedef unsigned U;
typedef unsigned long Z;
typedef long L;

struct T { int p; U q; short r; unsigned char s; };

int g0;
U g1;
unsigned short g2;

// stored value reloaded as signed and as unsigned
NOINLINE Z reload_both(Z a, T* t) { g1 = a; t->q = a; return g1 + (Z)(int)g1; }
NOINLINE Z reload_field(Z a, T* t) { t->q = a; g0 = a; return t->q * (Z)(int)t->q; }
NOINLINE Z store_twice(U a, T* t)
{ t->p = a - (Z)t->q; return -(U)t->p + (Z)(U)t->p; }

// partially redundant load
NOINLINE Z partial(int a, int c, U* m) { if (c) m[1] = a; return m[1]; }
NOINLINE Z partial_signed(Z a, Z b, T* t)
{ if (a & 1) t->p = a; if (b & 1) t->p = (Z)(U)t->p + 1; return (Z)(U)t->p + 1; }

// one load for a signed and an unsigned variable, both read as unsigned
NOINLINE Z load_both(U* m) { int v = m[1]; return (Z)m[1] + (Z)(U)v; }

// conditional move
NOINLINE Z select_reg(Z a, int c) { U v = 0; if (c) v = a; g1 = a; return v; }
NOINLINE Z select_shift(L a) { U v = 0; if (a >> 4) v = a + (Z)a; return (Z)v << 2; }
NOINLINE Z select_mem(Z a, T* t)
{ if (a & 1) t->q = a; else t->q = -a; return (Z)t->q + 1; }

// narrow loop variable widened to 64 bits
NOINLINE Z narrow_sum(L a)
{ signed char v = 0; for (int k = 0; k < 3; k++) v += a; return a + v; }

// constant part of a stored 32-bit sum
NOINLINE Z const_part(U a, L b, T* t)
{ U v = t->q - 65536u; return (v - (Z)a) & b; }

// the sign bit is needed by an arithmetic shift
NOINLINE int sign_bit(Z a)
{ U v = a | 2147483647u; g0 = 7; if (((L)(int)v >> 31) & 64) g0 = 9; return g0; }

// a negative value does not fit in 16 bits because its shifted byte does
NOINLINE Z narrow_shift(int a, L b)
{ signed char v = -(Z)a; g2 = v << 1; return g2 - b; }

// 32-bit constant used as a 64-bit factor
NOINLINE Z const_factor(L a, U b) { g0 = -1; return b + (U)g0 * (Z)a; }

// a 32-bit negation wraps around before a 64-bit operation uses it
NOINLINE Z negated(Z c, U* m) { g1 = -c; if (0u & 2) m[0] = c; return m[0] - (Z)g1; }
NOINLINE Z negated_sum(Z b, U* m)
{ for (int k = 0; k < 3; k++) g0 += 2147483647u; g1 = -b; if (0u & 2) m[0] = 1u;
  return (Z)g1 - g0; }
NOINLINE Z negated_diff(int c)
{ int v = 0; for (int k = 0; k < 3; k++) v += (Z)c; g1 = (v << 1) - 1u; return -(Z)g1; }
NOINLINE Z negated_quotient(Z a, Z b)
{ if (!(U)-(U)b) return 7; return (Z)(U)-(U)a / (Z)(U)-(U)b; }
NOINLINE Z negated_quotient64(Z a, Z b) { if (!b) return 7; return (0 - a) / (0 - b); }

// a shift by 32 or more leaves part of a zero-extended byte
NOINLINE Z byte_shift(Z b, T* t)
{ U v = 2147483647u; t->s = 0u - b; return ((Z)v & t->s) >> 4; }
NOINLINE Z byte_shift_left(Z a, Z b) { unsigned char x = b + a; return (Z)x << 36; }

// an expression that is computed again after its variable has changed
NOINLINE Z again_shift(int c, U* m)
{ m[0] = c; if ((L)g0 >> 1) g0 = m[0]; return (L)g0 >> 1; }
NOINLINE Z again_product(U c, Z d) { if (((L)g0 * d) & 1) g0 = c; return (L)g0 * d; }
NOINLINE int again_index(int* a, U c, U* m)
{ m[0] = c; if (a[g0]) g0 = m[0]; return a[g0]; }

// part of a stored value is loaded with a sign extension to 64 bits
NOINLINE Z load_part(U x, U* m, T* t)
{
  for (int k = 0; k < 3; k++) m[0] += x;
  if (m[0]) t->r = m[0] - 1u - 2147483647u;
  return t->r;
}

// the same narrow value is used with 32 and with 64 bits
NOINLINE Z both_widths(int c, U* m)
{
  short v;
  for (int k = 0; k < 3; k++) m[0] += (Z)c >> 1;
  v = m[0];
  g2 = (Z)v >> 31;
  return (U)v;
}

// used to stop the assembly phase: a 32-bit constant with its top bit set
NOINLINE Z top_bit_constant()
{ for (int k = 0; k < 3; k++) g1 += 0u; g1 = (g1 << 8) | (Z)(2147483647u << 8); return g1; }

// a 32-bit operation that does nothing still truncates
NOINLINE Z truncating_xor(Z b, L c) { U v = c ^ ((Z)(U)b >> 32); return (Z)(int)v - v; }

// an unsigned variable is loaded again after a store that may change it
NOINLINE Z load_again(U b, Z c, T* t, U* m)
{
  for (int k = 0; k < 3; k++) m[0] += b;
  if ((Z)m[0] & 64) t->q = c;
  if (m[0] & 1) t->p = 0u;
  return m[0];
}

// zero extension of a sign-extended value
NOINLINE void sign_and_zero(Z a, U* m)
{ m[0] = a; for (int k = 0; k < 3; k++) m[1] += (m[0] & (Z)(int)m[0]) >> 32; }

// float to double in a loop that counts down
double wide[40], other[40];
float narrow[40];
NOINLINE void count_down(int n) { for (int i = n - 1; i >= 0; i--) wide[i + 3] = narrow[i + 3]; }
NOINLINE void count_down_select(int n)
{ for (int i = n - 1; i >= 0; i--) other[i] = wide[i] > narrow[i] ? 10.0 : 1.0; }

// used to stop the scheduler
NOINLINE Z schedule(L a, int b, U c, U* m)
{ if (b) m[0] = c; m[1] = a & m[0]; if (0u & 2) m[1] = 0; return m[0] << 3; }

// the bytes of a sum are used by a store and by an overlapping copy
NOINLINE void sum_bytes(unsigned char* p, unsigned char* m, int n)
{
  L x;
  __builtin_memcpy(&x, p + 1, 8);
  x += n;
  __builtin_memcpy(m + 4, &x, 8);
  __builtin_memmove(p + 2, m + 6, 2);
}

int main()
{
  T t = { 0, 0, 0, 0 };
  U m[2];

  assert(reload_both(0x1ffffffffUL, &t) == 0xfffffffeUL);
  assert(reload_both(0x500000003UL, &t) == 6);
  assert(reload_field(0xfffffffffUL, &t) == 0xffffffff00000001UL);
  t.q = 1;
  assert(store_twice(0, &t) == 0x100000000UL);

  m[1] = 5;
  assert(partial(-1, 1, m) == 0xffffffffUL);
  assert(partial(-1, 0, m) == 0xffffffffUL);
  assert(partial_signed(0x1ffffffffUL, 0, &t) == 0x100000000UL);
  assert(partial_signed(0x1ffffffffUL, 1, &t) == 1);

  m[1] = 0xfffffff8U;
  assert(load_both(m) == 0x1fffffff0UL);

  assert(select_reg(0xf00000001UL, 1) == 1);
  assert(select_reg(0xf00000001UL, 0) == 0);
  assert(select_shift(0xc0000000L) == 0x200000000UL);
  assert(select_mem(0x700000001UL, &t) == 2);
  assert(select_mem(0x700000002UL, &t) == 0xffffffffUL);

  assert(narrow_sum(-1) == (Z)-4);
  assert(narrow_sum(50) == 50 - 106);

  t.q = 1;
  assert(const_part(0, -1, &t) == 0xffff0001UL);
  assert(sign_bit(0) == 7);
  assert(sign_bit(0x80000000UL) == 9);
  assert(narrow_shift(1, 0) == 0xfffe);
  assert(const_factor(2, 3) == 0x1fffffffeUL + 3);

  m[0] = 7;
  assert(negated(1, m) == 7 - 0xffffffffUL);
  g0 = 1;
  assert(negated_sum(1, m) == 0xffffffffUL - 0x7ffffffeUL);
  assert(negated_diff(1) == 0 - 5UL);
  assert(negated_diff(0) == 0 - 0xffffffffUL);
  assert(negated_quotient(1, 2) == 1);
  assert(negated_quotient(2, 1) == 0);
  assert(negated_quotient64(1, 2) == 1);
  assert(negated_quotient64(2, 1) == 0);
  assert(byte_shift(1, &t) == 15);
  assert(byte_shift_left(0xff, 0x82) == 0x81000000000UL);
  m[0] = 6;
  assert(schedule(3, 0, 9, m) == 48 && m[1] == 2);
  assert(schedule(3, 1, 9, m) == 72 && m[1] == 1);
  unsigned char p[16], q[16];
  for (int i = 0; i < 16; i++) p[i] = i, q[i] = 0;
  sum_bytes(p, q, 1);
  assert(q[4] == 2 && q[5] == 2 && q[11] == 8 && p[2] == 3 && p[3] == 4);

  g0 = 4;
  assert(again_shift(-4, m) == (Z)-2);
  g0 = 1;
  assert(again_product(-1, 3) == (Z)-3);
  int a[3] = { 5, 6, 7 };
  g0 = 1;
  assert(again_index(a + 1, -1, m) == 5);

  m[0] = 0;
  assert(load_part(0x5555, m, &t) == (Z)-1);

  m[0] = 0xffff;
  assert(both_widths(0, m) == 0xffffffffUL && g2 == 0xffff);
  assert(top_bit_constant() == 0xffffff00UL);

  assert(truncating_xor(5, 0x700000001L) == 0);
  m[0] = 0x80000040U;
  assert(load_again(0, 1, &t, m) == 0x80000040UL);

  m[1] = 5;
  sign_and_zero(0x80000001UL, m);
  assert(m[0] == 0x80000001U && m[1] == 5);
  for (int i = 0; i < 40; i++) narrow[i] = i * 1.5f;
  count_down(33);
  for (int i = 0; i < 40; i++) assert(wide[i] == (i >= 3 && i < 36 ? i * 1.5 : 0.0));
  for (int i = 0; i < 40; i++) wide[i] = i % 3 ? 100.0 : -1.0;
  count_down_select(33);
  for (int i = 0; i < 33; i++) assert(other[i] == (i % 3 ? 10.0 : 1.0));
  return 0;
}
