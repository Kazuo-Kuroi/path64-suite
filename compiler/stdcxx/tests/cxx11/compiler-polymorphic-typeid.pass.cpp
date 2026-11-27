#include <cassert>
#include <typeinfo>

struct First { virtual ~First() {} };
struct Base { virtual ~Base() {} };
struct Derived : First, Base {};

static int evaluations;

__attribute__((noinline))
const std::type_info& runtime_type(const Base& base) {
    return typeid(base);
}

__attribute__((noinline))
Base* evaluate_pointer(Base* value) {
    ++evaluations;
    return value;
}

__attribute__((noinline))
Base& evaluate_reference(Base& value) {
    ++evaluations;
    return value;
}

int evaluate_int() {
    ++evaluations;
    return 0;
}

int main() {
    Derived derived;
    Base plain;
    assert(runtime_type(derived) == typeid(Derived));
    assert(runtime_type(plain) == typeid(Base));

    assert(typeid(*evaluate_pointer(&derived)) == typeid(Derived));
    assert(evaluations == 1);
    try {
        (void)typeid((*evaluate_pointer(nullptr)));
        assert(false);
    } catch (const std::bad_typeid&) {
        assert(evaluations == 2);
    }

    assert(typeid(evaluate_reference(derived)) == typeid(Derived));
    assert(evaluations == 3);
    assert(typeid(static_cast<Base&&>(derived)) == typeid(Derived));
    const int value = 0;
    assert(typeid(value) == typeid(int));
    assert(typeid(evaluate_int()) == typeid(int));
    assert(evaluations == 3);
}
