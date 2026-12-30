/* pathcc -O3 -LNO:full_unroll=1 compiler-sched-clock.c && ./a.out; must exit with 0.
   The scheduler may move a store below a load that overwrites the stored register.  The load was
   then given a cycle below 0: "Put_Sched_Vector_Into_BB: incorrect clock calculation".  */
__attribute__((noinline)) long f(int *P, int *Q, int n, int m)
{
  int i, j, o, c = 2, e = 4, *w = n & 2 ? Q : P + 1, *z = m & 1 ? P : Q + 2;
  for (o = 0; o < 17; o++) {
    for (i = 1; i < 5; i++) { Q[i + 1] = Q[i + 4] + z[6]; e = P[8] + w[1]; e = c; }
    for (j = 3; j < 6; j++) { e = P[5] + z[5]; }
  }
  for (o = 0; o < 17; o++) {
    for (j = 1; j < 2; j++) { P[6] = e; z[2] = z[2]; e = P[1]; }
    for (j = 1; j < 4; j++) { P[2] = z[j + 3]; Q[1] = w[o + 2] + j; }
  }
  return e;
}

int main(void)
{
  static const long want[4] = { 881682, 483625, 487591, 805938 };
  int k, i;
  for (k = 0; k < 4; k++) {
    int A[64], B[64];
    long h;
    for (i = 0; i < 64; i++) { A[i] = i; B[i] = 90 - i; }
    h = f(A, k & 1 ? A + 2 : B, k, k >> 1);
    for (i = 0; i < 64; i++) h = (h * 31 + A[i] * 3 + B[i]) % 1000003;
    if (h != want[k]) return k + 1;
  }
  return 0;
}
