// Path64: A floating-point number or a class object stored in a bit-field is
// converted to the declared type of the bit-field first, not to a narrower one.
#include <cassert>

struct Fields {
    int k : 9;
    long long a : 24;
    unsigned long long b : 16;
    long long c : 32;
    long long d : 40;
};
struct Number {
    double v;
    operator long long() const { return (long long)v; }
    operator int() const { return -1; }
};
struct Holder {
    long long a : 24;
    Holder(double v) : a(v) {}
};
template <class T> long long store(T v) {
    Fields f = {1, 0, 0, 0, 0};
    return f.a = v;
}

int main() {
    volatile float big = 5712920576.0f;    // 0x15484C800
    volatile double wide = 5712921611.75, small = -1234.5;
    Fields f = {1, 2, 3, 4, 5};
    f.a = big;
    f.b = big;
    f.c = big;
    f.d = big;
    assert(f.a == (long long)big << 40 >> 40);
    assert(f.b == ((unsigned long long)big & 0xffff));
    assert(f.c == (long long)big << 32 >> 32);
    assert(f.d == (long long)big);
    assert((f.a = wide) == (long long)wide << 40 >> 40);
    f.a = 7;
    f.a += wide;
    assert(f.a == (long long)(7 + wide) << 40 >> 40);
    f.a = small;
    assert(f.a == -1234);
    Number n = {wide};
    f.a = n;
    assert(f.a == (long long)wide << 40 >> 40);
    assert(Holder(wide).a == (long long)wide << 40 >> 40);
    assert(store(wide) == (long long)wide << 40 >> 40);
    assert(f.k == 1);
}
