// Wrong code in the x86 code generator:
// - A 4-byte register that holds a 64-bit value between the two halves of
//   "r = x; r >>= 32" was copied or reloaded as 4 bytes when spilled.
// - The definition of an address was deleted while a store still used it, when
//   a floating-point constant is stored there and read back as an integer.
// - A struct argument lost its second half if only an array that starts in the
//   first 8 bytes extends into the second.

#include <cassert>
#include <cstring>

#define NOINLINE __attribute__((noinline))

struct Block20 { int f0; int f1; int f2; unsigned char f3; char z[3]; };
struct Block40 { long f0; int f1; int f2; float f3; int f4; char z[16]; };

NOINLINE unsigned long hash(const void* p, int n) {
  const unsigned char* b = static_cast<const unsigned char*>(p);
  unsigned long h = 7;
  for (int i = 0; i < n; ++i)
    h = h * 31 + b[i];
  return h;
}

// Reduced from random tests that need this many live values.
NOINLINE unsigned long spill1(unsigned char*p,unsigned char*q,int n){Block20 a,b,c; unsigned char m[64],w[64]; unsigned long h=0; int i;
std::memcpy(m,p,64);
std::memcpy(w,q,64);
std::memset(&a,1,sizeof a);
std::memcpy(&b,p,sizeof b);
std::memcpy(&c,q,sizeof c);
std::memcpy(&a,p+5,sizeof(Block20));
{Block20 t[2]; t[n&1]=a; t[!(n&1)]=a; a=t[1]; }
std::memcpy(&c,m+8,sizeof(Block20));
{Block20 t[2]; t[n&1]=c; t[!(n&1)]=b; b=t[1]; }
{Block20 t[2]; t[n&1]=c; t[!(n&1)]=c; c=t[1]; }
{Block20 t[2]; t[n&1]=b; t[!(n&1)]=a; b=t[0]; }
{Block20 t[2]; t[n&1]=c; t[!(n&1)]=b; b=t[1]; }
c=a;

h=h*31+hash(&a,(int)sizeof(Block20));
h=h*31+hash(&b,(int)sizeof(Block20));
h=h*31+hash(&c,(int)sizeof(Block20));
h=h*31+hash(m,64);
h=h*31+hash(w,64);
return h*31+hash(p,64)+hash(q,64);
}

NOINLINE unsigned long spill2(unsigned char*p,unsigned char*q,int n){Block40 a,b,c; unsigned char m[64],w[64]; unsigned long h=0; int i;
std::memcpy(m,p,64);
std::memcpy(w,q,64);
std::memset(&a,1,sizeof a);
std::memcpy(&b,p,sizeof b);
std::memcpy(&c,q,sizeof c);
for(i=0; i<2; i++){{Block40 t[2]; t[n&1]=c; t[!(n&1)]=c; c=t[0]; }{Block40 t=b; b=c; c=t; }}
h=h*31+hash(&b,(int)sizeof(Block40));
h=h*31+hash(m,64);
return h*31+hash(p,64)+hash(q,64);
}

struct Number { double value; int other; };
NOINLINE double constant_through_pointer(int n, Number* p, Number* q) {
  double* r = n & 1 ? &q->value : &p->value;
  *r = 8;
  double t;
  std::memcpy(&t, r, sizeof t);
  return t * 3 + p->value;
}

struct Crossing { float f0; short f1; char f2; char f3[5]; };
struct Nested { short a; struct { char c[3]; } b[3]; };
struct Floats { float a; float b[2]; };
NOINLINE int crossing(Crossing x, int n, Nested y, Floats z) {
  return x.f3[4] * 1000 + y.b[2].c[1] * 100 + int(z.b[1]) * 10 + n;
}

int main() {
  static unsigned char p[256], q[256];
  unsigned long h1 = 0, h2 = 0;
  for (int n = 0; n < 8; ++n) {
    for (int k = 0; k < 2; ++k) {
      for (int i = 0; i < 64; ++i) {
        p[i] = i * 7 + n;
        q[i] = i * 11 + 3 * n;
      }
      if (k == 0)
        h1 = h1 * 31 + spill1(p, q, n);
      else
        h2 = h2 * 31 + spill2(p, q, n);
    }
  }
  assert(h1 == 17700893135756215168ul);
  assert(h2 == 7939631331039266560ul);

  Number a = { 1, 0 }, b = { 2, 0 };
  assert(constant_through_pointer(0, &a, &b) == 32 && a.value == 8 && b.value == 2);
  a.value = 1;
  assert(constant_through_pointer(1, &a, &b) == 25 && a.value == 1 && b.value == 8);

  Crossing x = { 1, 2, 3, { 4, 5, 6, 7, 8 } };
  Nested y = { 1, { { { 1, 2, 3 } }, { { 4, 5, 6 } }, { { 7, 9, 8 } } } };
  Floats z = { 1, { 2, 6 } };
  assert(crossing(x, 5, y, z) == 8965);
  return 0;
}
