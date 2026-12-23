// Virtual dispatch: overloaded operators go through the vtable, calls on
// objects of known type reach the right override, a reference returned by a
// virtual call denotes the object itself, and a destructor that throws during
// unwinding calls std::terminate.
#include <cassert>
#include <cstdlib>
#include <exception>

struct Base {
    int v;
    explicit Base(int v) : v(v) {}
    virtual ~Base() {}
    virtual int who() const { return 1; }
    virtual Base& self() { return *this; }
    virtual int operator+(int x) const { return x; }
    virtual int operator()(int x) { return x + 1; }
    virtual int operator[](int i) { return i; }
    virtual Base& operator+=(int k) { v += k; return *this; }
};
struct Pad { long pad; virtual ~Pad() {} virtual int pw() const { return 7; } };
struct Derived : Pad, Base {
    explicit Derived(int v) : Base(v) {}
    int who() const { return 2; }
    int pw() const { return 8; }
    Derived& self() { ++v; return *this; }
    int operator+(int x) const { return 100 + x; }
    int operator()(int x) { return 200 + x; }
    int operator[](int i) { return 300 + i; }
    Derived& operator+=(int k) { v += 2 * k; return *this; }
};
struct Leaf final : Base {
    Leaf() : Base(5) {}
    int who() const override { return 3; }
};
struct Early {
    int seen;
    Early() : seen(id()) {}
    virtual ~Early() {}
    virtual int id() const { return 10; }
};
struct Late : Early { int id() const { return 11; } };
struct Holder {
    Derived d; Base b; Base& r;
    Holder() : d(1), b(2), r(d) {}
    int go() { return d.who() * 100 + b.who() * 10 + r.who(); }
};

__attribute__((noinline)) void through_base(Base& b, int who, int plus, int call,
                                            int index, int v) {
    assert(b.who() == who);
    assert(b + 1 == plus);
    assert(b(2) == call);
    assert(b[3] == index);
    b += 4;
    assert(b.v == v);
}
__attribute__((noinline)) int final_who(Leaf& l) { return l.who(); }

struct Array { int a[9]; };
Array squares() { Array r; for (int i = 0; i < 9; ++i) r.a[i] = i * i; return r; }

int armed;
struct Thrower {
    int x;
    explicit Thrower(int x) : x(x) {}
    __attribute__((noinline)) ~Thrower() noexcept(false) { if (armed) throw 2; }
};
__attribute__((noinline)) void raise(Thrower& t) { if (t.x) throw 1; }
__attribute__((noinline)) void unwind() { Thrower t(1); raise(t); }
void done() { std::_Exit(0); }

int main() {
    Base b(1);
    Derived d(1);
    through_base(b, 1, 1, 3, 3, 5);
    through_base(d, 2, 101, 202, 303, 9);
    assert(b.who() == 1 && d.who() == 2 && d.pw() == 8 && d.Base::who() == 1);
    assert(static_cast<Base&>(d).who() == 2 && static_cast<Pad&>(d).pw() == 8);
    assert(d + 1 == 101 && d(2) == 202 && d[3] == 303);
    assert(d.self().v == 10);
    Base& r = d;
    assert(r.self().v == 11);
    r.self().v = 20;
    assert(d.v == 20);
    Base* p = &d;
    assert(p->who() == 2 && (*p).who() == 2 && Derived(3).who() == 2);
    Leaf l;
    assert(final_who(l) == 3);
    Late late;
    assert(late.seen == 10 && late.id() == 11);
    Holder h;
    assert(h.go() == 212);

    int i = 3;
    assert(squares().a[5] == 25 && squares().a[i] == 9 && *(squares().a + 4) == 16);
    const int (&ref)[9] = squares().a;
    assert(ref[6] == 36);

    int caught = 0;
    try { unwind(); } catch (int e) { caught = e; }
    assert(caught == 1);
    std::set_terminate(done);
    armed = 1;
    try { unwind(); } catch (int) {}
    return 1;  // not reached
}
