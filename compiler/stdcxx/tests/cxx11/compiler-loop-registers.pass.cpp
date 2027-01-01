// Memory that LNO keeps in registers during a loop: the value has to be cut
// to the size of the element and extended to that of the expression.  Also a
// condition that unswitching moves out of the inner of two loops, a function
// that never returns, chained divisions in a narrow type, and narrow rotates.
#include <cassert>

#define NOINLINE __attribute__((noinline))
typedef unsigned long long ull;

signed char small[40][12];

NOINLINE long conditional(long n) {
  long last = 0;
  for (long i = 0; i < n; i++) {
    for (long j = 2; j < 6; j++) small[i][j] += small[i][2];
    if (i & 1) small[i][4] = 1;
    last += small[i][4];
  }
  return last;
}

long long from[8][12];
int kept[8][12];
ull to[8][12];

NOINLINE void compare(long m, long n) {
  long i, j;
  for (i = 0; i < n; i++) {
    for (j = 0; j < 2; j++) kept[i][j] = (int)((ull)from[i][j] - (ull)i);
    for (j = 0; j < m; j++)
      to[i][j] = (ull)kept[i][1] > (2ull - (ull)j * 3) ? (ull)kept[i][1] : 2;
  }
}

unsigned long grid[40][12];

NOINLINE void unswitch(long n) {
  for (long i = 0; i < n; i++)
    for (long j = 1; j < 7; j++)
      if ((grid[i][6] / 3ul) & 1) grid[i][j] = 65535ul;
}

void* forever(void*) {
  while (1) {
  }
}
void* (*volatile keep)(void*) = forever;

NOINLINE unsigned divide(unsigned char c) { return c / 16ul / 16ul; }
NOINLINE unsigned divide(unsigned short s) { return s / 256u / 256u; }
NOINLINE unsigned divide(unsigned u) { return u / 65536u / 65536u; }
NOINLINE unsigned divide_twice(unsigned char c) { return c / 5ul / 7ul; }

unsigned char bytes[4][12], turned[4][12];
unsigned short words[4][12], turned_words[4][12];

NOINLINE void rotate(long n, long m) {
  for (long i = 0; i < n; i++) {
    ull t = bytes[i][3] * (ull)m;
    for (long j = 1; j < 8; j++) {
      turned[i][j] ^= (unsigned char)(((ull)bytes[i][4] << 5) ^ (t >> 4));
      turned[i][j] = (unsigned char)(((ull)bytes[i][j] << 6) | ((ull)bytes[i][j] >> 2));
    }
    for (long j = 1; j < 8; j++)
      turned_words[i][j] =
          (unsigned short)(((ull)words[i][j] << 6) | ((ull)words[i][j] >> 10));
  }
}

int main() {
  int i, j;
  long expected = 0;
  for (i = 0; i < 40; i++)
    for (j = 0; j < 12; j++) small[i][j] = (i * 5 + j) % 100;
  for (i = 0; i < 40; i++)
    expected += i & 1 ? 1 : (signed char)(small[i][4] + (signed char)(small[i][2] * 2));
  assert(conditional(40) == expected);

  for (i = 0; i < 8; i++)
    for (j = 0; j < 12; j++) from[i][j] = (i * 2 + j) % 4;
  compare(9, 8);
  for (i = 0; i < 8; i++) {
    ull k = (ull)(long long)((i * 2 + 1) % 4 - i);
    for (j = 0; j < 9; j++) assert(to[i][j] == (k > 2ull - (ull)j * 3 ? k : 2));
  }

  for (i = 0; i < 40; i++)
    for (j = 0; j < 12; j++) grid[i][j] = i + j;
  unswitch(40);
  for (i = 0; i < 40; i++) {
    // 65535 / 3 is odd, so the condition stays true once it is
    bool set = ((i + 6) / 3) & 1;
    for (j = 0; j < 12; j++)
      assert(grid[i][j] == (set && j >= 1 && j < 7 ? 65535ul : (unsigned long)(i + j)));
  }

  assert(divide((unsigned char)200) == 0);
  assert(divide((unsigned short)60000) == 0);
  assert(divide(4000000000u) == 0);
  assert(divide_twice(200) == 5);

  for (i = 0; i < 4; i++)
    for (j = 0; j < 12; j++) bytes[i][j] = words[i][j] = i * 5000 + j * 77;
  rotate(4, 3);
  for (i = 0; i < 4; i++)
    for (j = 1; j < 8; j++) {
      assert(turned[i][j] == (bytes[i][j] << 6 & 255 | bytes[i][j] >> 2));
      assert(turned_words[i][j] == (words[i][j] << 6 & 65535 | words[i][j] >> 10));
    }
  return keep == 0;
}
