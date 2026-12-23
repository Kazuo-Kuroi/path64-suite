// Small memmove calls with overlapping blocks, pointer arithmetic with
// negative 32-bit indexes, and the bit-counting builtins on 64-bit values.

#include <cassert>
#include <cstring>

#define NOINLINE __attribute__((noinline))

template <int N> NOINLINE void* move(void* d, const void* s) {
  return std::memmove(d, s, N);
}
template <int N> NOINLINE void* builtin_move(void* d, const void* s) {
  return __builtin_memmove(d, s, N);
}
template <int N> NOINLINE void move_ints(int* d, const int* s) {
  std::memmove(d, s, N * sizeof(int));
}

template <int N> void check_move() {
  for (int offset = -N - 1; offset <= N + 1; ++offset) {
    unsigned char a[256], b[256], want[256];
    for (int i = 0; i < 256; ++i)
      a[i] = b[i] = want[i] = static_cast<unsigned char>(i * 7 + 1);
    for (int i = 0; i < N; ++i)
      want[100 + offset + i] = static_cast<unsigned char>((100 + i) * 7 + 1);
    assert(move<N>(a + 100 + offset, a + 100) == a + 100 + offset);
    assert(builtin_move<N>(b + 100 + offset, b + 100) == b + 100 + offset);
    for (int i = 0; i < 256; ++i) {
      assert(a[i] == want[i]);
      assert(b[i] == want[i]);
    }
  }
}

template <int N> void check_move_ints() {
  for (int offset = -N; offset <= N; ++offset) {
    int a[64];
    for (int i = 0; i < 64; ++i)
      a[i] = i;
    move_ints<N>(a + 24 + offset, a + 24);
    for (int i = 0; i < 64; ++i) {
      const int j = i - 24 - offset;
      assert(a[i] == (j >= 0 && j < N ? 24 + j : i));
    }
  }
}

// Within one array and by a constant distance, which the compiler can see.
template <int To, int From, int N> NOINLINE void check_move_within() {
  unsigned char a[64], want[64];
  for (int i = 0; i < 64; ++i)
    a[i] = want[i] = static_cast<unsigned char>(i * 7 + 1);
  for (int i = 0; i < N; ++i)
    want[To + i] = static_cast<unsigned char>((From + i) * 7 + 1);
  std::memmove(a + To, a + From, N);
  for (int i = 0; i < 64; ++i)
    assert(a[i] == want[i]);
}
template <int Distance> void check_distance() {
  check_move_within<Distance, 0, 1>();
  check_move_within<0, Distance, 1>();
  check_move_within<Distance, 0, 8>();
  check_move_within<0, Distance, 8>();
  check_move_within<Distance, 0, 23>();
  check_move_within<0, Distance, 23>();
  check_move_within<Distance, 0, 40>();
  check_move_within<0, Distance, 40>();
}

NOINLINE char* add(char* p, int n) { return p + n; }
NOINLINE char* add_reversed(char* p, int n) { return n + p; }
NOINLINE char* subtract(char* p, int n) { return p - n; }
NOINLINE char* add_short(char* p, short n) { return p + n; }
NOINLINE char* add_assign(char* p, int n) { p += n; return p; }
NOINLINE char* add_unsigned(char* p, unsigned n) { return p + n; }
NOINLINE int* add_int(int* p, int n) { return p + n; }
NOINLINE int* subtract_int(int* p, int n) { return p - n; }

NOINLINE int clz(unsigned long x) { return __builtin_clzl(x); }
NOINLINE int clzll(unsigned long long x) { return __builtin_clzll(x); }
NOINLINE int ctz(unsigned long x) { return __builtin_ctzl(x); }
NOINLINE int ctzll(unsigned long long x) { return __builtin_ctzll(x); }
NOINLINE int parityll(unsigned long long x) { return __builtin_parityll(x); }

int main() {
  check_move<1>();
  check_move<2>();
  check_move<3>();
  check_move<7>();
  check_move<8>();
  check_move<12>();
  check_move<16>();
  check_move<24>();
  check_move<31>();
  check_move<32>();
  check_move<33>();
  check_move<64>();
  check_move_ints<2>();
  check_move_ints<5>();
  check_move_ints<8>();
  check_move_ints<16>();

  check_distance<1>();
  check_distance<3>();
  check_distance<4>();
  check_distance<5>();
  check_distance<6>();
  check_distance<7>();
  check_distance<8>();
  check_distance<13>();

  char chars[64];
  int ints[64];
  char* const c = chars + 32;
  int* const i = ints + 32;
  for (int n = -9; n < 10; ++n) {
    assert(add(c, n) - chars == 32 + n);
    assert(add_reversed(c, n) - chars == 32 + n);
    assert(subtract(c, n) - chars == 32 - n);
    assert(add_short(c, static_cast<short>(n)) - chars == 32 + n);
    assert(add_assign(c, n) - chars == 32 + n);
    assert(add_int(i, n) - ints == 32 + n);
    assert(subtract_int(i, n) - ints == 32 - n);
  }
  assert(add_unsigned(c, 5) - chars == 37);

  const int long_bits = sizeof(long) * 8;
  for (int n = 0; n < 64; ++n) {
    const unsigned long long bit = 1ULL << n;
    assert(clzll(bit) == 63 - n);
    assert(clzll(bit | 1) == 63 - n);
    assert(ctzll(bit) == n);
    assert(ctzll(bit | 1ULL << 63) == n);
    assert(parityll(bit) == 1);
    assert(parityll(bit ^ 1ULL << 63) == 0);
    if (n < long_bits) {
      assert(clz(1UL << n) == long_bits - 1 - n);
      assert(ctz(1UL << n) == n);
    }
  }
  return 0;
}
