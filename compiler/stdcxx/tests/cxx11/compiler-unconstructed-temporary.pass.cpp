// Original: a temporary whose constructing call throws was destroyed by
// the landing pad of that call (psclang put every temporary of the
// full-expression in every call's cleanup list). `f = make (true)`
// destroyed the never-constructed result object.
#include <cassert>
#include <utility>

static int live = 0;

struct T
{
    int* p;
    T () : p (new int (1)) { ++live; }
    T (T&& o) : p (o.p) { o.p = 0; ++live; }
    T& operator= (T&& o) { std::swap (p, o.p); return *this; }
    ~T () { --live; delete p; }
};

static void check (bool b) { if (b) throw 1; }
static T make (bool b) { check (b); return T (); }
static int use (const T&, const T&) { return 0; }

int main ()
{
    T f;
    try { f = make (true); assert (false); } catch (int) { }
    assert (live == 1);
    try { const T& r = make (true); (void) r; assert (false); } catch (int) { }
    assert (live == 1);
    try { T&& r = make (true); (void) r; assert (false); } catch (int) { }
    assert (live == 1);
    // the first argument's temporary is complete, the second's is not
    try { use (make (false), make (true)); assert (false); } catch (int) { }
    assert (live == 1);
    try { use (make (true), make (false)); assert (false); } catch (int) { }
    assert (live == 1);
    f = make (false);
    assert (live == 1 && *f.p == 1);
    return 0;
}
