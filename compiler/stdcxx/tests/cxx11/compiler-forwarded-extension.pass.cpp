// A 32-bit variable that is read as 64 bits right after it was set.  At -O3 the
// loop optimizer replaced the load by the stored expression and extended that by
// its own signedness instead of the variable's.
#include <cassert>

#define NI __attribute__((noinline))
typedef unsigned U;
typedef long long L;
typedef unsigned long long UL;

NI void arrays(L *__restrict a, int *__restrict b, int n) {
  for (int i = 0; i < n; i++) { b[i] = (b[i + 1] - a[i]) - b[i + 3]; a[i] = b[i] - a[i + 1]; }
}
NI void from_unsigned(L *__restrict a, int *__restrict b, U *__restrict c, int n) {
  for (int i = 0; i < n; i++) { b[i] = c[i] + 7u; a[i] = b[i]; }
}
NI void from_signed(UL *__restrict a, U *__restrict b, int *__restrict c, int n) {
  for (int i = 0; i < n; i++) { b[i] = c[i] - 7; a[i] = b[i]; }
}
NI L scalar(U *c, int n) {
  L s = 0;
  for (int i = 0; i < n; i++) { int t = c[i] - 5u; s += (L)t * 3; }
  return s;
}
NI UL scalar_unsigned(int *c, int n) {
  UL s = 0;
  for (int i = 0; i < n; i++) { U t = c[i] - 5; s += (UL)t * 3; }
  return s;
}

int main() {
  enum { n = 20 };
  L a[n + 4], ra[n + 4];
  int b[n + 4], rb[n + 4], c[n];
  UL ua[n];
  U u[n];
  for (int i = 0; i < n + 4; i++) { ra[i] = a[i] = (i * 4 + 28) % 61; rb[i] = b[i] = (i * 3 + 39) % 100; }
  for (int i = 0; i < n; i++) c[i] = i - 12;

  arrays(a, b, n);
  for (volatile int i = 0; i < n; i++) {
    rb[i] = rb[i + 1] - (int)ra[i] - rb[i + 3];
    ra[i] = rb[i] - ra[i + 1];
    assert(a[i] == ra[i] && b[i] == rb[i]);
  }

  from_unsigned(a, b, (U *)c, n);
  for (volatile int i = 0; i < n; i++) assert(b[i] == i - 5 && a[i] == i - 5);
  from_signed(ua, u, c, n);
  for (volatile int i = 0; i < n; i++) assert(u[i] == (U)(i - 19) && ua[i] == (U)(i - 19));

  L s = 0;
  UL us = 0;
  for (volatile int i = 0; i < n; i++) { s += (i - 17) * 3; us += (UL)(U)(i - 17) * 3; }
  assert(scalar((U *)c, n) == s && scalar_unsigned(c, n) == us);
  return 0;
}
