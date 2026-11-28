#include <assert.h>
#include <sys/mman.h>
#include <unistd.h>
typedef unsigned __int128 U;
typedef __int128 I;
#define BIT(n) ((U)1 << (n))
struct Packed {
  unsigned left:3;
  U whole:128;
  unsigned right:5;
  unsigned char end;
} __attribute__((packed));
struct Parts {
  U small:7;
  I signed_small:9;
  I negative:65;
  U big:100;
  unsigned after:5;
};
static struct Packed data = {5, BIT(127)|BIT(64)|1, 21, 0xa5};
static struct Parts values = {127, -43, -(I)BIT(64) + 7, BIT(99)|0x1234, 25};
static union { U bits:100; unsigned char bytes[16]; } un = {(BIT(90)|31)};
static int calls;
static struct Packed *target(void) {
  ++calls;
  return &data;
}

static U next(void) {
  ++calls;
  return BIT(110) | BIT(64) | 7;
}

static void check_page_boundary(void) {
  struct Small {
    unsigned prefix:2;
    U value:5;
    unsigned tail:1;
  } __attribute__((packed));
  typedef struct {
    unsigned prefix:7;
    U value:128;
    unsigned tail:1;
  } __attribute__((packed)) Full;

  long size = sysconf(_SC_PAGESIZE);
  assert(size > 0);
  unsigned char *area = mmap(0, size * 2, PROT_READ | PROT_WRITE,
                             MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
  assert(area != MAP_FAILED);
  assert(mprotect(area + size, size, PROT_NONE) == 0);
  unsigned char *end = area + size;
  Full *large = (void *)(end - sizeof(*large));
  ((unsigned char *)large)[0] = 73;
  end[-1] = 128;
  large->value = BIT(127) | 1;
  assert(large->value == (BIT(127) | 1) && large->prefix == 73 && (end[-1] & 128));

  struct Small *small = (void *)(end - sizeof(*small));
  end[-1] = 129;
  small->value = 13;
  assert(small->value == 13 && end[-1] == (129 | 52));
  assert(munmap(area, size * 2) == 0);
}
int main(void) {
  assert(data.left == 5 && data.right == 21 && data.end == 0xa5);
  assert(data.whole == (BIT(127)|BIT(64)|1));
  assert(values.small == 127 && values.signed_small == -43);
  assert(values.negative == -(I)BIT(64) + 7 && values.big == (BIT(99)|0x1234));
  assert(values.after == 25 && un.bits == (BIT(90)|31));
  assert((target()->whole = next()) == (BIT(110)|BIT(64)|7));
  assert(calls == 2);
  assert((target()->whole ^= BIT(100)) == (BIT(110)|BIT(100)|BIT(64)|7));
  assert(calls == 3);
  assert(target()->whole++ == (BIT(110)|BIT(100)|BIT(64)|7));
  assert(calls == 4 && data.whole == (BIT(110)|BIT(100)|BIT(64)|8));
  assert(--target()->whole == (BIT(110)|BIT(100)|BIT(64)|7));
  assert(calls == 5 && data.left == 5 && data.right == 21 && data.end == 0xa5);
  assert(++values.small == 0 && values.small == 0);
  assert((values.small += 141) == 13 && values.small == 13);
  volatile I overflow = 0x1ff;
  assert((values.signed_small = overflow) == -1);
  assert(values.signed_small-- == -1 && values.signed_small == -2);
  assert((values.negative += 15) == -(I)BIT(64) + 22);
  assert((values.big *= 3) == (BIT(99)|0x369c));
  assert(values.after == 25);
  struct { int :4; struct Packed packed; } nested = { {3, next(), 11, 77} };
  assert(nested.packed.whole == (BIT(110)|BIT(64)|7));
  assert(nested.packed.left == 3 && nested.packed.right == 11 && nested.packed.end == 77);
  struct Parts zero = {1};
  assert(zero.small == 1 && !zero.signed_small && !zero.negative && !zero.big && !zero.after);
  check_page_boundary();
  return 0;
}
