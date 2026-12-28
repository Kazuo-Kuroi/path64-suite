// A vectorized choice between two equal constants.  The compiler stopped when
// it replaced the vector by the scalar constant.

#include <cassert>

double from[80], to[80];

__attribute__((noinline)) void choose(int n)
{
    for (int i = 0; i < n; i++) {
        double v = (1.0 - 1.0);
        if (from[i + 1] >= v) v = (v + (v + v));
        to[i + 1] = (0.0 + v);
    }
}

int main()
{
    for (int n = 0; n < 79; n++) {
        for (int i = 0; i < 80; i++) { from[i] = i - 40; to[i] = 9; }
        choose(n);
        for (int i = 0; i < 80; i++) assert(to[i] == (i >= 1 && i <= n ? 0 : 9));
    }
    return 0;
}
