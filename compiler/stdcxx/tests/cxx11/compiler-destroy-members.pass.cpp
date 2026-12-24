// Path64: what is destroyed, and in which order, for array members, arrays,
// aggregates, temporaries in ?: arms and temporaries bound to references,
// also when a constructor throws halfway.
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

static char text[512];
static int live, countdown = -1;

static void note(char what, int value)
{
    const size_t used = std::strlen(text);
    std::snprintf(text + used, sizeof text - used, "%c%d ", what, value);
}

struct Error {};

struct A {
    int x;
    static void step()
    {
        if (countdown == 0) { countdown = -1; note('!', 0); throw Error(); }
        if (countdown > 0) --countdown;
    }
    A(int v = 0) : x(v) { step(); ++live; note('+', x); }
    A(const A& a) : x(a.x) { step(); ++live; note('c', x); }
    A& operator=(const A& a) { x = a.x; return *this; }
    ~A() { --live; note('-', x); x = -99; }
};

static int id(const A& a) { return a.x; }
static A mk(int v) { return A(v); }
static int sum(std::initializer_list<A> l) { int s = 0; for (const A& a : l) s += a.x; return s; }

typedef A Pair[2];
static int second(const Pair& p) { return p[1].x; }

struct Members { A first; A a[2]; A last; Members() : first(7), last(9) {} ~Members() { note('M', 0); } };
struct Derived : Members { A b[2][2]; };
struct Throws { A a[2]; A b; Throws() : a{A(1), A(2)}, b(5) { note('!', 1); throw Error(); } };
struct Listed { A a[2]; Listed(int c) : a{c ? A(1) : A(2), A(c ? id(A(3)) : id(A(4)))} {} };
struct Plain { A x; int k; A y; };
struct Nested { int k; Plain p[2]; A a[3]; };
struct Default { int v; A t; Default(const A& d = A(3)) : v(d.x), t(4) {} };
struct Defaults { Default a[2]; Default b; };
struct Holder { const A& r; A y; };
struct Empty1 { A m; Empty1(int = 0) {} };
struct Mixed { A a[2]; Empty1 e; };
template<class T, int K> struct Box { T u[K]; };
struct Loud {
    int k;
    Loud(int v) : k(v) { note('k', v); }
    ~Loud() noexcept(false) { note('~', k); if (countdown == 99 && k == 2) { countdown = -1; throw Error(); } }
};
struct LoudArray { Loud d[3]; LoudArray() : d{Loud(1), Loud(2), Loud(3)} {} };

template<class F>
static void run(int line, int c, int steps, F f, const char *expected)
{
    text[0] = 0;
    live = 0;
    countdown = steps;
    try { f(c); } catch (Error&) { note('E', 0); }
    countdown = -1;
    if (live != 0 || std::strcmp(text, expected) != 0) {
        std::fprintf(stderr, "line %d: live %d\n  got      %s\n  expected %s\n", line, live, text, expected);
        std::abort();
    }
}
#define RUN(value, steps, expected, ...) run(__LINE__, value, steps, [](int c) { (void)c; __VA_ARGS__; }, expected)

// Objects that live to the end of the program.
static const Pair& global_pair = Pair{A(1), A(2)};
static Plain global_plain[2] = {{A(3), 1, A(4)}};
static int left_at_exit = -1;
static void last_check() { if (left_at_exit != live) { std::puts("exit: wrong count"); std::_Exit(1); } }

static int statics()
{
    static A s[2] = {A(id(A(5))), A(6)};
    static const A& r = A(7);
    static const Pair& p = Pair{A(8), A(9)};
    static Plain q = {A(10), 1, A(11)};
    return s[1].x + r.x + p[1].x + q.y.x;
}
static int more_statics() { static A s[2] = {A(12), A(13)}; return s[1].x; }

int main()
{
    assert(global_pair[1].x == 2 && global_plain[0].y.x == 4 && live == 6);

    // members
    RUN(0, -1, "+7 +0 +0 +9 M0 -9 -0 -0 -7 ", Members m);
    RUN(0, 2, "+7 +0 !0 -0 -7 E0 ", Members m);
    RUN(0, 3, "+7 +0 +0 !0 -0 -0 -7 E0 ", Members m);
    RUN(0, -1, "+7 +0 +0 +9 +0 +0 +0 +0 -0 -0 -0 -0 M0 -9 -0 -0 -7 ", Derived d);
    RUN(0, 6, "+7 +0 +0 +9 +0 +0 !0 -0 -0 M0 -9 -0 -0 -7 E0 ", Derived d);
    RUN(0, -1, "+1 +2 +5 !1 -5 -2 -1 E0 ", Throws t);
    RUN(0, -1, "+2 +4 +4 -4 -4 -2 ", Listed l(c));
    RUN(1, -1, "+1 +3 +3 -3 -3 -1 ", Listed l(c));
    RUN(0, -1, "+0 +0 +0 +0 -0 -0 -0 -0 ", Box<Plain, 2> b);
    RUN(0, -1, "k1 k2 k3 ~3 ~2 ~1 ", LoudArray l);
    RUN(0, 99, "k1 k2 k3 ~3 ~2 ~1 E0 ", { LoudArray l; });

    // arrays and aggregates
    RUN(0, -1, "+1 +2 +3 +0 -0 -3 -2 -1 ", A a[2][2] = {{A(1), A(2)}, {A(3)}});
    RUN(0, 3, "+1 +2 +3 !0 -3 -2 -1 E0 ", A a[2][2] = {{A(1), A(2)}, {A(3)}});
    RUN(0, -1, "+1 +1 +2 +2 -2 -1 -2 -1 ", A a[2] = {A(id(A(1))), A(id(A(2)))});
    RUN(1, -1, "+1 +2 +0 -0 -2 -1 ", A a[3] = {mk(1), c ? mk(2) : A(3)});
    RUN(0, -1, "+3 +4 -3 +3 +4 -3 -4 -4 ", Default d[2]);
    RUN(0, 3, "+3 +4 -3 +3 !0 -3 -4 E0 ", Default d[2]);
    RUN(0, 1, "+1 !0 -1 E0 ", Plain p = {A(1), 2, A(3)});
    RUN(0, 3, "+1 +3 +4 !0 -4 -3 -1 E0 ", Plain p[2] = {{A(1), 2, A(3)}, {A(4), 5, A(6)}});
    RUN(0, -1, "+1 +3 +0 +0 +4 +0 +0 -0 -0 -4 -0 -0 -3 -1 ", Nested n = {1, {{A(1), 2, A(3)}}, {A(4)}});
    RUN(0, 5, "+1 +3 +0 +0 +4 !0 -4 -0 -0 -3 -1 E0 ", Nested n = {1, {{A(1), 2, A(3)}}, {A(4)}});
    RUN(0, 0, "!0 E0 ", A a(mk(1)));
    RUN(0, -1, "+0 +0 c0 c2 =2 -2 -0 -2 -0 ", A a[2]; a[1].x = 2; auto f = [a]() { return a[1].x; }; note('=', f()));
    RUN(0, 3, "+0 +0 c0 !0 -0 -2 -0 E0 ", A a[2]; a[1].x = 2; auto f = [a]() { return a[1].x; }; note('=', f()));
    RUN(0, -1, "+1 +3 +0 +0 -0 -0 -3 -1 ", Plain *p = new Plain[2]{{A(1), 2, A(3)}}; delete[] p);

    // default arguments of the elements' constructor, and a call that throws after them
    RUN(0, -1, "+3 +4 -3 +3 +4 -3 +3 +4 -3 -4 -4 -4 ", Defaults d);
    RUN(0, 3, "+3 +4 -3 +3 !0 -3 -4 E0 ", Defaults d);
    RUN(0, 1, "+1 !0 -1 E0 ", A a[2] = {A((id(A(1)), id(Defaults{{Default(A(2))}}.b.t)))});
    RUN(0, -1, "+1 +3 +4 -3 +3 +4 -3 +3 +4 +4 +0 -4 -4 -4 -3 -1 -0 -4 ", Plain p = {A((id(A(1)), id(Defaults{}.b.t)))});
    RUN(0, 0, "!0 E0 ", Plain p = {A((id(A(1)), id(Defaults{}.b.t)))});

    // temporaries bound to references
    RUN(0, -1, "+1 +2 =2 -2 -1 ", const Pair& r = Pair{A(1), A(2)}; note('=', r[1].x));
    RUN(0, -1, "+1 +2 =1 -2 -1 ", Holder h = {A(1), A(2)}; note('=', h.r.x));
    RUN(1, -1, "+1 +2 =1 -2 -1 ", for (const A& a : Pair{A(1), A(2)}) { note('=', a.x); if (c) break; });
    RUN(0, -1, "+1 +2 =2 -2 -1 ", note('=', second({A(1), A(2)})));
    RUN(0, 1, "+1 !0 -1 E0 ", note('=', second({A(1), A(2)})));
    RUN(0, 1, "+4 !0 -4 E0 ", A before(4); const A& a = A(sum({A(1)})); note('=', a.x));

    // only the arm that was taken
    RUN(0, -1, "+2 =2 -2 ", note('=', c ? id(A(1)) : id(A(2))));
    RUN(1, -1, "+1 =1 -1 ", note('=', c ? id(A(1)) : id(A(2))));
    RUN(2, -1, "+2 -2 ", A a(c == 1 ? mk(1) : c == 2 ? mk(2) : mk(3)));
    RUN(0, -1, "+1 -1 ", c ? throw Error() : (void)id(A(1)));
    RUN(1, -1, "E0 ", c ? throw Error() : (void)id(A(1)));
    RUN(1, 0, "!0 E0 ", id(c ? A(1) : A(2)));
    RUN(1, 1, "+3 !0 -3 E0 ", A a[1] = {A(c ? A(3).x : 4)});
    RUN(0, -1, "+5 =5 -5 ", note('=', c ?: id(A(5))));
    RUN(3, -1, "=3 ", note('=', c ?: id(A(5))));
    RUN(0, -1, "+2 +3 +5 -5 -2 -3 ", id(Plain{c ? A(1) : A(2), id(A(3)), A(5)}.y));
    RUN(0, 0, "!0 E0 ", c ? (void)id(Plain{A(1), id(Plain{A(2), 0, A(3)}.x), A(4)}.y) : (void)id(A(0)));

    // an inlined constructor inside a conditional expression
    RUN(1, 2, "+1 +2 !0 -2 -1 E0 ", note('=', c ? id(Mixed{{A(1), A(2)}}.a[1]) : 3));
    RUN(1, 2, "+1 +2 !0 -2 -1 E0 ", if (c && id(Mixed{{A(1), A(2)}}.a[1]) > 1) note('=', 0));

    // static local variables, once only and until the exit
    std::atexit(last_check);
    live = 0;
    for (int i = 0; i < 3; ++i)
        assert(statics() == 33 && more_statics() == 13 && live == 9);
    left_at_exit = 0;
    return 0;
}
