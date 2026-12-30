/* With -m32 an 8-byte access is two 4-byte ones.  The loop optimizer of the code generator took them
   for the same location and used the upper half of w[1] as the lower one in the next iteration.
   Not run by check.py, which does not use -m32.  Compile with pathcc -m32 -O2 and -O3, with and
   without -fpsclang; the program returns 0.  */
extern void *memcpy(void *, const void *, __SIZE_TYPE__);
typedef unsigned U;
typedef unsigned long long Z;
#define A(T, p) (*(T *)(p))
__attribute__((noinline)) U f(unsigned char *p, int k, int n)
{
  unsigned char w[16];
  U h = 1;
  int i;
  memcpy(w, p, 16);
  for (i = 0; i < n; i++) { A(U, w + 12) += 4; A(Z, w + 8) += 8; }
  if (k & 2) h = 5;
  for (i = 0; i < 16; i++) h = h * 33 + w[i];
  return h;
}

int main(void)
{
  static const U want[4] = { 2680529321u, 30833205u, 2941180613u, 291484497u };
  unsigned char b[16];
  int i, k;
  for (i = 0; i < 16; i++) b[i] = i * 37 + 5;
  for (k = 0; k < 4; k++)
    if (f(b, k, k) != want[k]) return k + 1;
  return 0;
}
