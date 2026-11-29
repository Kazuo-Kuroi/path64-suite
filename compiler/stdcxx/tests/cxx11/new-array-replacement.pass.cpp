// UNSUPPORTED: c++98, c++03
#include <cassert>
#include <cstdlib>
#include <memory>
#include <new>

static unsigned array_allocations;
static unsigned array_deletions;
static unsigned nothrow_deletions;
static unsigned scalar_allocations;
static bool fail_allocation;

void* operator new(std::size_t bytes) {
    ++scalar_allocations;
    if (!fail_allocation) {
        if (void* pointer = std::malloc(bytes ? bytes : 1))
            return pointer;
    }
    throw std::bad_alloc();
}

void* operator new[](std::size_t bytes) {
    ++array_allocations;
    if (!fail_allocation) {
        if (void* pointer = std::malloc(bytes ? bytes : 1))
            return pointer;
    }
    throw std::bad_alloc();
}

void operator delete[](void* pointer) noexcept {
    ++array_deletions;
    std::free(pointer);
}

void operator delete[](void* pointer, const std::nothrow_t&) noexcept {
    ++nothrow_deletions;
    ::operator delete[](pointer);
}

int main() {
    // This pulls the library allocator into a static link even when the
    // executable provides a replacement for a default operator beside it.
    std::allocator<int> allocator;
    int* scalar = allocator.allocate(1);
    allocator.deallocate(scalar, 1);
    const unsigned prior_scalar_allocations = scalar_allocations;
    void* single = ::operator new(32, std::nothrow);
    assert(single && scalar_allocations == prior_scalar_allocations + 1);
    ::operator delete(single);

    void* array = ::operator new[](32, std::nothrow);
    assert(array && array_allocations == 1);
    ::operator delete[](array, std::nothrow);
    assert(nothrow_deletions == 1 && array_deletions == 1);

    fail_allocation = true;
    assert(::operator new(32, std::nothrow) == nullptr);
    assert(scalar_allocations == prior_scalar_allocations + 2);
    assert(::operator new[](32, std::nothrow) == nullptr);
    assert(array_allocations == 2 && array_deletions == 1);
}
