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
  return 0;
}
