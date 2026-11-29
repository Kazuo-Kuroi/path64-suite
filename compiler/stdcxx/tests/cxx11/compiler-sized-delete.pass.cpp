// UNSUPPORTED: c++98, c++03
// PATH64_FLAGS: -fsized-deallocation
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <new>

#if !defined(__cpp_sized_deallocation)
#  error "sized deallocation was not enabled"
#endif

static void* volatile allocation;
static void* volatile live;
static std::size_t allocation_size;
static std::size_t scalar_size, array_size, class_size;
static unsigned constructors;
static unsigned destructors;
static const char* previous_element;

void* operator new(std::size_t size) {
    void* ptr = std::malloc(size ? size : 1);
    if (!ptr) throw std::bad_alloc();
    allocation = ptr;
    allocation_size = size;
    return ptr;
}

void* operator new[](std::size_t size) {
    return ::operator new(size);
}

void operator delete(void* ptr, std::size_t size) noexcept {
    assert(ptr == allocation);
    scalar_size = size;
    std::free(ptr);
}

void operator delete[](void* ptr, std::size_t size) noexcept {
    assert(ptr == allocation);
    array_size = size;
    std::free(ptr);
}

struct alignas(16) Element {
    Element() { ++constructors; }
    ~Element() {
        const char* current = reinterpret_cast<const char*>(this);
        if (previous_element)
            assert(current + sizeof(Element) == previous_element);
        previous_element = current;
        ++destructors;
    }
};

struct Trivial {
    int value;
    static void operator delete[](void* ptr, std::size_t size) noexcept {
        assert(ptr == allocation);
        class_size = size;
        std::free(ptr);
    }
};

struct Base {
    virtual ~Base() {}
};

struct Derived : Base {
    long payload[5];
};

int main() {
    int* scalar = new int;
    live = scalar;
    delete scalar;
    assert(scalar_size == sizeof(int));

    volatile int length = 3;
    Element* elements = new Element[length];
    live = elements;
    assert(static_cast<char*>(static_cast<void*>(elements)) -
           static_cast<char*>(allocation) == alignof(Element));
    delete[] elements;
    assert(destructors == 3);
    assert(constructors == 3);
    assert(previous_element == reinterpret_cast<const char*>(elements));
    assert(array_size == allocation_size);
    assert(array_size == 3 * sizeof(Element) + alignof(Element));

    previous_element = nullptr;
    Element (*matrix)[2] = new Element[length][2];
    live = matrix;
    delete[] matrix;
    assert(constructors == 9 && destructors == 9);
    assert(array_size == allocation_size);
    assert(array_size == 6 * sizeof(Element) + alignof(Element));

    Trivial* trivial = new Trivial[length];
    live = trivial;
    delete[] trivial;
    assert(class_size == allocation_size);
    assert(class_size == 3 * sizeof(Trivial) + sizeof(std::size_t));

    Base* base = new Derived;
    live = base;
    delete base;
    assert(scalar_size == sizeof(Derived));
}
