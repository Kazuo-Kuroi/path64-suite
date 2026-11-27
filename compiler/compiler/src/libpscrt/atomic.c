/*
 * Path64 x86 atomic runtime.
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Path64 contributors
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "pscrt_atomic.h"
#include <stdint.h>
#include <stddef.h>

typedef uint8_t atomic_u8 __attribute__((__may_alias__));
typedef uint16_t atomic_u16 __attribute__((__may_alias__));
typedef uint32_t atomic_u32 __attribute__((__may_alias__));
typedef uint64_t atomic_u64 __attribute__((__may_alias__));

/* All accesses to a given non-native object use the same lock. */
static volatile unsigned int locks[64];

static uint64_t rmw_value(int op, uint64_t old, uint64_t operand) {
  switch (op) {
    case PSCRT_ATOMIC_ADD: return old + operand;
    case PSCRT_ATOMIC_SUB: return old - operand;
    case PSCRT_ATOMIC_AND: return old & operand;
    case PSCRT_ATOMIC_OR: return old | operand;
    case PSCRT_ATOMIC_XOR: return old ^ operand;
    default: return ~(old & operand);
  }
}

/* The native cases must share the same atomic accesses as inline code.
   Use a plain aligned load, including for objects in read-only storage. */
#define NATIVE_ACCESS(type)                                                   \
  do {                                                                        \
    volatile type *address = (volatile type *)object;                         \
    type desired = 0, old, wanted = 0, next;                                  \
    /* Only the low bytes belong to the value in a padded C11 object. */      \
    const type mask = (type)((type)~(type)0 >> (8 * (sizeof(type) - size)));  \
    if (input) __builtin_memcpy(&desired, input, size);                       \
    if (expected) __builtin_memcpy(&wanted, expected, size);                  \
    __sync_synchronize();                                                     \
    old = *address;                                                           \
    if (op != PSCRT_ATOMIC_LOAD) {                                            \
      type observed;                                                          \
      do {                                                                    \
        if (expected && (old & mask) != wanted) {                             \
          __builtin_memcpy(expected, &old, size);                             \
          return 0;                                                           \
        }                                                                     \
        next = op >= PSCRT_ATOMIC_ADD ? (type)rmw_value(op, old, desired)     \
                                      : desired;                              \
        observed = __sync_val_compare_and_swap(address, old, next);           \
        if (observed == old) break;                                           \
        old = observed;                                                       \
      } while (1);                                                            \
      if (return_new) old = next;                                             \
    }                                                                         \
    __sync_synchronize();                                                     \
    if (output) __builtin_memcpy(output, &old, size);                         \
    return 1;                                                                 \
  } while (0)

static int equal_bytes(const volatile unsigned char *object,
                       const unsigned char *expected, size_t size) {
  size_t i;
  for (i = 0; i < size; ++i)
    if (object[i] != expected[i]) return 0;
  return 1;
}

static void copy_bytes(volatile unsigned char *object, const unsigned char *input,
                       unsigned char *output, size_t size, size_t width) {
  size_t i;
  for (i = 0; i < size; ++i) {
    unsigned char old = output ? object[i] : 0;
    if (input) object[i] = input[i];
    if (output) output[i] = old;
  }
  if (input)
    for (; i < width; ++i) object[i] = 0;
}

/* width covers storage. size covers each payload, including its internal
   padding, if any. Any trailing storage padding is zeroed on writes. */
int __path64_atomic_access(size_t width, size_t size, volatile void *object,
                           const void *input, void *output, void *expected,
                           int op) {
  const int return_new = op & PSCRT_ATOMIC_RETURN_NEW;
  const int two_components = op & PSCRT_ATOMIC_TWO_COMPONENTS;
  const size_t stride = two_components ? width / 2 : width;
  volatile unsigned char *bytes = (volatile unsigned char *)object;
  const unsigned char *source = (const unsigned char *)input;
  unsigned char *result = (unsigned char *)output;
  unsigned char *compare = (unsigned char *)expected;
  volatile unsigned int *lock;
  size_t i;
  int matched = 1;

  op &= ~(PSCRT_ATOMIC_RETURN_NEW | PSCRT_ATOMIC_TWO_COMPONENTS);
  if (op == PSCRT_ATOMIC_INIT) {
    copy_bytes(bytes, source, 0, size, stride);
    if (two_components)
      copy_bytes(bytes + stride, source + stride, 0, size, stride);
    return 1;
  }

  if (!two_components && ((uintptr_t)object & (width - 1)) == 0) {
    switch (width) {
      case 1: NATIVE_ACCESS(atomic_u8);
      case 2: NATIVE_ACCESS(atomic_u16);
      case 4: NATIVE_ACCESS(atomic_u32);
#if UINTPTR_MAX > UINT32_MAX
      case 8: NATIVE_ACCESS(atomic_u64);
#endif
    }
  }

  lock = &locks[((uintptr_t)object >> 3) % (sizeof(locks) / sizeof(locks[0]))];
  while (__sync_lock_test_and_set(lock, 1)) {
    while (*lock) __asm__ __volatile__("pause");
  }
  if (compare) {
    matched = equal_bytes(bytes, compare, size) &&
              (!two_components || equal_bytes(bytes + stride, compare + stride, size));
    if (!matched) {
      source = 0;
      result = compare;
    }
  }
  if (op >= PSCRT_ATOMIC_ADD) {
    /* Propagate carry across the little-endian object representation. */
    unsigned int carry = 0;
    for (i = 0; i < size; ++i) {
      const unsigned int old = bytes[i];
      const unsigned int operand = source[i];
      unsigned int next;
      if (op == PSCRT_ATOMIC_ADD) {
        next = old + operand + carry;
        carry = next >> 8;
      } else if (op == PSCRT_ATOMIC_SUB) {
        next = old - operand - carry;
        carry = old < operand + carry;
      } else {
        next = (unsigned int)rmw_value(op, old, operand);
      }
      bytes[i] = (unsigned char)next;
      if (result) result[i] = return_new ? (unsigned char)next : (unsigned char)old;
    }
  } else {
    copy_bytes(bytes, source, result, size, stride);
    if (two_components)
      copy_bytes(bytes + stride, source ? source + stride : 0,
                 result ? result + stride : 0, size, stride);
  }
  __sync_lock_release(lock);
  __sync_synchronize();
  return matched;
}
