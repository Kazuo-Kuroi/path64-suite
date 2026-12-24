// Path64: exceptions in and around catch blocks: variables used by an inner
// handler, calls before a try inside another try, objects whose exception no
// handler here catches, and gotos and dead code next to handlers at -O3.
#include <cassert>

static volatile int one = 1;
static int trace, live, G;

static void note(int v) { trace = trace * 10 + v; }

struct D {
    int k;
    D(int j) : k(j) { ++live; }
    ~D() { --live; note(k); }
};

#define NOINLINE __attribute__((noinline))

NOINLINE static int g(int a)
{
    if (a == 1) throw a;
    if (a == 2) throw (long)a;
    return a;
}

// The only use of c on the way to the inner handler is in that handler.
NOINLINE static int inner_variable(int c)
{
    try { if (one) throw 1; }
    catch (int) {
        try { throw 2; } catch (int) { return c; }
    }
    return -1;
}

NOINLINE static int changed_between(int a, int c)
{
    try { g(1); }
    catch (int) {
        a += c;
        try { a *= 2; g(2); a = 0; } catch (long) { a += c; }
    }
    return a;
}

// The call in the condition is outside the inner try, inside the outer one.
NOINLINE static int condition(int a)
{
    try {
        if (g(a)) { try { g(3); } catch (long) { return 1; } }
        while (g(a + 1) == 1) { try { g(3); } catch (long) { return 2; } }
    }
    catch (int) { return 3; }
    catch (long) { return 4; }
    return 5;
}

NOINLINE static void no_match(int a)
{
    D d(1);
    try { D e(2); g(a); note(3); } catch (long) { note(4); }
}

NOINLINE static int from_handler(int a)
{
    D d(1);
    try {
        D e(2);
        try { D f(3); g(1); }
        catch (int) { D h(4); g(a); note(5); }
    }
    catch (long) { note(6); }
    return trace;
}

// A dead branch with a goto out of it, in a loop inside a handler.
NOINLINE static int loop_in_handler(int a, int c)
{
    try { if (one) throw 1L; }
    catch (long) {
        for (int k = 0; k < 3; k++) {
            if (1) {} else { if (c & 2) continue; }
            try { if (G & 1) throw; } catch (long) { a += c; }
        }
    }
    return a;
}

// The handler is inside the if, the rest of the if after it.
NOINLINE static int handler_in_if(int a, int b, int c)
{
    int v = b;
    if (v) {}
    else {
        D d(1);
        try { G = g(G) - 2; } catch (...) { D e(2); a = g(0) + 7; }
        b = g(0);
        try {} catch (short) { if (1) throw (long)c; }
    }
    return a + b + c + v;
}

// A try block that can not throw, next to one that can.
NOINLINE static int dead_try(int n)
{
    int s = 0;
    try {
        for (D z(3); n > 0; n--) {
            try { if (0) throw 1; s += n; } catch (int) { s = -100; }
        }
        g(1);
    }
    catch (int e) { s += 100 * e; }
    return s;
}

int main()
{
    for (int c = 5; c < 40; c += 11) {
        assert(inner_variable(c) == c);
        assert(changed_between(3, c) == (3 + c) * 2 + c);
    }

    assert(condition(1) == 3);
    assert(condition(2) == 4);
    assert(condition(0) == 3);
    assert(condition(5) == 5);

    bool caught = false;
    trace = 0;
    try { no_match(1); } catch (int) { caught = true; }
    assert(caught && trace == 21 && live == 0);
    trace = 0; no_match(2); assert(trace == 241);
    trace = 0; no_match(5); assert(trace == 321);

    trace = 0; assert(from_handler(2) == 3426); assert(trace == 34261);
    trace = 0; assert(from_handler(5) == 3542); assert(trace == 35421);
    trace = 0; caught = false;
    try { from_handler(1); } catch (int) { caught = true; }
    assert(caught && trace == 3421 && live == 0);

    G = 1; assert(loop_in_handler(1, 10) == 31);
    G = 0; assert(loop_in_handler(1, 10) == 1);

    for (G = 1; G < 3; ) {
        const int was = G;
        trace = 0;
        assert(handler_in_if(100, 0, 4) == 11);
        assert(trace == 21 && live == 0 && G == was);
        G = was + 1;
    }
    G = 5; trace = 0;
    assert(handler_in_if(100, 0, 4) == 104);
    assert(G == 3 && trace == 1 && live == 0);
    assert(handler_in_if(100, 2, 4) == 108);

    trace = 0; assert(dead_try(4) == 110); assert(trace == 3 && live == 0);
    return 0;
}
