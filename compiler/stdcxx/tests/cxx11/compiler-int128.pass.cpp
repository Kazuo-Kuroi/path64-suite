#include <cassert>
#include <limits>
#include <stdarg.h>

#if defined(__SIZEOF_INT128__) && defined(__x86_64__)
typedef unsigned __int128 U128;
typedef __int128 I128;

static constexpr U128 bit64 = U128(1) << 64;
static constexpr U128 high_bits = (U128(0x9111111122222222ULL) << 64) |
                                  0xddddddddeeeeeeeeULL;
static volatile U128 input = high_bits;

static __attribute__((noinline)) U128 sum(U128 a, U128 b) { return a + b; }
static __attribute__((noinline)) U128 product(U128 a, U128 b) { return a * b; }
static __attribute__((noinline)) I128 quotient(I128 a, I128 b) { return a / b; }
static __attribute__((noinline)) I128 remainder(I128 a, I128 b) { return a % b; }
static __attribute__((noinline)) U128 divide(U128 a, U128 b) { return a / b; }
static __attribute__((noinline)) U128 shift(U128 a, int n) { return a << n; }
static __attribute__((noinline)) I128 right(I128 a, int n) { return a >> n; }
static __attribute__((noinline)) double narrow(U128 a) { return a; }
static __attribute__((noinline)) U128 widen(double a) { return a; }

static __attribute__((noinline)) U128 stack(int a, int b, int c, int d, int e,
                                           U128 x, int f, int g) {
    return x + a + b + c + d + e + f + g;
}

static __attribute__((noinline)) U128 varargs(int a, int b, int c, int d, int e, ...) {
    va_list list;
    va_start(list, e);
    int f = va_arg(list, int);
    int g = va_arg(list, int);
    U128 x = va_arg(list, U128);
    va_end(list);
    return x + a + b + c + d + e + f + g;
}

static int classify(U128 x) {
    switch (x) {
    case 1: return 1;
    case bit64 + 1: return 2;
    case high_bits: return 3;
    default: return 0;
    }
}

int main() {
    static_assert(sizeof(U128) == 16 && alignof(U128) == 16, "SysV layout");
    U128 x = input;
    assert((unsigned long long)(x >> 64) == 0x9111111122222222ULL);
    assert((unsigned long long)x == 0xddddddddeeeeeeeeULL);
    assert(sum(bit64 - 1, 2) == bit64 + 1);
    assert(product(bit64 + 1, bit64 + 1) == (2 * bit64 + 1));
    assert(quotient(-(I128(bit64) * 9), 9) == -I128(bit64));
    assert(remainder(-(I128(bit64) * 9) - 7, 9) == -7);
    assert(divide(x, bit64) == 0x9111111122222222ULL);
    assert(shift(1, 95) == (U128(1) << 95));
    assert(right(-I128(bit64), 64) == -1);
    assert(narrow(bit64) == 18446744073709551616.0);
    assert(widen(18446744073709551616.0 * 8) == (bit64 << 3));
    assert(I128(-3) < I128(bit64) && I128(-3) < 0);
    assert((~x ^ x) == U128(-1));
    assert(U128(I128(-1)) > bit64 && bit64 && !U128(0));
    assert(stack(1, 2, 3, 4, 5, x, 6, 7) == x + 28);
    assert(varargs(1, 2, 3, 4, 5, 6, 7, x) == x + 28);

    U128 storage[3] = {x};
    assert(!storage[1] && !storage[2]);
    U128 index = 2;
    assert(&storage[index] == storage + index);
    U128 next = bit64 - 1;
    assert(next++ == bit64 - 1 && next == bit64);
    assert(--next == bit64 - 1);
    next += 2;
    assert(next == bit64 + 1 && classify(next) == 2);
    assert(classify(x) == 3 && classify(1) == 1 && classify(bit64) == 0);
    U128 selected = (x & (bit64 << 1)) ? bit64 : x;
    assert(selected == bit64);

    volatile I128 minimum = std::numeric_limits<I128>::min();
    volatile U128 maximum = std::numeric_limits<U128>::max();
    assert(minimum < 0 && U128(minimum) == (U128(1) << 127));
    assert(maximum == U128(-1));
}
#else
int main() {}
#endif
