// Template members declared inline only where they are defined, outside the
// class, are inlined; that must not change which definition is used.
#include <cassert>

template<class T> struct Box {
    T v;
    T get() const;
    T slow() const;
    static int& count();
    int bump();
};
template<class T> inline T Box<T>::get() const { return v; }
template<class T> T Box<T>::slow() const { return v + 1; }
template<class T> inline int& Box<T>::count() { static int n = 0; return n; }
template<class T> inline int Box<T>::bump() { return ++count(); }
template<class T> inline T factorial(T n) { return n < 2 ? 1 : n * factorial(n - 1); }

template<> inline long Box<long>::get() const { return v + 100; }
extern template struct Box<short>;
template struct Box<short>;

int main()
{
    Box<int> i = { 5 };
    Box<long> l = { 1 };
    Box<short> s = { 7 };
    int (Box<int>::*bump)() = &Box<int>::bump;
    i.bump();
    assert((i.*bump)() == 2 && Box<int>::count() == 2);
    assert(Box<long>::count() == 0);
    assert(i.get() == 5 && i.slow() == 6);
    assert(l.get() == 101 && l.slow() == 2);
    assert(s.get() == 7 && s.slow() == 8);
    assert(factorial(5) == 120);
    return 0;
}
