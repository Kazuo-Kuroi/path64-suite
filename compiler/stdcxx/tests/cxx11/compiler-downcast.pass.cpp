// Path64: A cast from a base to a derived class subtracts the base's offset, for
// pointers (but not a null one) and for references.
#include <cassert>

struct First { int first; };
struct Second { int second; };
struct Derived : First, Second { int own; };
struct Prefix { virtual ~Prefix() {} long prefix; };
struct Most : Prefix, Derived { int last; };

Derived *down(Second *p) { return static_cast<Derived *>(p); }
Derived &down(Second &r) { return static_cast<Derived &>(r); }
const Most &most(const Second &r) { return static_cast<const Most &>(r); }
Most *most(Derived *p) { return static_cast<Most *>(p); }
Derived *c_style(Second *p) { return (Derived *)p; }

int calls;
Second *next(Second *p) { ++calls; return p; }

int main() {
    Most m;
    m.first = 1; m.second = 2; m.own = 3; m.last = 4;
    Second *p = &m;
    Second &r = m;
    assert(down(p) == &m && down(p)->own == 3 && c_style(p)->first == 1);
    assert(&down(r) == &m && down(r).own == 3);
    assert(&most(r) == &m && most(r).last == 4);
    assert(most(static_cast<Derived *>(&m))->last == 4);
    assert(down(static_cast<Second *>(0)) == 0 && c_style(0) == 0);
    assert(static_cast<Most *>(static_cast<Derived *>(0)) == 0);
    static_cast<Most &>(r).last = 9;
    assert(m.last == 9);
    assert(static_cast<Most *>(next(p))->last == 9 && calls == 1);
}
