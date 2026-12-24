// Path64: the scope of variables declared in conditions and loops, and the
// jumps that leave them.  Also builds as C++98, for the GCC front end.
#include <cassert>

static int live, made;

struct Object {
    int value;
    Object(int v) : value(v) { ++live; ++made; }
    Object(const Object& o) : value(o.value) { ++live; ++made; }
    ~Object() { --live; value = -1; }
    operator bool() const { return value > 0; }
};
struct Error {};

static Object make(int v) { return Object(v); }
static int read(const Object& o) { return o.value; }

// The variable of a loop's condition lives for one iteration.
static int while_variable(int n)
{
    int rounds = 0;
    while (Object o = make(n)) {
        assert(live == 1 && o.value == n);
        --n;
        ++rounds;
        if (n == 1) continue;
        if (n < -5) break;
        const Object& extended = make(n);
        assert(live == 2 && extended.value == n);
    }
    assert(live == 0);
    return rounds;
}

static int while_integer(int n)
{
    int rounds = 0;
    while (int k = n) { n = k - 1; if (++rounds > 20) break; }
    return rounds;
}

static int for_variable(int n)
{
    int rounds = 0;
    for (Object first(7); Object o = make(n - rounds); ++rounds) {
        assert(live == 2 && first.value == 7);
        if (rounds == 1) continue;
        if (rounds == 3) break;
    }
    assert(live == 0);
    return rounds;
}

#if __cplusplus >= 201103L
// The increment can still use the variable.
static int increment_uses_variable(int n)
{
    int sum = 0;
    for (int k = 0; Object o = make(n - k); sum += o.value, ++k)
        if (k == 1) continue;
    assert(live == 0);
    return sum;
}

static int range(int stop)
{
    static const int values[] = { 1, 2, 3, 4 };
    int sum = 0;
    for (Object o : values) {
        assert(live == 1);
        if (o.value == 2) continue;
        if (o.value == stop) break;
        sum += o.value;
    }
    assert(live == 0);
    return sum;
}
#endif

// The variable of an if lives to the end of its else part.
static int if_variable(int n)
{
    int result;
    if (Object o = make(n)) {
        assert(live == 1);
        result = o.value;
    } else if (Object p = make(n + 5)) {
        assert(live == 2 && o.value == n);
        result = 10 * p.value;
    } else {
        assert(live == 2);
        result = 0;
    }
    assert(live == 0);
    return result;
}

// Temporaries of a condition end with the condition.
static void condition_temporaries(int n)
{
    if (read(make(n)) > 0) assert(live == 0);
    else assert(live == 0);
    switch (read(make(n))) { default: assert(live == 0); }
    while (read(make(n)) > 0) { assert(live == 0); --n; }
    do assert(live == 0); while (read(make(n)) > 0);
    assert(live == 0);
}

// continue inside a switch leaves the scopes around the switch too.
static int continue_in_switch(int n)
{
    int count = 0;
    for (int i = 0; i < n; ++i) {
        Object outer(i);
        switch (i % 3) {
        case 0: { Object inner(i); continue; }
        case 1: if (i > 3) continue; break;
        default: { Object inner(i); if (i == 5) break; continue; }
        }
        assert(live == 1);
        ++count;
    }
    assert(live == 0);
    return count;
}

// goto destroys what it leaves, and only that.
static int jumps(int n)
{
    int count = 0;
again:
    Object o(n);
    assert(live == 1);
    if (count++ < 2) goto again;
    for (Object p(3); p; --p.value) {
        Object q(1);
        if (p.value == n) goto out;
        assert(live == 3);
    }
out:
    assert(live == 1);
    return count;
}

static int leave_by_return(int n)
{
    for (Object a(n); a; --a.value)
        while (Object b = make(a.value))
            switch (b.value) { case 2: return b.value * 10; default: --a.value; }
    return -1;
}

static int leave_by_throw(int n)
{
    try {
        for (Object a(3); a; --a.value)
            if (Object b = make(a.value))
                if (b.value == n) throw Error();
    } catch (Error&) {
        assert(live == 0);
        return 1;
    }
    assert(live == 0);
    return 0;
}

// A throw after an inner try block must not destroy objects outside the outer.
static void nested_try()
{
    Object outside(1);
    try {
        Object inside(2);
        try { if (live != 2) throw 1; } catch (int) { assert(false); }
        throw Error();
    } catch (Error&) {
        assert(live == 1 && outside.value == 1);
    }
    assert(live == 1 && outside.value == 1);
}

int main()
{
    assert(while_variable(3) == 3);
    assert(while_integer(4) == 4);
    assert(for_variable(3) == 3);
    assert(for_variable(9) == 3);
#if __cplusplus >= 201103L
    assert(increment_uses_variable(3) == 6);
    assert(range(9) == 8 && range(4) == 4);
#endif
    assert(if_variable(2) == 2 && if_variable(0) == 50 && if_variable(-5) == 0);
    condition_temporaries(2);
    assert(continue_in_switch(7) == 2);
    assert(jumps(2) == 3 && live == 0);
    assert(leave_by_return(4) == 20 && live == 0);
    assert(leave_by_throw(2) == 1 && leave_by_throw(9) == 0);
    nested_try();
    assert(live == 0);
    return 0;
}
