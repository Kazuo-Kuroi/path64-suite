// Adjacent loops must not be merged if one of them may write, through a
// pointer or as a block, a variable that the other one uses.

#include <cassert>
#include <cstring>

#define NOINLINE __attribute__((noinline))

struct S { long p; int f; int g; };

// The second loop writes what the first one reads.
NOINLINE void read_then_store(int x, int y, int n, int* out) {
  int a = 0, b = x;
  for (int i = 0; i < 4; ++i) a = b;
  for (int i = 0; i < 4; ++i) { int* s = n ? &a : &b; *s = y; }
  out[0] = a, out[1] = b;
}

// The second loop reads what the first one writes.
NOINLINE void store_then_read(int x, int y, int n, int* out) {
  int a = 0, b = x;
  for (int i = 0; i < 4; ++i) { int* s = n ? &a : &b; *s = y + i; }
  for (int i = 0; i < 4; ++i) a += b;
  out[0] = a, out[1] = b;
}

// Both loops write it.
NOINLINE int store_then_write(int x, int n) {
  int a = 0, b = x;
  for (int i = 0; i < 4; ++i) { int* s = n ? &a : &b; *s = i + 10; }
  for (int i = 0; i < 4; ++i) b = i;
  return a * 100 + b;
}

NOINLINE void read_then_field(const S* x, const S* y, int n, int* out) {
  S a = *x, b = *x;
  S* s = n ? &a : &b;
  for (int i = 0; i < 4; ++i) a.f = b.f;
  for (int i = 0; i < 4; ++i) s->f = y->f;
  out[0] = a.f, out[1] = b.f;
}

NOINLINE void read_then_struct(const S* x, const S* y, int n, int* out) {
  S a = *x, b = *x, c = *y;
  for (int i = 0; i < 4; ++i) a.f = b.f;
  for (int i = 0; i < 4; ++i) { S* s = n ? &a : &b; *s = c; }
  out[0] = a.f, out[1] = b.f;
}

NOINLINE void read_then_block(int* to, int* from, const int* fill) {
  for (int i = 0; i < 4; ++i) to[i] = from[3];
  for (int i = 0; i < 4; ++i) std::memcpy(from, fill, 64);
}

struct { int first, rest[3]; } global;
NOINLINE void read_then_global(int* p, int* q, int n) {
  for (int i = 0; i < 4; ++i) p[i] = global.first;
  for (int i = 0; i < 4; ++i) q[i * n] = i + 20;
}

// The value that the last iteration stores must survive vectorization.
NOINLINE int last_value(const int* p, int m, int* sum) {
  struct { int f, g; } t = {7, 8};
  int* z = &t.g;
  int a[24];
  for (int i = 0; i < m; ++i) { t.g = i + 1; a[i] = *z - p[i]; }
  *sum = 0;
  for (int i = 0; i < m; ++i) *sum += a[i];
  return t.g;
}

int main() {
  int out[2];
  for (int n = 0; n < 2; ++n) {
    read_then_store(1, 11, n, out);
    assert(out[0] == (n ? 11 : 1) && out[1] == (n ? 1 : 11));
    store_then_read(1, 11, n, out);
    assert(out[0] == (n ? 14 + 4 : 4 * 14) && out[1] == (n ? 1 : 14));
    assert(store_then_write(5, n) == (n ? 1303 : 3));

    const S x = {0, 1, 2}, y = {0, 11, 12};
    read_then_field(&x, &y, n, out);
    assert(out[0] == (n ? 11 : 1) && out[1] == (n ? 1 : 11));
    read_then_struct(&x, &y, n, out);
    assert(out[0] == (n ? 11 : 1) && out[1] == (n ? 1 : 11));
  }

  int to[4], from[16], fill[16];
  for (int i = 0; i < 16; ++i) from[i] = i, fill[i] = 50 + i;
  read_then_block(to, from, fill);
  for (int i = 0; i < 4; ++i) assert(to[i] == 3 && from[i] == 50 + i);

  int p[4];
  global.first = 7;
  read_then_global(p, &global.first, 0);
  for (int i = 0; i < 4; ++i) assert(p[i] == 7);
  assert(global.first == 23);

  int zero[24] = {0};
  for (int m = 0; m <= 24; ++m) {
    int sum;
    assert(last_value(zero, m, &sum) == (m ? m : 8));
    assert(sum == m * (m + 1) / 2);
  }
  return 0;
}
