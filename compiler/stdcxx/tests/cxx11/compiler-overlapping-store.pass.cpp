// A byte stored from a 4-byte load that covers it.  The compiler reused the 4 bytes from
// before the store and stopped with "live range overlapped".

#include <cassert>

#define N __attribute__((noinline))
#define AT(T, p) (*(T*)(p))

typedef unsigned char byte;
typedef unsigned long long wide;

N unsigned f(const byte* p, int k, unsigned* loaded)
{
    byte w[16];
    __builtin_memcpy(w, p, 16);
    AT(byte, w + 13) = AT(unsigned, w + 10);
    for (int i = 0; i < 2; i++) AT(byte, w + 12) = AT(byte, w + 13) + 1;
    if (k) AT(wide, w + 3) = k;
    else AT(unsigned, w + 10) += 0;
    *loaded = AT(unsigned, w + 10);
    return w[0] + w[4] * 256 + w[12] * 65536;
}

N unsigned g(int k)
{
    byte w[16];
    for (int i = 0; i < 16; i++) w[i] = i * 11 + k;
    AT(byte, w + 13) = AT(unsigned, w + 10);
    for (int i = 0; i < 2; i++) AT(byte, w + 12) = AT(byte, w + 13) + 1;
    if (k) AT(wide, w + 3) = k;
    else AT(unsigned, w + 10) += 0;
    return w[0] + w[4] * 256 + w[12] * 65536;
}

int main()
{
    byte p[16];
    for (int i = 0; i < 16; i++) p[i] = 10 * i + 7;
    // w[13] = 107, w[12] = 108
    unsigned loaded;
    assert(f(p, 0, &loaded) == 7 + 47 * 256 + 108 * 65536);
    assert(loaded == 107 + 117 * 256 + 108 * 65536 + 107u * 16777216);
    assert(f(p, 0x501, &loaded) == 7 + 5 * 256 + 108 * 65536);
    assert(loaded == 0 + 117 * 256 + 108 * 65536 + 107u * 16777216);
    assert(g(0) == 0 + 44 * 256 + 111 * 65536);
    assert(g(1) == 1 + 0 * 256 + 112 * 65536);
    return 0;
}
