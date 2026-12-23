// Widening of int values that were computed from unsigned parameters.
#include <cassert>

#define NOINLINE __attribute__((noinline))
typedef unsigned U;
typedef long long L;

// The zero extension must see the sum, not just the part before the constant.
NOINLINE L zero_extend_sum(U x)
{
    int a = (int)(x & 255) - 100;
    return 1 + (L)(U)a;
}

// The second use of x is in another block, where the register that x was
// passed in may already hold something else.
NOINLINE L product_after_branch(U x, U y, U z)
{
    int a = (int)(x & 255) - 100, b = (int)(y & 127) - 60, c = (int)(z & 31) - 9;
    return a != b ? (a + 1) * (L)c : 1;
}

NOINLINE L scale_after_branch(U x, U y)
{
    int a = (int)(x & 255) - 100, b = (int)(y & 127) - 60;
    return a <= b ? a * 3LL : 1;
}

// Narrowing back to int sign-extends, although the zero extension before it
// reads an int as unsigned.
NOINLINE L sign_extend_again(U x)
{
    int a = (int)(x & 255) - 100;
    return (L)(int)(L)(U)(a * 3);
}

// The two shifts become one operation that extracts bits, on a choice of two
// constants.
NOINLINE L shift_choice(int x)
{
    int a = 0;
    if (x) a = 3;
    return (L)((unsigned long long)a << 2) >> 3;
}

// A signed char kept in a 64-bit register must be extended to all of it.
long small_g1, small_g2;
__attribute__((noinline)) unsigned long small_in_wide(unsigned *m, unsigned b)
{
  signed char v = 0;
  v = (unsigned long)(int)m[0];
  small_g1 = (unsigned long)b;
  return (((unsigned long)small_g2 ^ (unsigned long)small_g1)
          - ((unsigned long)(int)v | 2147483647ul)) - (unsigned long)(long)m[0];
}

int main()
{
    assert(shift_choice(0) == 0 && shift_choice(1) == 1);
    assert(sign_extend_again(0) == -300);
    assert(sign_extend_again(200) == 300);
    assert(zero_extend_sum(0) == 4294967197LL);
    assert(zero_extend_sum(150) == 51);
    assert(product_after_branch(0, 0, 0) == 891);
    assert(product_after_branch(100, 60, 0) == 1);
    assert(product_after_branch(200, 5, 31) == 2222);
    assert(scale_after_branch(0, 0) == -300);
    assert(scale_after_branch(200, 0) == 1);
  {
    unsigned m = 0xffffffffu;
    assert(small_in_wide(&m, 0xffffffffu) == 1);
    m = 5;
    assert(small_in_wide(&m, 7) == 7ul - 2147483647ul - 5);
  }
  return 0;
}
