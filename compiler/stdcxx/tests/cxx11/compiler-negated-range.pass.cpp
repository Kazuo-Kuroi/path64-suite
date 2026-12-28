// Range checks of a negated unsigned value.  -x <= 100 holds for 0 and for the 100
// largest values; the front end lost that when it combined two such checks.

#include <cassert>

#define N __attribute__((noinline))

N bool both(unsigned x) { return 100 >= -x && x < -3u; }
N bool swapped(unsigned x) { return x < -3u && 100 >= -x; }
N bool either(unsigned x) { return -x > 100 || x == -5u; }
N bool wide(unsigned long x) { return -x >= 2 && -x <= 9 && x != -4ul; }

int main()
{
    for (int i = -300; i < 300; i++) {
        volatile unsigned x = i;
        volatile unsigned minus = 0u - x;
        volatile unsigned long y = (long)i;
        const bool low = minus <= 100;
        const bool below = x < 4294967293u;
        assert(both(x) == (low & below));
        assert(swapped(x) == (low & below));
        assert(either(x) == (!low | (i == -5)));
        assert(wide(y) == (i <= -2 && i >= -9 && i != -4));
    }
    return 0;
}
