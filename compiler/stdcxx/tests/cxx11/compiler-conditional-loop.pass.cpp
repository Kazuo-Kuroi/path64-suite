// Loops with conditions, which -O3 turns into selects and vectorizes.
//  - A conditional store must not become an unconditional one.
//  - Comparisons with NaN are false, and -0.0 is not replaced by 0.0.
//  - Descending loops, and small integers that the store truncates.

#include <cassert>
#include <cmath>
#include <limits>

#define NI __attribute__((noinline))

static const int N = 37;
int a[N + 3], b[N + 3];
unsigned char uc[N + 3];
float f[N + 3], g[N + 3];
double d[N + 3], e[N + 3];

// In read-only memory: storing anything crashes.
extern const int ro[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
extern const float rof[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };

NI void store_one(int *p) { if (*p < 0) *p = 0; }
NI void store_if(int *p, int n) { for (int i = 0; i < n; i++) if (p[i] < 0) p[i] = 0; }
NI void store_iff(float *p, int n) { for (int i = 0; i < n; i++) if (p[i] < 0) p[i] = 0; }

NI int sum_if(int n) { int s = 0; for (int i = 0; i < n; i++) if (a[i] > 3) s += b[i]; return s; }
NI int max_if(int n) { int m = -100; for (int i = 0; i < n; i++) if (a[i] > m) m = a[i]; return m; }
NI void clamp(int n) { for (int i = 0; i < n; i++) { int v = a[i]; if (v > 5) v = 5; b[i] = v; } }
NI void clampf(int n, float k) { for (int i = 0; i < n; i++) { float v = f[i]; if (v > k) v = k; g[i] = v; } }
NI void not_ge(int n) { for (int i = 0; i < n; i++) { double v = d[i]; if (!(v >= 1.0)) v = -0.0; e[i] = v; } }
NI void minus(int n) { for (int i = 0; i < n; i++) e[i] = (-d[i]) - e[i]; }
NI void down(int n) { for (int i = n - 1; i >= 0; i--) a[i] = a[i] != 0 ? 7 : a[i]; }
NI int down2(int n) {
  int c = 0;
  for (int i = n - 1; i >= 0; i--) { double v = d[i]; c++; d[i] = (v + v) * e[i]; }
  return c;
}
NI void bytes(int n, unsigned char k, int *__restrict p, unsigned char *q) {
  for (int i = 0; i < n; i++) { unsigned char v = -q[i]; if (k >= v) v = 100; p[i] = v; }
}
NI void narrow(int n, long *__restrict p, long *q) {
  for (int i = 0; i < n; i++) { int v = q[i] * 3; p[i] = v; }
}
NI int bytes2(int *q) { signed char v = *q + 100; unsigned char w = v; return w * 3 + v; }
// Negative byte and 16-bit constants in every element of a vector.
NI unsigned char sub_byte(int n) { unsigned char s = 1; for (int i = 0; i < n; i++) s -= 255; return s; }
NI short sub_short(int n) { short s = 1; for (int i = 0; i < n; i++) s -= 1000; return s; }
NI void add_bytes(int n) { for (int i = 0; i < n; i++) uc[i] += -3; }
NI float fmax2(float x, float y) { return x > y ? x : y; }
NI double dabs(double x) { return x >= 0 ? x : -x; }

int main()
{
  const float nan = std::numeric_limits<float>::quiet_NaN();
  int i;

  store_one(const_cast<int *>(ro));
  store_if(const_cast<int *>(ro), 8);
  store_iff(const_cast<float *>(rof), 8);

  int sum = 0;
  for (i = 0; i < N; i++) { a[i] = (i * 5) % 11 - 2; b[i] = i; if (a[i] > 3) sum += i; }
  assert(sum_if(N) == sum);
  assert(max_if(N) == 8);
  assert(max_if(0) == -100);
  clamp(N);
  for (i = 0; i < N; i++) assert(b[i] == (a[i] > 5 ? 5 : a[i]));
  down(N);
  for (i = 0; i < N; i++) assert(a[i] == ((i * 5) % 11 == 2 ? 0 : 7));

  for (i = 0; i < N; i++) f[i] = i % 5 ? i : nan;
  clampf(N, 9);
  for (i = 0; i < N; i++) assert(i % 5 ? g[i] == (i > 9 ? 9 : i) : g[i] != g[i]);

  for (i = 0; i < N; i++) d[i] = i % 4;
  not_ge(N);
  for (i = 0; i < N; i++) assert(e[i] == i % 4 && (i % 4 || std::signbit(e[i])));
  for (i = 0; i < N; i++) { d[i] = i % 3 - 1; e[i] = 1 - i % 3; }
  minus(N);
  for (i = 0; i < N; i++) {
    assert(e[i] == 0);
    if (i % 3 == 1) assert(std::signbit(e[i])); else assert(!std::signbit(e[i]));
  }
  for (i = 0; i < N; i++) { d[i] = i; e[i] = i + 1; }
  assert(down2(N) == N);
  for (i = 0; i < N; i++) assert(d[i] == 2.0 * i * (i + 1));

  for (i = 0; i < N; i++) uc[i] = i * 7;
  bytes(N, 200, a, uc);
  for (i = 0; i < N; i++) { int v = (256 - i * 7 % 256) % 256; assert(a[i] == (v <= 200 ? 100 : v)); }
  static long p[N], q[N];
  for (i = 0; i < N; i++) q[i] = i * 0x12345678L;
  narrow(N, p, q);
  for (i = 0; i < N; i++) assert(p[i] == (int)(unsigned)(unsigned long)(q[i] * 3));
  i = 100;
  assert(bytes2(&i) == 200 * 3 - 56);

  assert(sub_byte(N) == 1 + N);
  assert(sub_short(N) == (short)(1 - 1000 * N));
  for (i = 0; i < N; i++) uc[i] = i;
  add_bytes(N);
  for (i = 0; i < N; i++) assert(uc[i] == (unsigned char)(i - 3));

  assert(fmax2(nan, 1) == 1);
  assert(fmax2(1, nan) != fmax2(1, nan));
  assert(std::signbit(fmax2(0.0f, -0.0f)));
  assert(std::signbit(dabs(-0.0)));
  return 0;
}
