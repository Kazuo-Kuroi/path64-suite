// Original regression for deallocation after exceptions from new and delete[].
// UNSUPPORTED: c++98, c++03
#include <cassert>
#include <cstdlib>
#include <exception>
#include <new>
#include <sys/wait.h>
#include <unistd.h>

static void* allocated;
static std::size_t bytes;
static int released, tag_calls, tag_value = 27;
static bool fail_allocation;

static void* allocate(std::size_t n) {
    assert(!allocated);
    if (fail_allocation) throw std::bad_alloc();
    bytes = n;
    allocated = std::malloc(n);
    if (!allocated) throw std::bad_alloc();
    return allocated;
}
static void release(void* p) {
    assert(p == allocated);
    std::free(p);
    allocated = nullptr;
    ++released;
}
static int tag() { ++tag_calls; return tag_value; }
static int fail_argument() { throw 6; }

struct Scalar {
    Scalar(int value) { tag_value = -1; throw value; }
    static void* operator new(std::size_t n) { return allocate(n); }
    static void operator delete(void* p, std::size_t n) noexcept {
        assert(n == bytes);
        release(p);
    }
    static void* operator new(std::size_t n, int value) {
        assert(value == 27);
        return allocate(n);
    }
    static void operator delete(void* p, int value) noexcept {
        assert(value == 27);
        release(p);
    }
    static void* operator new(std::size_t, const std::nothrow_t&) noexcept {
        return nullptr;
    }
    static void operator delete(void* p, const std::nothrow_t&) noexcept {
        release(p);
    }
};

static int constructed, destroyed, order[8], fail, fail_again;

template<bool Sized> struct Storage;
template<> struct Storage<true> {
    static void operator delete[](void* p, std::size_t n) noexcept {
        assert(n == bytes);
        release(p);
    }
};
template<> struct Storage<false> {
    static void operator delete[](void* p) noexcept { release(p); }
};

template<bool Sized> struct Element : Storage<Sized> {
    int id;
    Element() : id(++constructed) {}
    ~Element() noexcept(false) {
        order[destroyed++] = id;
        if (id == fail || id == fail_again) throw id;
    }
    static void* operator new[](std::size_t n) { return allocate(n); }
};

static void check_scalar() {
    fail_allocation = true;
    try { new Scalar(5); assert(false); }
    catch (const std::bad_alloc&) {}
    fail_allocation = false;
    assert(!allocated && released == 0);
    assert(new (std::nothrow) Scalar(fail_argument()) == nullptr);
    assert(!allocated && released == 0);

    try { new Scalar(fail_argument()); assert(false); }
    catch (int value) { assert(value == 6); }
    assert(released == 1 && !allocated);
    try { new (tag()) Scalar(7); assert(false); }
    catch (int value) { assert(value == 7); }
    assert(released == 2 && !allocated && tag_calls == 1 && tag_value == -1);
}

template<bool Sized> static void check_array(int throwing_element) {
    constructed = destroyed = 0;
    fail = throwing_element;
    const int before = released;
    volatile int rows = 2;
    Element<Sized> (*array)[2] = new Element<Sized>[rows][2];
    try {
        delete[] array;
        assert(!fail);
    } catch (int value) {
        assert(value == fail);
    }
    assert(constructed == 4 && destroyed == 4 && released == before + 1 && !allocated);
    for (int i = 0; i < 4; ++i) assert(order[i] == 4 - i);
}

static void terminated() { ::_exit(86); }

int main() {
    check_scalar();
    check_array<true>(4);
    check_array<false>(3);
    check_array<true>(1);
    check_array<false>(0);

    pid_t child = fork();
    assert(child >= 0);
    if (!child) {
        std::set_terminate(terminated);
        constructed = destroyed = 0;
        fail = 3;
        fail_again = 2;
        try { delete[] (new Element<false>[3]); }
        catch (...) { ::_exit(87); }
        ::_exit(88);
    }
    int status;
    assert(waitpid(child, &status, 0) == child);
    assert(WIFEXITED(status) && WEXITSTATUS(status) == 86);
}
