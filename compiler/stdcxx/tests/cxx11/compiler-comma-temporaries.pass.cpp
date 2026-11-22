// Original: class prvalues from a comma expression, and temporaries alive
// when a call in the same full-expression throws.
// - `return T (), check (b), T ();` copied the result bitwise, destroyed it
//   twice and never destroyed the discarded T (): the comma's right operand
//   now goes to the destination, and a return keeps only the temporary its
//   result was copied from.
// - A call inside a store (`int v = use (T (), check (b));`) or inside a
//   return expression had no cleanup for the full-expression's temporaries.
#include <cassert>

static int live = 0;

struct T
{
    int* p;
    T () : p (new int (1)) { ++live; }
    T (const T& o) : p (new int (*o.p)) { ++live; }
    ~T () { --live; delete p; }
};

static int check (bool b) { if (b) throw 1; return 1; }
static int use (const T& t, int) { return *t.p + 1; }

static T comma_result (bool b) { return T (), check (b), T (); }
static T by_value (T t) { return t; }
static int int_return (bool b) { return use (T (), check (b)); }
static void void_return (bool b) { return (void) use (T (), check (b)); }
static int statement (bool b) { int v = use (T (), check (b)); return v; }

int main ()
{
    {
        T t = comma_result (false);
        assert (live == 1 && *t.p == 1);
    }
    assert (live == 0);
    try { T t = comma_result (true); assert (false); } catch (int) { }
    assert (live == 0);
    {
        T a;
        T b = (check (false), a);           // an lvalue: copied
        assert (live == 2);
    }
    assert (live == 0);
    assert (use ((T (), T ()), 0) == 2);
    assert (live == 0);
    {
        T t = by_value ((check (false), T ()));
        assert (live == 1);
    }
    assert (live == 0);

    assert (int_return (false) == 2 && live == 0);
    try { int_return (true); assert (false); } catch (int) { }
    assert (live == 0);
    try { void_return (true); assert (false); } catch (int) { }
    assert (live == 0);
    try { statement (true); assert (false); } catch (int) { }
    assert (live == 0);
    assert (statement (false) == 2 && live == 0);
    return 0;
}
