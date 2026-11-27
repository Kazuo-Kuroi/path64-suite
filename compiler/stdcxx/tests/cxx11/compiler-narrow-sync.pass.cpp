#include <cassert>
#include <limits>

#define CHECK_SYNC(expression, expected, stored) \
    do { \
        const int result = (expression); \
        assert(result == (expected)); \
        assert(*value == (stored)); \
        assert(cells[0] == 17 && cells[2] == 43); \
    } while (false)

template<class T>
void check_unsigned() {
    const T maximum = std::numeric_limits<T>::max();
    volatile T cells[] = {17, maximum, 43};
    volatile T* value = cells + 1;

    CHECK_SYNC(__sync_fetch_and_add(value, 1), maximum, 0);
    CHECK_SYNC(__sync_fetch_and_sub(value, 1), 0, maximum);
    CHECK_SYNC(__sync_add_and_fetch(value, 2), 1, 1);
    CHECK_SYNC(__sync_sub_and_fetch(value, 2), maximum, maximum);

    *value = 0x36;
    CHECK_SYNC(__sync_fetch_and_and(value, 0x0f), 0x36, 0x06);
    CHECK_SYNC(__sync_fetch_and_or(value, 0x80), 0x06, 0x86);
    CHECK_SYNC(__sync_fetch_and_xor(value, 0x91), 0x86, 0x17);
    CHECK_SYNC(__sync_fetch_and_nand(value, 0x0f), 0x17, maximum - 7);
    CHECK_SYNC(__sync_and_and_fetch(value, 0x0f), 8, 8);
    CHECK_SYNC(__sync_or_and_fetch(value, 0x80), 0x88, 0x88);
    CHECK_SYNC(__sync_xor_and_fetch(value, 0x0f), 0x87, 0x87);
    CHECK_SYNC(__sync_nand_and_fetch(value, 0x87), maximum - 0x87, maximum - 0x87);

    *value = maximum;
    CHECK_SYNC(__sync_val_compare_and_swap(value, maximum, 2), maximum, 2);
    CHECK_SYNC(__sync_val_compare_and_swap(value, maximum, 3), 2, 2);
    CHECK_SYNC(__sync_bool_compare_and_swap(value, 2, 4), true, 4);
    CHECK_SYNC(__sync_bool_compare_and_swap(value, 2, 5), false, 4);
    CHECK_SYNC(__sync_lock_test_and_set(value, maximum), 4, maximum);
    __sync_lock_release(value);
    assert(*value == 0 && cells[0] == 17 && cells[2] == 43);

    // An unused result still requires an access of the same width.
    *value = maximum;
    __sync_fetch_and_add(value, 1);
    assert(*value == 0 && cells[0] == 17 && cells[2] == 43);
    __sync_val_compare_and_swap(value, 0, 1);
    assert(*value == 1 && cells[0] == 17 && cells[2] == 43);
}

template<class T>
void check_signed() {
    const T lowest = std::numeric_limits<T>::min();
    const T highest = std::numeric_limits<T>::max();
    volatile T cells[] = {17, lowest, 43};
    volatile T* value = cells + 1;

    CHECK_SYNC(__sync_fetch_and_add(value, -1), lowest, highest);
    CHECK_SYNC(__sync_add_and_fetch(value, 1), lowest, lowest);
    CHECK_SYNC(__sync_fetch_and_or(value, 1), lowest, lowest + 1);
    CHECK_SYNC(__sync_xor_and_fetch(value, 2), lowest + 3, lowest + 3);
    CHECK_SYNC(__sync_val_compare_and_swap(value, lowest + 3, -7), lowest + 3, -7);
    CHECK_SYNC(__sync_lock_test_and_set(value, 0), -7, 0);
}

int main() {
    check_unsigned<unsigned char>();
    check_unsigned<unsigned short>();
    check_signed<signed char>();
    check_signed<short>();
}
