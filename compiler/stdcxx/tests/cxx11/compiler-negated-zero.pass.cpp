// (float)-x is 0.0, not -0.0, if x is an integer and 0.

#include <cassert>
#include <cstring>

__attribute__((noinline)) float ll(long long x) { return (float)-x; }
__attribute__((noinline)) float i(int x) { return (float)-x; }
__attribute__((noinline)) float d(double x) { return (float)-x; }

bool minus(float f) { unsigned u; std::memcpy(&u, &f, 4); return u >> 31; }

int main()
{
    assert(!minus(ll(0)));
    assert(!minus(i(0)));
    assert(minus(d(0.0)));
    assert(!minus(d(-0.0)));
    assert(ll(5) == -5.0f && ll(-5) == 5.0f && i(5) == -5.0f && d(5) == -5.0f);
    assert(ll(0x1000001000000001LL) == -(float)0x1000001000000001LL);
}
