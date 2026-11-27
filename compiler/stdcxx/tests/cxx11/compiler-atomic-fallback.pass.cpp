// Exercise psclang's runtime ABI alongside its inline atomic lowering.
#if defined(__PATHCC__) && defined(__clang__) && defined(__x86_64__)

#include <assert.h>
#include <stddef.h>
#include <pthread.h>

typedef struct { unsigned char x[3]; } three;
typedef struct { unsigned long long a, b, c; } wide;
static _Atomic(three) promoted[2] = {three{{7, 8, 9}}, three{{10, 11, 12}}};
static wide shared;
static unsigned long long aligned_counter;
static unsigned char __attribute__((aligned(64))) bytes[128];
static unsigned long long *unaligned;
static unsigned order_calls;

static int next_order() {
  ++order_calls;
  return __ATOMIC_SEQ_CST;
}

static __attribute__((noinline)) void add_through_pointer(unsigned long long *p) {
  __atomic_fetch_add(p, 1, __ATOMIC_RELAXED);
}

static void *increment(void *unused) {
  for (unsigned int i = 0; i < 3000; ++i) {
    wide old, next;
    __atomic_load(&shared, &old, __ATOMIC_RELAXED);
    do {
      assert(old.b == 2 * old.a && old.c == 3 * old.a);
      next = wide{old.a + 1, old.b + 2, old.c + 3};
    } while (!__atomic_compare_exchange(&shared, &old, &next, 1,
                                         __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));
    add_through_pointer(unaligned);
    add_through_pointer(&aligned_counter);
    __atomic_fetch_add(&aligned_counter, 1, __ATOMIC_RELAXED);
  }
  return unused;
}

static __attribute__((noinline)) unsigned long long read64(const unsigned long long *p) {
  return __atomic_load_n(p, __ATOMIC_ACQUIRE);
}

static void check_packed_and_extended_float() {
  struct __attribute__((packed)) Packed {
    char left;
    _Atomic(unsigned) value;
    char right;
  } packed;
  packed.left = 'x';
  packed.right = 'y';
  __c11_atomic_init(&packed.value, 5);
  assert(__c11_atomic_fetch_add(&packed.value, 3, __ATOMIC_RELAXED) == 5);
  assert(__c11_atomic_load(&packed.value, __ATOMIC_ACQUIRE) == 8);
  assert(packed.left == 'x' && packed.right == 'y');

  _Atomic(long double) extended;
  __c11_atomic_init(&extended, 1.25L);
  assert(__c11_atomic_exchange(&extended, 1.125L, next_order()) == 1.25L);
  long double expected = 1.125L;
  assert(__c11_atomic_compare_exchange_strong(&extended, &expected, 2.0L,
                                               next_order(), __ATOMIC_RELAXED));
  assert(__c11_atomic_load(&extended, __ATOMIC_RELAXED) == 2.0L);
  assert(order_calls == 2);

  typedef long double _Complex ExtendedComplex;
  _Atomic(ExtendedComplex) complex;
  ExtendedComplex initial, replacement;
  __real__ initial = 1.25L;
  __imag__ initial = 2.75L;
  __real__ replacement = 3.0L;
  __imag__ replacement = 4.5L;
  __c11_atomic_init(&complex, initial);
  assert(__c11_atomic_exchange(&complex, replacement, __ATOMIC_RELAXED) == initial);
  assert(__c11_atomic_compare_exchange_strong(&complex, &replacement, initial,
                                               __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));
  assert(__c11_atomic_load(&complex, __ATOMIC_RELAXED) == initial);
}

int main() {
  three a = {{1, 2, 3}}, b = {{4, 5, 6}}, v;
  three object = a;
  __atomic_load(&object, &v, __ATOMIC_RELAXED);
  assert(v.x[0] == 1 && v.x[2] == 3);
  __atomic_store(&object, &b, __ATOMIC_RELEASE);
  __atomic_exchange(&object, &a, &v, __ATOMIC_ACQ_REL);
  assert(v.x[0] == 4 && v.x[2] == 6);
  assert(!__atomic_compare_exchange(&object, &v, &b, 0, __ATOMIC_SEQ_CST, __ATOMIC_ACQUIRE));
  assert(v.x[0] == 1 && v.x[2] == 3);
  assert(__atomic_compare_exchange(&object, &v, &b, 1, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));

  static_assert(sizeof(promoted[0]) == 4, "ABI-promoted atomic storage");
  v = __c11_atomic_load(&promoted[0], __ATOMIC_RELAXED);
  assert(v.x[0] == 7 && v.x[2] == 9);
  v = __c11_atomic_load(&promoted[1], __ATOMIC_RELAXED);
  assert(v.x[0] == 10 && v.x[2] == 12);
  __c11_atomic_init(&promoted[0], a);
  __c11_atomic_init(&promoted[1], b);
  v = __c11_atomic_exchange(&promoted[1], a, __ATOMIC_RELAXED);
  assert(v.x[0] == 4 && v.x[2] == 6);
  v = __c11_atomic_load(&promoted[0], __ATOMIC_ACQUIRE);
  assert(v.x[0] == 1 && v.x[2] == 3);
  assert(__c11_atomic_compare_exchange_strong(&promoted[0], &v, b,
                                               __ATOMIC_SEQ_CST, __ATOMIC_ACQUIRE));
  v = __c11_atomic_load(&promoted[0], __ATOMIC_ACQUIRE);
  assert(v.x[0] == 4 && v.x[2] == 6);
  v = __c11_atomic_load(&promoted[1], __ATOMIC_ACQUIRE);
  assert(v.x[0] == 1 && v.x[2] == 3);

  _Atomic(float) fp;
  float expected = 0.0f;
  __c11_atomic_init(&fp, -0.0f);
  assert(!__c11_atomic_compare_exchange_strong(&fp, &expected, 3.0f,
                                               __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));
  assert(__builtin_signbit(expected));
  assert(__c11_atomic_compare_exchange_weak(&fp, &expected, 3.0f,
                                            __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));
  assert(__c11_atomic_exchange(&fp, 4.0f, __ATOMIC_SEQ_CST) == 3.0f);
  __c11_atomic_store(&fp, 5.0f, __ATOMIC_RELEASE);
  assert(__c11_atomic_load(&fp, __ATOMIC_ACQUIRE) == 5.0f);

  static const unsigned long long read_only = 8675309;
  assert(read64(&read_only) == 8675309);
  unaligned = reinterpret_cast<unsigned long long *>(bytes + 63);
  bytes[62] = 19;
  bytes[71] = 47;
  assert(!__atomic_is_lock_free(sizeof(*unaligned), unaligned));
  __atomic_store_n(unaligned, 0xff, __ATOMIC_SEQ_CST);
  assert(__atomic_fetch_add(unaligned, 1, __ATOMIC_SEQ_CST) == 0xff);
  assert(__atomic_sub_fetch(unaligned, 1, __ATOMIC_SEQ_CST) == 0xff);
  assert(__atomic_or_fetch(unaligned, 0x100, __ATOMIC_RELAXED) == 0x1ff);
  assert(__atomic_and_fetch(unaligned, 0x10f, __ATOMIC_RELAXED) == 0x10f);
  assert(__atomic_xor_fetch(unaligned, 0x100, __ATOMIC_RELAXED) == 0xf);
  assert(__atomic_nand_fetch(unaligned, 0x3, __ATOMIC_RELAXED) == ~3ULL);
  assert(__atomic_exchange_n(unaligned, 0, __ATOMIC_SEQ_CST) == ~3ULL);
  assert(bytes[62] == 19 && bytes[71] == 47);

  check_packed_and_extended_float();

  pthread_t workers[4];
  for (unsigned i = 0; i < 4; ++i) assert(pthread_create(&workers[i], 0, increment, 0) == 0);
  for (unsigned i = 0; i < 4; ++i) assert(pthread_join(workers[i], 0) == 0);
  assert(shared.a == 12000 && shared.b == 24000 && shared.c == 36000);
  assert(read64(unaligned) == 12000);
  assert(read64(&aligned_counter) == 24000);
}

#else
int main() {}
#endif
