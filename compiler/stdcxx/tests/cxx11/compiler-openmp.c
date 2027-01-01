/* OpenMP: atomic updates of every size, a private variable that is set twice in
   a loop (crashed the compiler at -O3), and a loop in a master block of an
   inlined function (crashed it at -O3 -ipa).
   Not run by check.py: it needs libopenmp (PATH64_ENABLE_OPENMP).  Compile with
   pathcc -std=gnu99 -mp at -O0, -O2, -O3 and -O3 -ipa; the program
   returns 0. */
#include <stdio.h>
enum { N = 4000 };
#define ATOMIC(T, name) \
  static int name(void) { \
    T sum = 0, bits = 0; int i; \
    _Pragma("omp parallel for num_threads(4)") \
    for (i = 0; i < N; i++) { \
      _Pragma("omp atomic") \
      sum += 1; \
      _Pragma("omp atomic") \
      bits++; \
    } \
    if (sum == (T)N && bits == (T)N) return 0; \
    printf("%s\n", #T); return 1; \
  }
ATOMIC(signed char, test_schar) ATOMIC(unsigned char, test_uchar)
ATOMIC(short, test_short) ATOMIC(unsigned short, test_ushort)
ATOMIC(int, test_int) ATOMIC(unsigned, test_unsigned)
ATOMIC(long, test_long) ATOMIC(unsigned long, test_ulong)
ATOMIC(float, test_float) ATOMIC(double, test_double)

static int private_update(void) {
  int result[4] = {0}, k, wrong = 0;
#pragma omp parallel for num_threads(4)
  for (k = 0; k < 4; k++) {
    int t = 3 + k; long j;
    for (j = 1; j < 9; j++) { t += 1; t += j; }
    result[k] = t;
  }
#pragma omp parallel
  { int t = 3; long j; for (j = 1; j < 9; j++) { t += 1; t += j; } }
  for (k = 0; k < 4; k++) wrong |= result[k] != 47 + k;
  if (wrong) printf("private\n");
  return wrong;
}

static int from[N][12];
static double to[N][12];

static void master_loop(long n) {
#pragma omp parallel
  {
#pragma omp master
    {
      unsigned short t = 1000 + n; long j;
      for (j = 2; j < 4; j++) {
        to[2][j] = (from[2][7] << 2) & 1023;
        t += from[2][7] >> 1;
        to[2][j] += t;
        from[2][j] += from[2][j - 1];
      }
    }
  }
}

static int master(void) {
  int i, j;
  for (i = 0; i < N; i++) for (j = 0; j < 12; j++) from[i][j] = i * j;
  master_loop(5);
#pragma omp parallel num_threads(2)
  {
#pragma omp single
    master_loop(6);
  }
  if (from[2][2] == 8 && from[2][3] == 20 &&
      to[2][2] == 56 + 1013 && to[2][3] == 56 + 1020) return 0;
  printf("master\n");
  return 1;
}

int main(void) {
  return test_schar() | test_uchar() | test_short() | test_ushort() | test_int() |
         test_unsigned() | test_long() | test_ulong() | test_float() |
         test_double() | private_update() | master();
}
