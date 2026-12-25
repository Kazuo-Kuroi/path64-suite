// Values wider than the variable they are stored in.
//
// The vectorizer added the elements of an int array to a short sum as if they
// were shorts, and took x[i] with i += 2 for adjacent elements. A stored value
// was also reused without the truncation that the store implies.
#include <assert.h>

#define NOINLINE __attribute__((noinline))

#define TEST(name, S, E)                                                       \
  NOINLINE S sum_##name(int n, S s, E *p)                                      \
  { for (int i = 0; i < n; i++) s += p[i]; return s; }                         \
  NOINLINE S diff_##name(int n, S s, E *p)                                     \
  { for (int i = 0; i < n; i++) s -= p[i]; return s; }                         \
  NOINLINE S even_##name(int n, S s, E *p)                                     \
  { for (int i = 0; i < n; i += 2) s += p[i]; return s; }                      \
  void check_##name()                                                          \
  {                                                                            \
    E *v = (E *)data;                                                          \
    unsigned long long all = 0, even = 0;                                      \
    for (int n = 0; n < 60; n++) {                                             \
      assert(sum_##name(n, 3, v) == (S)(3 + all));                             \
      assert(diff_##name(n, 3, v) == (S)(3 - all));                            \
      assert(even_##name(n, 3, v) == (S)(3 + even));                           \
      all += (unsigned long long)v[n];                                         \
      if (n % 2 == 0)                                                          \
        even += (unsigned long long)v[n];                                      \
    }                                                                          \
  }

int data[128] __attribute__((aligned(16)));

TEST(short_int, short, int)
TEST(ushort_int, unsigned short, int)
TEST(schar_int, signed char, int)
TEST(uchar_short, unsigned char, short)
TEST(short_llong, short, long long)
TEST(uint_llong, unsigned, long long)
TEST(uint_ullong, unsigned, unsigned long long)
TEST(short_short, short, short)
TEST(uint_uint, unsigned, unsigned)

unsigned short g;

NOINLINE unsigned long long stored(int a, unsigned *m)
{
  g = (unsigned long long)(long long)a >> 20;
  if (g & 2)
    m[0] = 1;
  return (unsigned long long)g >> 8;
}

int main()
{
  unsigned x = 1;
  for (int i = 0; i < 128; i++) {
    x = x * 1103515245u + 12345;
    data[i] = (int)x;
  }
  check_short_int();
  check_ushort_int();
  check_schar_int();
  check_uchar_short();
  check_short_llong();
  check_uint_llong();
  check_uint_ullong();
  check_short_short();
  check_uint_uint();

  unsigned m[2] = {0, 0};
  assert(stored(-1, m) == 0xff);
  assert(stored((int)0x80000000, m) == 0xf8);
  assert(stored(0x7fffffff, m) == 0x07);
  return 0;
}
