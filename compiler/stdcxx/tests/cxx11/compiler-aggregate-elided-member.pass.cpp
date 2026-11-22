// Original: an aggregate member initialized from a constructor call
// (`S s = { W (x) };`, an elided move of a materialized temporary) stopped
// psclang with "Bad return type in WN_CreateIstore": the object was built
// in place and then stored over itself as its own address.
#include <cassert>

static int ctors = 0, dtors = 0;

struct W1 { int v; W1 (int x) : v (x) { ++ctors; } ~W1 () { ++dtors; } };
struct W2 { int& r; W2 (int& x) : r (x) { } };
struct S { void* f; W1 w; W2 w2; };
struct One { W1 w; };

static int g (int x)
{
    S s = { 0, W1 (x), W2 (x) };
    return s.w.v + s.w2.r;
}

int main ()
{
    assert (g (21) == 42);
    assert (ctors == 1 && dtors == 1);
    {
        One o = { W1 (7) };
        assert (o.w.v == 7);
    }
    assert (ctors == 2 && dtors == 2);
    return 0;
}
