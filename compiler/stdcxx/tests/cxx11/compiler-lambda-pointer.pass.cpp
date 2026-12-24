// Path64: a lambda without captures converted to a function pointer.
#include <cassert>
#include <cstdlib>
#include <string>

static int live, copies;
struct T {
    int v;
    T(int x) : v(x) { ++live; }
    T(const T& t) : v(t.v) { ++live; ++copies; }
    ~T() { --live; v = -1; }
};
struct Small { int a, b; };
struct Mixed { double d; int i; };
struct Big { long a[6]; };
struct Vec { float x, y, z; };

static int apply(int (*f)(int), int x) { return f(x); }
extern "C" typedef int (*compare)(const void*, const void*);

// as a default argument, a global, a static member and in a table
static int with_default(int x, int (*f)(int) = [](int a) { return a * 7; }) { return f(x); }
static int (*global)(int) = [](int a) { return a + 100; };
struct Holder { static int (*const member)(int); int (*field)(int) = [](int a) { return a - 1; }; };
int (*const Holder::member)(int) = [](int a) { return a * a; };
static int (*const table[])(int, int) = {
    [](int a, int b) { return a + b; },
    [](int a, int b) { return a - b; },
    [](int a, int b) { return a * b; },
};

template <class U> static U (*maker())(U) { return [](U u) { return U(u + u); }; }
inline int (*from_inline())() { return [] { static int n = 0; return ++n; }; }

struct Node { int v; Node* next; };

int main(int argc, char**)
{
    int (*f)(int) = [](int a) { return a + 1; };
    assert(f(4) == 5);
    assert(apply([](int a) { return a * 2; }, 21) == 42);
    assert(apply(+[](int a) { return a * 3; }, 5) == 15);
    auto l = [](int a) { return a - 3; };
    f = l;
    assert(f(10) == 7 && l(10) == 7 && apply(l, 4) == 1);
    assert((*l)(9) == 6);

    // the function and the lambda share their static variables
    auto counter = [](int step) { static int n = 0; return n += step; };
    int (*c)(int) = counter;
    assert(c(1) == 1 && counter(2) == 3 && c(4) == 7);
    int (*c2)(int) = counter;
    assert(c == c2 && c2(1) == 8);

    // parameters and results of all kinds
    void (*v)(int*, int) = [](int* p, int x) { *p = x; };
    int out = 0; v(&out, 6); assert(out == 6);
    void (*r)(int&) = [](int& x) { ++x; };
    r(out); assert(out == 7);
    int& (*rr)(int&) = [](int& x) -> int& { return x; };
    rr(out) = 11; assert(out == 11);
    double (*d)(float, double, char, long, short, bool) =
        [](float a, double b, char e, long g, short h, bool k) { return a + b + e + g + h + k; };
    assert(d(1.5f, 2.25, 3, 1L << 40, -5, true) == 1.5 + 2.25 + 3 + double(1L << 40) - 5 + 1);
    long double (*ld)(long double) = [](long double x) { return x * 2; };
    assert(ld(1.25L) == 2.5L);
    signed char (*sc)(int) = [](int x) { return (signed char)x; };
    assert(sc(200) == -56);
    unsigned short (*us)(unsigned short) = [](unsigned short x) { return (unsigned short)(x + 1); };
    assert(us(65535) == 0);
    int (*many)(int, int, int, int, int, int, int, int, int) =
        [](int a, int b, int e, int g, int h, int i, int j, int k, int m)
        { return a + 10 * b + 100 * e + g + h + i + 1000 * j + 10000 * k + 100000 * m; };
    assert(many(1, 2, 3, 0, 0, 0, 4, 5, 6) == 654321);

    Small (*s)(Small, int) = [](Small x, int y) { return Small{x.b + y, x.a}; };
    const Small sr = s(Small{1, 2}, 5); assert(sr.a == 7 && sr.b == 1);
    Mixed (*m)(Mixed) = [](Mixed x) { return Mixed{x.d * 2, x.i + 1}; };
    const Mixed mr = m(Mixed{1.5, 3}); assert(mr.d == 3 && mr.i == 4);
    Vec (*ve)(Vec, Vec) = [](Vec a, Vec b) { return Vec{a.x + b.x, a.y + b.y, a.z + b.z}; };
    const Vec vr = ve(Vec{1, 2, 3}, Vec{4, 5, 6}); assert(vr.x == 5 && vr.y == 7 && vr.z == 9);
    Big (*b)(Big, int) = [](Big x, int i) { x.a[i] = 9; return x; };
    const Big b0 = {{1, 2, 3, 4, 5, 6}}, br = b(b0, 5);
    assert(br.a[0] == 1 && br.a[5] == 9 && b0.a[5] == 6);

    // class objects are passed on, not copied again
    {
        int (*t)(T) = [](T x) { return x.v; };
        const T a(3); copies = 0;
        const int got = t(a);
        assert(got == 3 && copies == 1 && live == 1);
        T (*mk)(int) = [](int x) { return T(x); };
        const T n = mk(8);
        assert(n.v == 8 && live == 2);
        T (*both)(T, T) = [](T x, T y) { return T(x.v * 10 + y.v); };
        const int two = both(a, n).v;
        assert(two == 38 && live == 2);
    }
    assert(live == 0);
    std::string (*str)(std::string, const std::string&) =
        [](std::string x, const std::string& y) { return x + y; };
    assert(str("a long enough string to be ", "allocated") == "a long enough string to be allocated");

    // exceptions go through it
    int (*th)(T) = [](T x) -> int { if (x.v) throw x.v; return 0; };
    int caught = 0;
    try { th(T(5)); } catch (int e) { caught = e; }
    assert(caught == 5 && live == 0);
    caught = th(T(0));
    assert(caught == 0 && live == 0);

    int data[] = {5, 1, 4, 2, 3};
    std::qsort(data, 5, sizeof(int), [](const void* x, const void* y) {
        return *static_cast<const int*>(x) - *static_cast<const int*>(y); });
    for (int i = 0; i < 5; ++i) assert(data[i] == i + 1);

    assert(with_default(3) == 21 && with_default(3, [](int a) { return -a; }) == -3);
    assert(global(5) == 105 && Holder::member(6) == 36 && Holder().field(6) == 5);
    assert(table[0](7, 3) == 10 && table[1](7, 3) == 4 && table[2](7, 3) == 21);
    assert(maker<int>()(4) == 8 && maker<double>()(1.5) == 3.0 && maker<char>()(100) == char(200));
    assert(from_inline()() == 1 && from_inline()() == 2);

    // conditional, nested, and calling another lambda's function
    int (*pick)(int) = argc > 100 ? +[](int a) { return a; } : +[](int a) { return ~a; };
    assert(pick(0) == -1);
    int (*outer)(int) = [](int a) { int (*in)(int) = [](int x) { return x * 5; }; return in(a) + 1; };
    assert(outer(2) == 11);
    static int (*fact)(int) = [](int n) { return n < 2 ? 1 : n * fact(n - 1); };
    assert(fact(6) == 720);
    int (*sum)(const Node*) = [](const Node* p) { int t = 0; for (; p; p = p->next) t += p->v; return t; };
    Node n2 = {2, 0}, n1 = {1, &n2}; assert(sum(&n1) == 3);

#if __cplusplus >= 201402L
    auto generic = [](auto a, auto z) { return a + z; };
    int (*gi)(int, int) = generic;
    double (*gd)(double, int) = generic;
    std::string (*gs)(std::string, const char*) = generic;
    assert(gi(2, 3) == 5 && gd(1.5, 2) == 3.5 && gs("x", "y") == "xy");
    auto cnt = [](auto a) { static int n = 0; n += int(a); return n; };
    int (*g1)(int) = cnt; int (*g2)(long) = cnt;
    assert(g1(1) == 1 && cnt(2) == 3 && g2(5) == 5 && g1(1) == 4);
#endif
    return 0;
}
