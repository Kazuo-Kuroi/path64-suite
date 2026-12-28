// Path64: A call through a pointer whose type was first seen while the classes in
// it were incomplete passes and returns them by address where needed.
#include <cassert>

struct Object;
template <class T> struct Handle;
typedef Object (*Make)();
typedef int (*Take)(int, Object, Handle<int>, double);
struct Maker {
    Object (*make)(Handle<int>);
    Handle<int> (Maker::*wrap)(Object, int);
    Handle<int> do_wrap(Object, int);
    virtual Object create(int);
    virtual ~Maker() {}
};
extern Make makers[1];
extern Take taker;

struct Object {
    int v[3];
    Object *self;
    explicit Object(int k) : self(this) { v[0] = k; v[1] = k + 1; v[2] = k + 2; }
    Object(const Object &o) : self(this) {
        for (int i = 0; i < 3; ++i) v[i] = o.v[i];
    }
    ~Object() { assert(self == this); }
};
template <class T> struct Handle {
    T value;
    explicit Handle(T v) : value(v) {}
    Handle(const Handle &h) : value(h.value) {}
    ~Handle() {}
};

Object one() { return Object(1); }
int sum(int a, Object o, Handle<int> h, double d) {
    return a + o.v[1] * 10 + h.value * 100 + int(d) * 1000;
}
Object from(Handle<int> h) { return Object(h.value); }
Make makers[1] = {one};
Take taker = sum;
Handle<int> Maker::do_wrap(Object o, int k) { return Handle<int>(o.v[2] + k); }
Object Maker::create(int k) { return Object(k); }

int main() {
    Object a = makers[0]();
    assert(a.v[2] == 3);
    assert(taker(1, Object(1), Handle<int>(3), 4.5) == 4321);
    Maker m, *p = &m;
    m.make = from;
    m.wrap = &Maker::do_wrap;
    Object b = m.make(Handle<int>(6));
    assert(b.v[1] == 7);
    assert((p->*(p->wrap))(Object(1), 10).value == 13);
    Object made = p->create(5);
    assert(made.v[0] == 5);
}
