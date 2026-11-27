#include <cassert>
#include <cstdint>

static int order_calls;

int next_order() {
    ++order_calls;
    return __ATOMIC_SEQ_CST;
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
