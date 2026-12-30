/* "r = x >> 56" gives r a 4-byte register that first holds all 8 bytes of x.
   When it was live in several basic blocks and spilled in between, it was
   copied as 4 bytes (see also compiler-wide-copy.pass.cpp).
   Not run by check.py, which compiles C++. Compile with pathcc -O2 and -O3,
   with and without -fpsclang, and with -CG:min_spill_loc_size=1; the program
   returns 0. Reduced from a random test that needs this many live values. */
#include <string.h>
typedef unsigned char B;
typedef unsigned long L;
#define N __attribute__((noinline))
static B* keep;
N L hash(const void* p, int n) {
  const B* b = p; L h = 7; int i;
  for (i = 0; i < n; i++) h = h * 31 + b[i];
  return h;
}
struct T { double f0; char* f1; long f2; char z[16]; };
N L f(B* p, B* q, int n) {
  struct T a, b, c; B m[64], w[64]; L h = 0;
  memcpy(m, p, 64); memcpy(w, q, 64);
  memset(&a, 1, sizeof a); memcpy(&b, p, sizeof b); memcpy(&c, q, sizeof c);
  { struct T t[2]; t[n & 1] = c; t[!(n & 1)] = c; b = t[1]; }
  if (n & 1) {
    { struct T t = c; b = b; a = t; }
    h = h * 31 + hash(&c, (int)sizeof(struct T));
  } else {
    struct T t[2]; t[n & 1] = b; t[!(n & 1)] = c; a = t[0];
  }
  memcpy(m + 13, w + 9, 2);
  keep = 0;
  h = h * 31 + hash(&a, (int)sizeof(struct T));
  h = h * 31 + hash(&b, (int)sizeof(struct T));
  h = h * 31 + hash(&c, (int)sizeof(struct T));
  h = h * 31 + hash(m, 64);
  h = h * 31 + hash(w, 64);
  return h * 31 + hash(p, 64) + hash(q, 64);
}
int main(void) {
  B p[64], q[64]; int n, i; L h = 0;
  for (n = 0; n < 8; n++) {
    for (i = 0; i < 64; i++) p[i] = i * 7 + n, q[i] = i * 11 + 3 * n;
    h = h * 31 + f(p, q, n);
  }
  return h != 0x91d9e97172b4fc8cul;
}
