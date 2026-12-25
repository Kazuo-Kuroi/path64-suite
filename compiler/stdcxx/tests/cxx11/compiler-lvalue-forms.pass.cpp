// Assignments, ++ and ?: used as lvalues, for plain and bit-field members:
// each side effect happens once, and only the bits of the field are used.

#include <cassert>

#define NOINLINE __attribute__((noinline))

struct Plain { int k, f, g; };
struct Bits { int k : 9; unsigned f : 5; unsigned g : 12; };

template <class T> NOINLINE int select(T& r, int c) { return c ? r.f : r.g; }
template <class T> NOINLINE int select_store(T& r, int c) { return c ? (r.f = 12) : (r.f = 3); }
template <class T> NOINLINE int select_step(T& r, int c) { return c ? ++r.f : --r.f; }
template <class T> NOINLINE int comma(T& r, int c) { return (c, r.g); }
template <class T> NOINLINE int comma_store(T& r, int c) { return (c, r.f) = 4; }
template <class T> NOINLINE int step_store(T& r, int c) { return ++(r.f = c); }
template <class T> NOINLINE int step_step(T& r) { return --(++r.g); }
template <class T> NOINLINE int step_add(T& r, int c) { return (++r.g) += c; }
template <class T> NOINLINE int add_sub(T& r) { return (r.g += 2) -= 1; }

template <class T> void members()
{
    T x = T();
    x.k = -3; x.f = 10; x.g = 20;
    assert(select(x, 1) == 10 && select(x, 0) == 20);
    assert(select_store(x, 1) == 12 && x.f == 12);
    assert(select_store(x, 0) == 3 && x.f == 3);
    assert(select_step(x, 1) == 4 && select_step(x, 0) == 3 && x.f == 3);
    assert(comma(x, 0) == 20);
    assert(comma_store(x, 0) == 4 && x.f == 4);
    assert(step_store(x, 7) == 8 && x.f == 8);
    assert(step_step(x) == 20 && x.g == 20);
    assert(step_add(x, 5) == 26 && x.g == 26);
    assert(add_sub(x) == 27 && x.g == 27);
    assert(x.k == -3 && x.f == 8);

    T a[3] = { x, x, x }, *p = a;
    (*p++).f = 7;
    int v = (*p++).f += 2;
    assert(p == a + 2 && v == 10 && a[0].f == 7 && a[1].f == 10);
    v = (*--p).g++;
    assert(p == a + 1 && v == 27 && a[1].g == 28 && a[1].k == -3);
}

NOINLINE void add_ten(int& r) { r += 10; }

int main()
{
    members<Plain>();
    members<Bits>();

    int a[4] = { 0, 0, 0, 0 }, b[4] = { 0, 0, 0, 0 }, i = 0, j = 0;
    b[j++] = a[i++] = 5;
    assert(i == 1 && j == 1 && a[0] == 5 && b[0] == 5);
    int x = (a[i++] = 7);
    assert(i == 2 && x == 7 && a[1] == 7);
    x = ++a[i++];
    assert(i == 3 && x == 1 && a[2] == 1);
    (a[i++] = 3)++;
    assert(i == 4 && a[3] == 4);

    int c[4] = { 0, 2, 1, 3 };
    assert((x = (c[c[0]] = 3)) == 3 && c[0] == 3 && c[3] == 3);

    int& r = ++x;
    r = 7;
    assert(x == 7);
    add_ten(++x);
    assert(x == 18);
    (++x) = 3;
    assert(x == 3);
    int y = 5;
    add_ten(i ? ++x : --y);
    assert(x == 14 && y == 5);
    return 0;
}
