// Copies of small blocks and structs, which are expanded before the main
// optimizer: overlapping blocks, temporaries, variables that are also accessed
// through a pointer, by a function or by an asm, and arrays of characters.

#include <cassert>
#include <cstring>

#define NOINLINE __attribute__((noinline))

struct Bytes { long a; char z[16]; };
struct Mixed { double d; int i; float f; short s; char z[6]; };
struct Pair { int a, b; };

static char* kept;
NOINLINE void keep(void* p) { kept = static_cast<char*>(p); }
NOINLINE void poke(int i) { kept[i] = 99; }
NOINLINE void bump(void* p, int n) {
  for (int i = 0; i < n; ++i)
    ++static_cast<char*>(p)[i];
}

inline void copy16(void* to, const void* from) {
  char buffer[16];
  std::memcpy(buffer, from, 16);
  std::memcpy(to, buffer, 16);
}

// Copies forward in overlapping steps.
NOINLINE void copy_steps(char* to, const char* from, int n) {
  do {
    copy16(to, from);
    to += 8, from += 8;
  } while ((n -= 8) > 0);
}

template <class T> NOINLINE void pick(T* out, const T* x, const T* y, int n) {
  T a = *x, b = *y, t[2];
  t[n & 1] = a;
  t[!(n & 1)] = b;
  out[0] = t[0];
  { T swap = a; a = b; b = swap; }
  out[1] = a;
  T* s = n & 1 ? &a : &b;
  *s = t[1];
  out[2] = a;
  out[3] = b;
}

template <class T> void check_pick() {
  T x, y, out[4];
  for (unsigned i = 0; i < sizeof(T); ++i) {
    reinterpret_cast<char*>(&x)[i] = char(i + 1);
    reinterpret_cast<char*>(&y)[i] = char(i + 101);
  }
  for (int n = 0; n < 2; ++n) {
    pick(out, &x, &y, n);
    const T& first = n ? y : x;
    const T& second = n ? x : y;
    assert(!std::memcmp(&out[0], &first, sizeof(T)));
    assert(!std::memcmp(&out[1], &y, sizeof(T)));
    assert(!std::memcmp(&out[2], n ? &second : &y, sizeof(T)));
    assert(!std::memcmp(&out[3], n ? &x : &second, sizeof(T)));
  }
}

NOINLINE int escapes(const Pair* p) {
  Pair a = *p, b;
  keep(&a);
  poke(0);
  b = a;
  bump(&b, sizeof b);
  a = b;
  poke(4);
  return int(unsigned(a.a) * 1000 + unsigned(a.b));
}

NOINLINE int through_asm(const Pair* p) {
  Pair a = *p, b = a;
#if defined(__x86_64__)
  __asm__ volatile("movl $7,4(%0)" : : "r"(&b) : "memory");
#else
  b.b = 7;
#endif
  a = b;
  return a.a * 10 + a.b;
}

// Extracts bytes of a value that is copied as a whole, with many values live.
NOINLINE long bytes_of(const Bytes* p, long* out) {
  Bytes b = *p, c = b;
  long sum = 0;
  for (int i = 0; i < 16; ++i)
    out[i] = c.z[i];
  out[16] = c.z[1] * c.z[2] + c.z[9] * c.z[10] + c.z[3] - c.z[12];
  for (int i = 0; i < 17; ++i)
    sum = sum * 3 + out[i];
  return sum + b.a;
}

int main() {
  char text[64], copy[64];
  for (int i = 0; i < 64; ++i)
    text[i] = char(i);

  copy_steps(copy, text, 40);
  assert(!std::memcmp(copy, text, 48));
  // Every step reads what the one before it has written.
  char expected[64];
  for (int i = 0; i < 64; ++i)
    expected[i] = char(i);
  for (int step = 0; step < 16; step += 8) {
    char all[16];
    for (int i = 0; i < 16; ++i) all[i] = expected[step + i];
    for (int i = 0; i < 16; ++i) expected[step + 4 + i] = all[i];
  }
  copy_steps(text + 4, text, 16);
  assert(!std::memcmp(text, expected, 64));
  for (int i = 0; i < 64; ++i)
    text[i] = char(i);
  std::memmove(text + 1, text, 17);
  for (int i = 0; i < 17; ++i)
    assert(text[i + 1] == i);

  check_pick<Bytes>();
  check_pick<Mixed>();
  check_pick<Pair>();
  check_pick<char>();

  const Pair pair = {1, 2};
  // Byte 0 becomes 99 and all are incremented; the last poke is after the copy.
  assert(escapes(&pair) == int((100u + 0x01010100) * 1000 + 99 + 0x01010100));
  assert(through_asm(&pair) == 17);

  Bytes b;
  b.a = 5;
  long out[17], sum = 0;
  for (int i = 0; i < 16; ++i)
    b.z[i] = char(i % 2 ? -i : i * 5);
  const long got = bytes_of(&b, out);
  for (int i = 0; i < 16; ++i) {
    assert(out[i] == b.z[i]);
    sum = sum * 3 + out[i];
  }
  assert(got == sum * 3 + out[16] + 5);
  return 0;
}
