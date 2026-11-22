// Original: `return f (...);` in a void function skipped every cleanup:
// psclang destroyed neither the call's argument temporaries nor the
// function's locals (C++98 code too). std::thread and packaged_task call
// through such a return, so a task passed by value never broke its promise.
#include <cassert>

static int live = 0;

struct P
{
    P () { ++live; }
    P (const P&) { ++live; }
    ~P () { --live; }
};

static void take (P) { }
static void nothing () { }

static void by_value (P& a) { return take (a); }
static void prvalue () { return take (P ()); }
static void with_local () { P local; return nothing (); }
static void in_branch (bool b)
{
    P local;
    if (b)
        return take (P ());
    P other;
}

template <class F, class A>
static void forward_call (F f, A& a) { return f (a); }

int main ()
{
    P a;
    by_value (a);
    assert (live == 1);
    prvalue ();
    assert (live == 1);
    with_local ();
    assert (live == 1);
    in_branch (true);
    assert (live == 1);
    in_branch (false);
    assert (live == 1);
    forward_call (take, a);
    assert (live == 1);
    return 0;
}
