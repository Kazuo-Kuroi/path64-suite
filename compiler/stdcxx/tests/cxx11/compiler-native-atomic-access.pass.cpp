#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>

static int order_calls;

int next_order() {
    ++order_calls;
    return __ATOMIC_SEQ_CST;
}

void check_flags() {
    unsigned char cells[] = {17, 0, 43};
    void* flag = cells + 1;
    assert(!__atomic_test_and_set(flag, __ATOMIC_RELAXED));
    assert(__atomic_test_and_set(flag, __ATOMIC_ACQUIRE));
    __atomic_clear(flag, __ATOMIC_RELEASE);
    assert(cells[1] == 0);
    const int calls_before = order_calls;
    (void)__atomic_test_and_set(flag, next_order());
    assert(cells[1] != 0);
    __atomic_clear(flag, next_order());
    assert(order_calls == calls_before + 2);
    assert(cells[0] == 17 && cells[1] == 0 && cells[2] == 43);
}

void check_lock_free() {
    static_assert(__atomic_always_lock_free(1, nullptr), "byte atomics");
    static_assert(__atomic_always_lock_free(8, nullptr), "x86-64 word atomics");
    assert(__atomic_always_lock_free(4, nullptr));
    assert(!__atomic_always_lock_free(3, nullptr));
#ifdef __PATHCC__
    // Host Clang can defer these runtime queries to its external libatomic.
    alignas(8) unsigned char bytes[16] = {};
    for (volatile std::size_t size = 0; size <= 16; ++size) {
        const bool supported = size == 1 || size == 2 || size == 4 || size == 8;
        assert(__atomic_is_lock_free(size, nullptr) == supported);
        assert(__atomic_is_lock_free(size, bytes) == supported);
        assert(__atomic_is_lock_free(size, bytes + 1) == (size == 1));
        assert(__c11_atomic_is_lock_free(size) == supported);
    }
    volatile std::size_t large = (std::size_t(1) << 32) + 1;
    assert(!__atomic_is_lock_free(large, bytes));
#endif
}

void check_pointer_arithmetic() {
    struct Row { int data[3]; } rows[6];
    Row* start = rows + 2;
    Row* cursor = start;
    const auto address = reinterpret_cast<std::uintptr_t>(start);

    assert(__atomic_fetch_add(&cursor, 1, __ATOMIC_RELAXED) == start);
    assert(reinterpret_cast<std::uintptr_t>(cursor) == address + 1);
    assert(__atomic_sub_fetch(&cursor, 1, __ATOMIC_ACQ_REL) == start);
    assert(__atomic_add_fetch(&cursor, sizeof(Row), __ATOMIC_RELEASE) == start + 1);
    assert(__atomic_fetch_sub(&cursor, sizeof(Row), __ATOMIC_ACQUIRE) == start + 1);
    assert(cursor == start);

#ifdef __clang__
    _Atomic(Row*) c11;
    __c11_atomic_init(&c11, start);
    std::ptrdiff_t step = -2;
    assert(__c11_atomic_fetch_add(&c11, step++, __ATOMIC_RELAXED) == start);
    assert(step == -1 && __c11_atomic_load(&c11, __ATOMIC_ACQUIRE) == rows);
    (void)__c11_atomic_fetch_sub(&c11, step, __ATOMIC_RELEASE);
    assert(__c11_atomic_load(&c11, __ATOMIC_RELAXED) == rows + 1);
#endif

    volatile std::atomic<Row*> library(start);
    assert(library.fetch_add(2, std::memory_order_relaxed) == start);
    assert(library.fetch_sub(-1, std::memory_order_release) == rows + 4);
    assert(library.fetch_sub(3, std::memory_order_acq_rel) == rows + 5);
    assert(library.load() == start);
    // An even stride wraps this delta to zero in pointer-width arithmetic.
    assert(library.fetch_sub(std::numeric_limits<std::ptrdiff_t>::min()) == start);
    assert(library.load() == start);
}


template<class T>
int change_input(T& input, T value) {
    ++order_calls;
    input = value;
    return __ATOMIC_RELEASE;
}

template<class T>
void check_integral(T first, T second) {
    volatile T cells[] = {17, 0, 43};
    volatile T* value = cells + 1;

    __atomic_store_n(value, first, __ATOMIC_RELAXED);
    assert(__atomic_load_n(value, __ATOMIC_RELAXED) == first);
    __atomic_store_n(value, second, __ATOMIC_RELEASE);
    assert(__atomic_load_n(value, __ATOMIC_ACQUIRE) == second);
    __atomic_store_n(value, first, __ATOMIC_SEQ_CST);
    assert(__atomic_load_n(value, __ATOMIC_SEQ_CST) == first);
    assert(__atomic_exchange_n(value, second, __ATOMIC_ACQ_REL) == first);
    assert(__atomic_load_n(value, __ATOMIC_RELAXED) == second);
    assert(cells[0] == 17 && cells[2] == 43);

    __atomic_store_n(value, 2, __ATOMIC_RELAXED);
    assert(__atomic_fetch_add(value, 7, __ATOMIC_RELAXED) == 2);
    assert(__atomic_sub_fetch(value, 4, __ATOMIC_RELEASE) == 5);
    assert(__atomic_fetch_or(value, 0x12, __ATOMIC_ACQUIRE) == 5);
    assert(__atomic_xor_fetch(value, 1, __ATOMIC_ACQ_REL) == 0x16);
    assert(__atomic_and_fetch(value, 7, __ATOMIC_SEQ_CST) == 6);
    assert(__atomic_fetch_nand(value, 2, __ATOMIC_RELAXED) == 6);
    (void)__atomic_fetch_xor(value, 3, __ATOMIC_RELAXED);
    assert(__atomic_load_n(value, __ATOMIC_RELAXED) == (T)~1);
    assert(cells[0] == 17 && cells[2] == 43);

    T input = first;
    T output = 0;
    const int calls_before = order_calls;
    __atomic_store(value, &input, change_input(input, second));
    assert(order_calls == calls_before + 1);
    __atomic_load(value, &output, __ATOMIC_ACQUIRE);
    assert(output == second);
    input = first;
    __atomic_exchange(value, &input, &output, __ATOMIC_SEQ_CST);
    assert(output == second && __atomic_load_n(value, __ATOMIC_RELAXED) == first);
    (void)__atomic_load_n(value, __ATOMIC_RELAXED);
    (void)__atomic_exchange_n(value, second, __ATOMIC_RELAXED);
    assert(__atomic_load_n(value, __ATOMIC_RELAXED) == second);
    assert(cells[0] == 17 && cells[2] == 43);

    T expected = first;
    assert(!__atomic_compare_exchange_n(value, &expected, first, false,
                                        __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE));
    assert(expected == second && __atomic_load_n(value, __ATOMIC_RELAXED) == second);
    assert(__atomic_compare_exchange_n(value, &expected, first, false,
                                       __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));
    assert(expected == second && __atomic_load_n(value, __ATOMIC_RELAXED) == first);
    (void)__atomic_compare_exchange(value, &expected, &input, true,
                                    __ATOMIC_SEQ_CST, next_order());
    assert(expected == first && __atomic_load_n(value, __ATOMIC_RELAXED) == first);
    assert(order_calls == calls_before + 2);
    assert(cells[0] == 17 && cells[2] == 43);
}

int main() {
    check_flags();
    check_lock_free();
    check_pointer_arithmetic();
    check_integral<std::uint8_t>(0xf1, 0x82);
    check_integral<std::int16_t>(-31000, 29000);
    check_integral<std::uint32_t>(0xf1020304, 0x81234567);
    check_integral<std::uint64_t>(0xf102030408765432ULL, 0x8123456789abcdefULL);

    int first = 1, second = 2;
    int* slot = &first;
    __atomic_store_n(&slot, &second, __ATOMIC_RELEASE);
    assert(__atomic_load_n(&slot, __ATOMIC_ACQUIRE) == &second);
    assert(__atomic_exchange_n(&slot, &first, __ATOMIC_SEQ_CST) == &second);
    assert(slot == &first);
    int* expected = &second;
    assert(!__atomic_compare_exchange_n(&slot, &expected, &second, false,
                                        __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));
    assert(expected == &first && slot == &first);
    assert(__atomic_compare_exchange_n(&slot, &expected, &second, false,
                                       __ATOMIC_SEQ_CST, __ATOMIC_ACQUIRE));
    assert(expected == &first && slot == &second);

    const int calls_before = order_calls;
    __atomic_thread_fence(next_order());
    __atomic_signal_fence(next_order());
    __atomic_thread_fence(__ATOMIC_ACQ_REL);
    __atomic_signal_fence(__ATOMIC_SEQ_CST);
    assert(order_calls == calls_before + 2);

#ifdef __clang__
    _Atomic(unsigned short) atomic;
    __c11_atomic_init(&atomic, 0x8123);
    assert(__c11_atomic_load(&atomic, __ATOMIC_RELAXED) == 0x8123);
    __c11_atomic_store(&atomic, 0xe231, __ATOMIC_RELEASE);
    assert(__c11_atomic_load(&atomic, __ATOMIC_ACQUIRE) == 0xe231);
    assert(__c11_atomic_exchange(&atomic, 0x8132, __ATOMIC_SEQ_CST) == 0xe231);
    assert(__c11_atomic_load(&atomic, __ATOMIC_RELAXED) == 0x8132);
    assert(__c11_atomic_fetch_and(&atomic, 0xff, __ATOMIC_ACQUIRE) == 0x8132);
    assert(__c11_atomic_fetch_add(&atomic, 1, __ATOMIC_RELAXED) == 0x32);
    assert(__c11_atomic_load(&atomic, __ATOMIC_RELAXED) == 0x33);
    unsigned short compare = 0x8132;
    assert(!__c11_atomic_compare_exchange_weak(&atomic, &compare, 0,
                                               __ATOMIC_RELAXED, __ATOMIC_RELAXED));
    assert(compare == 0x33);
    assert(__c11_atomic_compare_exchange_strong(&atomic, &compare, 0xa012,
                                                __ATOMIC_SEQ_CST, __ATOMIC_RELAXED));
    assert(compare == 0x33 && __c11_atomic_load(&atomic, __ATOMIC_RELAXED) == 0xa012);
#endif
}
