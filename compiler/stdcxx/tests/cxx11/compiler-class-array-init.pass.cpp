// Original regression for class-array construction and unwind.
// UNSUPPORTED: c++98, c++03
#include <cassert>
#include <cstdlib>
#include <exception>
#include <new>
#include <sys/wait.h>
#include <unistd.h>

static int events[32], event_count, attempts, fail_element, fail_argument;
static int placement_value, placement_evaluations;
static bool fail_allocation;
static void* allocation;
static std::size_t allocation_size;

static void record(int event) {
    assert(event_count < 32);
    events[event_count++] = event;
}

struct Argument {
    Argument() {
        record(100);
        if (attempts + 1 == fail_argument) throw fail_argument;
    }
    ~Argument() { record(-100); }
};

struct Element {
    int id, value;
    Element(const Argument& = Argument()) : id(++attempts), value(42) {
        record(id);
        if (id == fail_element) throw id;
    }
    Element(int v) : id(++attempts), value(v) {
        placement_value = -1;
        record(id);
        if (id == fail_element) throw id;
    }
    ~Element() { record(-id); }

    static void* operator new[](std::size_t size) {
        record(200);
        if (fail_allocation) throw std::bad_alloc();
        allocation_size = size;
        allocation = std::malloc(size);
        if (!allocation) throw std::bad_alloc();
        return allocation;
    }
    static void operator delete[](void* p, std::size_t size) noexcept {
        assert(p == allocation && size == allocation_size);
        record(-200);
        std::free(p);
        allocation = nullptr;
    }
    static void* operator new[](std::size_t size, int tag) noexcept {
        assert(tag == 27);
        record(201);
        allocation = fail_allocation ? nullptr : std::malloc(size);
        return allocation;
    }
    static void operator delete[](void* p, int tag) noexcept {
        assert(p == allocation && tag == 27);
        record(-201);
        std::free(p);
        allocation = nullptr;
    }
};

static int placement_tag() {
    ++placement_evaluations;
    return placement_value;
}

static void reset() {
    assert(!allocation);
    event_count = attempts = fail_element = fail_argument = 0;
    placement_value = 27;
    placement_evaluations = 0;
    fail_allocation = false;
}

template<std::size_t N>
static void expect_events(const int (&expected)[N]) {
    assert(event_count == N);
    for (std::size_t i = 0; i < N; ++i) assert(events[i] == expected[i]);
}

// Keep the allocation in a separate function so cleanup must also work
// when the handler is in the caller.
static Element* make_elements(int n) {
    return new Element[n]{{7}, {8}};
}

static Element* make_default_elements(int n) { return new Element[n]; }

static void check_unbraced_arrays() {
    reset();
    volatile int count = 2;
    Element* values = make_default_elements(count);
    assert(values[0].value == 42 && values[1].value == 42);
    delete[] values;
    const int success[] = {200, 100, 1, -100, 100, 2, -100, -2, -1, -200};
    expect_events(success);

    reset();
    fail_element = 2;
    try { make_default_elements(count); assert(false); }
    catch (int n) { assert(n == 2); }
    const int failed_default[] = {200, 100, 1, -100, 100, 2, -100, -1, -200};
    expect_events(failed_default);

    reset();
    fail_element = 3;
    try { new Element[count][2](); assert(false); }
    catch (int n) { assert(n == 3); }
    const int failed_matrix[] = {200, 100, 1, -100, 100, 2, -100, 100, 3, -100, -2, -1, -200};
    expect_events(failed_matrix);

    reset();
    fail_argument = 2;
    try { new (placement_tag()) Element[count](); assert(false); }
    catch (int n) { assert(n == 2); }
    assert(placement_evaluations == 1);
    const int failed_placement[] = {201, 100, 1, -100, 100, -1, -201};
    expect_events(failed_placement);
}

struct Aggregate { int value; };
static Aggregate make_aggregate() { return Aggregate{7}; }

struct ThrowingDestructor {
    ThrowingDestructor() { throw 42; }
    ThrowingDestructor(int) {}
    ~ThrowingDestructor() noexcept(false) { throw 99; }
};

static void terminated() { ::_exit(86); }

static void check_unwinding_destructor() {
    pid_t child = fork();
    assert(child >= 0);
    if (!child) {
        std::set_terminate(terminated);
        volatile int count = 2;
        try { new ThrowingDestructor[count]{{1}}; }
        catch (...) { ::_exit(87); }
        ::_exit(88);
    }
    int status;
    assert(waitpid(child, &status, 0) == child);
    assert(WIFEXITED(status) && WEXITSTATUS(status) == 86);
}

int main() {
    volatile int count = 4;
    Element* values = make_elements(count);
    assert(values[0].value == 7 && values[1].value == 8);
    assert(values[2].value == 42 && values[3].value == 42);
    delete[] values;
    const int success[] = {200, 1, 2, 100, 3, -100, 100, 4, -100, -4, -3, -2, -1, -200};
    expect_events(success);

    reset();
    fail_element = 4;
    try { make_elements(count); assert(false); }
    catch (int n) { assert(n == 4); }
    const int failed_tail[] = {200, 1, 2, 100, 3, -100, 100, 4, -100, -3, -2, -1, -200};
    expect_events(failed_tail);

    reset();
    fail_argument = 4;
    try { make_elements(count); assert(false); }
    catch (int n) { assert(n == 4); }
    const int failed_argument[] = {200, 1, 2, 100, 3, -100, 100, -3, -2, -1, -200};
    expect_events(failed_argument);

    reset();
    fail_element = 2;
    try { make_elements(count); assert(false); }
    catch (int n) { assert(n == 2); }
    const int failed_prefix[] = {200, 1, 2, -1, -200};
    expect_events(failed_prefix);

    reset();
    fail_element = 2;
    try { new (placement_tag()) Element[count]{{7}}; assert(false); }
    catch (int n) { assert(n == 2); }
    assert(placement_evaluations == 1 && placement_value == -1);
    const int failed_placement[] = {201, 1, 100, 2, -100, -1, -201};
    expect_events(failed_placement);

    reset();
    fail_allocation = true;
    assert(new (placement_tag()) Element[count]{} == nullptr);
    assert(placement_evaluations == 1);
    const int null_allocation[] = {201};
    expect_events(null_allocation);

    reset();
    volatile int rows = 2;
    Element (*matrix)[2] = new Element[rows][2]{{{7}}};
    assert(matrix[0][0].value == 7 && matrix[0][1].value == 42);
    assert(matrix[1][0].value == 42 && matrix[1][1].value == 42);
    delete[] matrix;
    const int matrix_events[] = {200, 1, 100, 2, -100, 100, 3, -100, 100, 4, -100,
                                 -4, -3, -2, -1, -200};
    expect_events(matrix_events);

    reset();
    fail_element = 4;
    try { new Element[rows][2]{{{7}}}; assert(false); }
    catch (int n) { assert(n == 4); }
    const int failed_matrix[] = {200, 1, 100, 2, -100, 100, 3, -100, 100, 4, -100,
                                 -3, -2, -1, -200};
    expect_events(failed_matrix);

    reset();
    volatile int zero = 0;
    values = new Element[zero]{};
    delete[] values;
    const int empty[] = {200, -200};
    expect_events(empty);

    Aggregate* aggregates = new Aggregate[count]{make_aggregate()};
    assert(aggregates[0].value == 7 && aggregates[1].value == 0 && aggregates[3].value == 0);
    delete[] aggregates;
    check_unwinding_destructor();
    check_unbraced_arrays();
}
