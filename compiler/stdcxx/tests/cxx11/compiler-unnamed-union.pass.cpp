// Path64: A constructor initializes the members of an unnamed union or struct at
// their own offset.
#include <cassert>

struct Number {
    unsigned bits;
    union {
        unsigned long value;
        unsigned long *words;
    };
    Number(unsigned b, unsigned long v) : bits(b), value(v) {}
    Number(unsigned long *w, unsigned b) : bits(b), words(w) {}
};

struct Nested {
    int before;
    struct {
        int a;
        union { int b; float f; };
    };
    int after;
    Nested() : before(1), a(2), b(3), after(4) {}
};

int main() {
    Number n(7, 99);
    assert(n.bits == 7 && n.value == 99);
    unsigned long w[2] = {5, 6};
    Number p(w, 128);
    assert(p.bits == 128 && p.words[1] == 6);
    Nested x;
    assert(x.before == 1 && x.a == 2 && x.b == 3 && x.after == 4);
}
