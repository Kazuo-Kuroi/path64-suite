// Original regression: fold unsigned 64-bit operations on large constants as
// unsigned, although the loop optimizer makes the constants signed.
// PATH64_FLAGS: -O3
#include <cassert>

typedef unsigned long long u64;
#define BIG 18446744073709551556ULL
__attribute__((noinline)) u64 remainder() { u64 a = BIG, m = BIG+1; return a%m; }
__attribute__((noinline)) u64 both() { u64 a = BIG, m = BIG-7; return a/m*1000 + a%m; }
__attribute__((noinline)) u64 larger() { u64 a = BIG, b = 5; return a > b ? a : b; }
__attribute__((noinline)) u64 smaller() { u64 a = BIG, b = 5; return a < b ? a : b; }
__attribute__((noinline)) long long signed_remainder() { long long a = -60, m = -59; return a%m; }

int main() {
    assert(remainder() == BIG);
    assert(both() == 1007);
    assert(larger() == BIG);
    assert(smaller() == 5);
    assert(signed_remainder() == -1);
}
