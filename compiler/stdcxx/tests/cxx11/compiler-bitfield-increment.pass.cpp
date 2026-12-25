// ++ and -- on a bit-field change only that bit-field, not the rest of the
// word that it is in. Also checks va_arg used twice in one expression.

#include <cassert>
#include <cstdarg>

#define NOINLINE __attribute__((noinline))

struct Signed { int a : 5; int b : 20; };
struct Unsigned { unsigned a : 3; unsigned b : 29; };
struct Long { long a : 5; long b : 20; unsigned long c : 30; };
struct Wide { long long a : 24; long long b : 40; };
struct Bytes { signed char a : 3; unsigned char b : 5; char c; };

template <class T> NOINLINE void increment(T* p) { p->a++; ++p->a; }
template <class T> NOINLINE void decrement(T* p) { p->a--; --p->a; }
template <class T> NOINLINE int values(T* p) {
  int r = p->a++;
  r = r * 100 + ++p->a;
  r = r * 100 + p->a--;
  return r * 100 + --p->a;
}

template <class T> void check() {
  T x = T();
  x.a = 1;
  x.b = 13;
  increment(&x);
  assert(x.a == 3 && x.b == 13);
  decrement(&x);
  assert(x.a == 1 && x.b == 13);
  x.a = 0;
  assert(values(&x) == 20200 && x.a == 0 && x.b == 13);
  x.b++;
  --x.a;
  x.a++;
  assert(x.a == 0 && x.b == 14);
}

NOINLINE int two_arguments(int n, ...) {
  va_list ap;
  va_start(ap, n);
  int r = va_arg(ap, int) + va_arg(ap, int) * n;
  va_end(ap);
  return r;
}

int main() {
  check<Signed>();
  check<Unsigned>();
  check<Long>();
  check<Wide>();
  check<Bytes>();

  Unsigned wrap = { 7, 5 };
  wrap.a++;
  assert(wrap.a == 0 && wrap.b == 5);
  int r = two_arguments(1, 3, 4);
  assert(r == 7);
  return 0;
}
