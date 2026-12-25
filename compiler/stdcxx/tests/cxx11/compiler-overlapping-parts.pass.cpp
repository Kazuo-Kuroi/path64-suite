// Parts of a local array that overlap each other, such as 4 bytes at w+6 and 4
// bytes at w+8.  The compiler stopped with "live range overlapped" (crash), or
// gave wrong results at -O2 (narrower_store, reload) and -O3 (fused*).

#include <cassert>
#include <cstring>

typedef unsigned char C;
typedef unsigned short H;
typedef unsigned U;
typedef unsigned long long Z;

#define N __attribute__((noinline))
#define A(T,p) (*(T*)(p))

using std::memcpy;
using std::memmove;

C result[3];
N int take(C* m, int) { memcpy(result, m + 12, 3); return m[12]; }

N int crash()
{
    C m[64], w[64];
    int i;
    w[6] = w[7] = w[9] = w[10] = w[11] = w[8] = 1;
    for (i = 0; i < 3; i++) m[12] = w[6];
    *(int*)(w+8) = *(int*)(w+6);
    for (i = 0; i < 2; i++) { *(short*)(m+12) = *(short*)(w+9); m[14] = w[11]; }
    return take(m, 64);
}

N unsigned narrower_store(C* p, int k, int n)
{
    C w[16], v[16];
    U h=1;
    int i;
    memcpy(w,p,16);
    memcpy(v,p,16);
    A(C,w+8)=A(U,w+10);
    for(i=0;i<n;i++) {
        h=h*31+A(C,w+4);
    }
    if(k&1) {
    }
    else memmove(w+7,w+4,7);
    for(i=0;i<16;i++)h=h*33+w[i];
    return h;
}

N unsigned reload(C* p, int k, int n)
{
    C w[16], v[16];
    U h=1;
    int i;
    memcpy(w,p,16);
    memcpy(v,p,16);
    A(C,w+3)=A(H,w+7);
    for(i=0;i<n;i++) {
        memcpy(v+3,w+1,7);
    }
    if(k&1) {
        memmove(w+6,w+1,3);
    }
    for(i=0;i<16;i++)h=h*33+w[i]+v[i]*7;
    return h;
}

N unsigned fused1(C* p, int k, int n)
{
    C w[16], v[16];
    U h=1;
    int i;
    memcpy(w,p,16);
    memcpy(v,p,16);
    for(i=0;i<2;i++) {
        h=h*31+A(U,w+1);
    }
    for(i=0;i<2;i++) {
        A(C,w+0)=k;
        A(H,w+0)=A(H,w+12);
    }
    for(i=0;i<16;i++)h=h*33+w[i];
    return h;
}

N unsigned fused2(C* p, int k, int n)
{
    C w[16], v[16];
    U h=1;
    int i;
    memcpy(w,p,16);
    memcpy(v,p,16);
    for(i=0;i<3;i++) {
        A(C,w+3)=A(C,w+4);
        h=h*31+A(Z,w+4);
    }
    for(i=0;i<2;i++) {
        A(Z,w+7)=A(U,w+5);
    }
    for(i=0;i<16;i++)h=h*33+w[i];
    return h;
}

// all the results of f in one number
unsigned all(unsigned (*f)(C*, int, int))
{
    unsigned h = 0;
    for (int k = 0; k < 8; k++) {
        C b[32];
        for (int i = 0; i < 32; i++) b[i] = i * 37 + k * 91 + 5;
        h = h * 31 + f(b + k, k, k % 4);
    }
    return h;
}

int main()
{
    crash();
    assert(result[0] == 1 && result[1] == 1 && result[2] == 1);

    assert(all(narrower_store) == 0x9664d000);
    assert(all(reload) == 0xf23aa068);
    assert(all(fused1) == 0xb71be080);
    assert(all(fused2) == 0xeb0f3380);
}
