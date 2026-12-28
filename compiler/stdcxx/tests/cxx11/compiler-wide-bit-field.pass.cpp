// A bit-field of 32 bits promotes to int or unsigned int, even if its declared
// type is wider ([conv.prom]).  It became unsigned long long.

#include <cassert>

struct S {
    unsigned long long u : 32;
    long long s : 32;
    unsigned long long w : 33;
    unsigned long long n : 31;
};

int kind(int) { return 1; }
int kind(unsigned) { return 2; }
int kind(long long) { return 3; }
int kind(unsigned long long) { return 4; }

__attribute__((noinline)) void test(S* x, int n)
{
    assert(kind(x->u + n) == 2);
    assert(kind(+x->u) == 2);
    assert(kind(x->u << 1) == 2);
    assert(kind(x->s + n) == 1);
    assert(kind(-x->s) == 1);
    assert(kind(x->n + n) == 1);

    long long d = x->u - n;
    assert(d == 0xfffffffeLL);
    d = ~x->u;
    assert(d == 0xfffffffeLL);
    assert((x->u - n) / 2 == 0x7fffffff);
    assert(!(-7 < x->u));
    x->u = 0xffffffffu;
    assert(-7 < x->u);
    assert(x->u + 1 == 0);
}

int main()
{
    S x = {1, -1, 1, 1};
    test(&x, 3);
}
