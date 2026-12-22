// Unsigned 32-bit arithmetic wraps around. The optimizer must not carry a
// constant past a widening conversion, treat a wrapping loop variable as
// linear in 64 bits, or replace a loop test with one on a wrapping product.

#include <cassert>

typedef unsigned U;
typedef unsigned long long Z;
typedef long long L;

#define NOINLINE __attribute__((noinline))

// expressions
NOINLINE Z add_mul(U x, U c) { return (Z)c * (x + 256); }
NOINLINE Z shift_sub(U x, U y, U c) { return (Z)c * (((x + 1) << 8) - y); }
NOINLINE Z add_add(U x, U y) { return (Z)(x - y + 256) + 1; }
NOINLINE Z negate(U x) { return (Z)(-x) - 1; }
NOINLINE Z negate_mul(U x) { return (Z)(-(x - 3)) * 8; }
NOINLINE Z mul_const(U x) { return (Z)((x << 15) * 16); }
NOINLINE L through_int(U x) { int i = x + 256; return (L)i + 1; }
NOINLINE L sign_lost(int c) { return (L)(U)c + 5; }

// array subscripts
int table[64];
NOINLINE int subscript(const int* p, U x) { return p[x + 3]; }
NOINLINE int subscript2(const int* p, U x, U y) { return p[x - y + 1]; }
NOINLINE int subscript_neg(const int* p, U x) { return p[-x]; }
NOINLINE void store(int* p, U x, int v) { p[x + 3] = v; }

// loops
NOINLINE Z sum(U i, U n) { Z s = 0; for (U c = 0; c < n; ++c) { s += (Z)i * 8; ++i; } return s; }
NOINLINE Z constant_start() { Z s = 0; U i = 0xfffffff0u; for (U c = 0; c < 5; ++c) { s = s * 31 + i; ++i; } return s; }
NOINLINE int not_equal(const int* p, U i) { int n = 0; for (; i != 4; ++i) n += p[i + 4]; return n; }
NOINLINE U down(U n) { U c = 0, s = 0; for (U i = n; i > 0; --i) { s ^= i * 0x30000u; ++c; } return s == 1 ? 0 : c; }
NOINLINE U down_sum(U n) { U s = 0; for (U i = n; i > 0; --i) s = s * 3 + i * 0x30000u; return s; }
NOINLINE U up_sum(U n) { U s = 0; for (U i = 0; i < n; ++i) s = s * 3 + i * 0x10000u; return s; }
NOINLINE Z step_product(U x, U y) { Z s = 0; U e = x + 5 * 37; for (U i = x; i != e; i += 5) s += (Z)(U)(i * 2147483648u + y); return s; }
// The compiler may count from -1 here, which must not reach a 64-bit address.
struct Buffer { int pad; unsigned char* data; U next; };
NOINLINE U walk(const Buffer* b)
{
    U i = 0, h = 0;
    if (b->next != 0) do {
        U d = b->data[i++] & 0xff;
        d += (U)(b->data[i++] & 0xff) << 8;
        int c = b->data[i++];
        h = d == 0 ? h * 31 + c : h * 37 + c + d;
    } while (i < b->next);
    return h;
}

// Equality of a product must not be divided through by an even factor.
NOINLINE bool product_is_zero(U x) { return x * 256u == 0; }
NOINLINE bool product_is_12(U x) { return x * 6u == 12; }
NOINLINE bool product_is_zero(unsigned long long x) { return x * 256 == 0; }
// Negation does not reverse the order of unsigned values: -0 is 0.
NOINLINE bool negated_less(U x, U y) { return -x < -y; }
// A cast between int and unsigned decides how the value is widened.
NOINLINE long long widen_as_int(U x) { return (int)(x + 1u); }
NOINLINE unsigned long long widen_as_unsigned(int x) { return (U)x; }
NOINLINE long long add_as_unsigned(U x)
{
    int i = (U)(int)x + 7u;
    return (long long)i + 1000;
}

int main()
{
    assert(add_mul(-10u, 3) == 738);
    assert(shift_sub(3, 1025, 2) == 8589934590ull);
    assert(add_add(5, 200) == 62);
    assert(add_add(5, 300) == 4294967258ull);
    assert(negate(1) == 4294967294ull);
    assert(negate_mul(5) == 34359738352ull);
    assert(mul_const(0x2001) == 0x80000ull);
    assert(through_int(0x7fffff80u) == -2147483519ll);
    assert(sign_lost(-3) == 4294967298ll);

    for (int i = 0; i < 64; ++i)
        table[i] = i * i + 1;
    assert(subscript(table, -1u) == 5);
    assert(subscript2(table, 3, 4) == 1);
    assert(subscript_neg(table, -7u) == 50);
    store(table, -1u, 70);
    assert(table[2] == 70);
    table[2] = 5;

    assert(sum(-3u, 5) == 8 * (4294967293ull + 4294967294ull + 4294967295ull + 0 + 1));
    Z expect = 0;
    for (volatile U c = 0; c < 5; c = c + 1)
        expect = expect * 31 + (4294967280ull + c);
    assert(constant_start() == expect);
    assert(not_equal(table, -4u) == 1 + 2 + 5 + 10 + 17 + 26 + 37 + 50);
    assert(down(70001) == 70001);
    assert(down_sum(70001) == 2141913088u);
    assert(up_sum(70001) == 609746944u);
    assert(step_product(1, 3) == 0x98000006full);

    unsigned char bytes[30];
    for (int i = 0; i < 30; ++i)
        bytes[i] = i * (i % 7 != 0);
    Buffer buffer = { 0, bytes, 30 };
    assert(walk(&buffer) == 3514507735u);
    assert(product_is_zero(1u << 24) && !product_is_zero(1u));
    assert(product_is_12((1u << 31) + 2) && product_is_12(2) && !product_is_12(3));
    assert(product_is_zero(1ull << 56) && !product_is_zero(1ull));
    assert(negated_less(0, 5) && !negated_less(5, 0) && negated_less(5, 3));
    assert(widen_as_int(0x80000005u) == -2147483642LL);
    assert(widen_as_unsigned(-5) == 4294967291ull);
    assert(add_as_unsigned(0x7ffffffeu) == -2147482643LL);
    return 0;
}
