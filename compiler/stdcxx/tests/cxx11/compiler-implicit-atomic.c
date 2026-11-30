#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
struct Tiny { unsigned char a[3]; };
static _Atomic(struct Tiny) tiny;
static volatile _Atomic(unsigned short) counter;
static _Atomic(float) fp;
static _Atomic(unsigned char) ready;
static unsigned payload;
static atomic_int explicit_ready;
enum { explicit_handoffs = 10000 };
static _Atomic(_Bool) flag;
static unsigned int calls;
#ifdef __SIZEOF_INT128__
typedef unsigned __int128 U128;
static _Atomic(U128) wide;
static struct {
  char tag;
  U128 coordinate;
  U128 bounds[2];
} record = {'x', (U128)3 << 96, {(U128)2 << 100, (U128)3 << 124}};
#endif
static struct __attribute__((aligned(64), packed)) {
  char pad[63];
  _Atomic(unsigned long long) split;
  char tail;
} packed;
static unsigned increment(void) { ++calls; return 3; }
static void *worker(void *p) {
  for (int i = 0; i < 1000; ++i) {
    counter++;
    packed.split += 2;
    fp += .25f;
  }
  return p;
}
static void *publish(void *arg) {
  for (unsigned i = 1; i <= 2000; ++i) {
    while (ready) {}
    payload = i;
    ready = 1;
  }
  return arg;
}

static void *publish_explicit(void *arg) {
  for (unsigned i = 1; i <= explicit_handoffs; ++i) {
    while (atomic_load_explicit(&explicit_ready, memory_order_acquire)) {}
    payload = i;
    atomic_store_explicit(&explicit_ready, 1, memory_order_release);
  }
  return arg;
}

int main(void) {
  struct Tiny v = {{3, 4, 5}};
  tiny = v;
  struct Tiny local_input = v;
  _Atomic(struct Tiny) local = local_input;
  struct Tiny got = local;
  assert(got.a[0] == 3 && got.a[2] == 5);
  got = tiny;
  assert(got.a[0] == 3 && got.a[2] == 5);
  packed.tail = 'x';
  packed.split = increment();
  assert(packed.split == 3);
  packed.split *= increment();
  assert(packed.split == 9);
  assert(calls == 2);
  packed.split <<= 2;
  assert(packed.split == 36);
  assert(packed.split++ == 36);
  --packed.split;
  assert(packed.split == 36);
  assert(packed.tail == 'x');
  flag = 1;
  assert(flag++ == 1 && flag);
  assert(--flag == 0 && !flag);
  flag += 2;
  assert(flag);
  assert(fp++ == 0.0f && fp == 1.0f);
  assert(--fp == 0.0f);
#ifdef __SIZEOF_INT128__
  U128 boundary = (U128)1 << 64;
  assert(record.tag == 'x' && record.coordinate == (U128)3 << 96);
  record.coordinate += record.bounds[0];
  assert(record.coordinate == ((U128)3 << 96) + ((U128)2 << 100));
  assert(record.bounds[1] == (U128)3 << 124);
  wide = boundary - 1;
  assert(__c11_atomic_fetch_add(&wide, 2, __ATOMIC_ACQ_REL) == boundary - 1);
  U128 expected = 0;
  assert(!__c11_atomic_compare_exchange_strong(&wide, &expected, 7,
                                               __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));
  assert(expected == boundary + 1);
  assert(__c11_atomic_compare_exchange_strong(&wide, &expected, boundary + 2,
                                              __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));
  wide++;
  wide *= 3;
  assert(wide == boundary * 3 + 9);
  U128 ordinary = boundary + 4;
  assert(__atomic_exchange_n(&ordinary, boundary + 9, __ATOMIC_SEQ_CST) == boundary + 4);
  assert(__atomic_add_fetch(&ordinary, boundary, __ATOMIC_RELAXED) == boundary * 2 + 9);
#endif

  pthread_t ts[4];
  for (int i = 0; i < 4; ++i) assert(pthread_create(&ts[i], 0, worker, 0) == 0);
  for (int i = 0; i < 4; ++i) assert(pthread_join(ts[i], 0) == 0);
  assert(counter == 4000 && packed.split == 8036 && fp == 1000.0f);

  pthread_t writer;
  assert(pthread_create(&writer, 0, publish, 0) == 0);
  for (unsigned i = 1; i <= 2000; ++i) {
    while (!ready) {}
    assert(payload == i);
    ready = 0;
  }
  assert(pthread_join(writer, 0) == 0);

  assert(pthread_create(&writer, 0, publish_explicit, 0) == 0);
  for (unsigned i = 1; i <= explicit_handoffs; ++i) {
    while (!atomic_load_explicit(&explicit_ready, memory_order_acquire)) {}
    assert(payload == i);
    atomic_store_explicit(&explicit_ready, 0, memory_order_release);
  }
  assert(pthread_join(writer, 0) == 0);
  return 0;
}
