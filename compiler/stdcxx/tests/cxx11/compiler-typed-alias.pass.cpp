// Block copies under type-based aliasing. The compiler copies structs, memcpy
// blocks, and struct arguments and results in pieces of its own choice, which
// may alias objects of any type.
// PATH64_FLAGS: -OPT:alias=typed

#include <cassert>
#include <cstring>

#define NOINLINE __attribute__((noinline))

struct Mixed { float f; int i; };
struct Pointer { char* p; long l; };
struct Shorts { short a, b; };
struct Floats { float a, b, c; };
struct Large { float f[20]; int i[20]; };

NOINLINE float assign(Mixed* a, const Mixed* b, float* f) {
  float before = *f;
  *a = *b;
  return before * 100 + *f;
}
NOINLINE float assign_large(Large* a, const Large* b, float* f) {
  float before = *f;
  *a = *b;
  return before * 100 + *f;
}
NOINLINE long assign_pointer(Pointer* a, const Pointer* b, char** f) {
  char* before = *f;
  *a = *b;
  return *f - before;
}
NOINLINE float store_then_assign(Mixed* a, Mixed* b, float* f) {
  *f = 5;
  *a = *b;
  *f = 6;
  return a->f;
}
NOINLINE float copy_bytes(float* f, const void* from) {
  float before = *f;
  std::memcpy(f, from, 4);
  return before * 100 + *f;
}
NOINLINE float clear_bytes(float* f) {
  float before = f[3];
  std::memset(f, 0, 16);
  return before * 100 + f[3];
}
NOINLINE float select(int n, float v) {
  Mixed a = { 1, 2 }, b = { 3, 4 }, c = { v, 6 };
  Mixed* s = n & 1 ? &a : &b;
  *s = c;
  float r;
  std::memcpy(&r, &b, sizeof r);
  return r;
}
NOINLINE int store_after_copy(int n, Shorts* to, short* other, const Shorts* from) {
  Shorts b = *from;
  short* r = n & 1 ? &b.a : other;
  std::memcpy(to, &b, sizeof b);
  *r = 52;
  return b.a;
}
NOINLINE Floats make(float f) {
  Floats r = { f, f + 1, f + 2 };
  return r;
}
NOINLINE float call_result(Floats* a, float* f) {
  float before = *f;
  *a = make(7);
  return before * 100 + *f;
}
NOINLINE float argument(Floats a, int n) {
  float other = 5;
  return *(n & 1 ? &a.c : &other);
}
NOINLINE Floats return_after_store(int n) {
  Floats a = { 1, 2, 3 };
  float other = 5;
  *(n & 1 ? &a.c : &other) = 8;
  return a;
}

int main() {
  Mixed a = { 1, 1 }, b = { 7, 3 };
  assert(assign(&a, &b, &a.f) == 107);
  assert(store_then_assign(&a, &b, &b.f) == 5 && b.f == 6);

  static Large c, d;
  c.f[0] = 1;
  d.f[0] = 2;
  assert(assign_large(&c, &d, &c.f[0]) == 102);

  char z[8];
  Pointer p = { z, 1 }, q = { z + 4, 2 };
  assert(assign_pointer(&p, &q, &p.p) == 4);

  float f[4] = { 1, 2, 3, 4 }, g = 9;
  assert(copy_bytes(f, &g) == 109);
  assert(clear_bytes(f) == 400);
  assert(select(0, 9) == 9 && select(1, 9) == 3);

  Shorts s = { 5, 6 }, t;
  short other;
  assert(store_after_copy(0, &t, &other, &s) == 5);
  assert(store_after_copy(1, &t, &other, &s) == 52 && t.a == 5);

  Floats h = { 1, 2, 3 };
  assert(argument(h, 0) == 5 && argument(h, 1) == 3);
  assert(call_result(&h, &h.c) == 309);
  assert(return_after_store(0).c == 3 && return_after_store(1).c == 8);
  return 0;
}
