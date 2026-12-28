// Path64: A long run of copies or stores that is merged into a block copy or fill
// does not move past a load or store of the same memory in its middle.
#include <cassert>

struct Part { long v[8]; };
struct Block { Part part[24]; };

__attribute__((noinline)) long load_between(Block *to, Block *from, long *p) {
    to->part[0] = from->part[0];
    to->part[1] = from->part[1];
    to->part[2] = from->part[2];
    to->part[3] = from->part[3];
    to->part[4] = from->part[4];
    to->part[5] = from->part[5];
    to->part[6] = from->part[6];
    to->part[7] = from->part[7];
    to->part[8] = from->part[8];
    to->part[9] = from->part[9];
    to->part[10] = from->part[10];
    to->part[11] = from->part[11];
    long old = *p;
    to->part[12] = from->part[12];
    to->part[13] = from->part[13];
    to->part[14] = from->part[14];
    to->part[15] = from->part[15];
    to->part[16] = from->part[16];
    to->part[17] = from->part[17];
    to->part[18] = from->part[18];
    to->part[19] = from->part[19];
    to->part[20] = from->part[20];
    to->part[21] = from->part[21];
    to->part[22] = from->part[22];
    to->part[23] = from->part[23];
    return old;
}

__attribute__((noinline)) void store_between(Block *to, Block *from, long *p) {
    to->part[0] = from->part[0];
    to->part[1] = from->part[1];
    to->part[2] = from->part[2];
    to->part[3] = from->part[3];
    to->part[4] = from->part[4];
    to->part[5] = from->part[5];
    to->part[6] = from->part[6];
    to->part[7] = from->part[7];
    to->part[8] = from->part[8];
    to->part[9] = from->part[9];
    to->part[10] = from->part[10];
    to->part[11] = from->part[11];
    *p = 99;
    to->part[12] = from->part[12];
    to->part[13] = from->part[13];
    to->part[14] = from->part[14];
    to->part[15] = from->part[15];
    to->part[16] = from->part[16];
    to->part[17] = from->part[17];
    to->part[18] = from->part[18];
    to->part[19] = from->part[19];
    to->part[20] = from->part[20];
    to->part[21] = from->part[21];
    to->part[22] = from->part[22];
    to->part[23] = from->part[23];
}

static Block a, b;

__attribute__((noinline)) long global_load(long *p) {
    a.part[0] = b.part[0];
    a.part[1] = b.part[1];
    a.part[2] = b.part[2];
    a.part[3] = b.part[3];
    a.part[4] = b.part[4];
    a.part[5] = b.part[5];
    a.part[6] = b.part[6];
    a.part[7] = b.part[7];
    a.part[8] = b.part[8];
    a.part[9] = b.part[9];
    a.part[10] = b.part[10];
    a.part[11] = b.part[11];
    long old = *p;
    a.part[12] = b.part[12];
    a.part[13] = b.part[13];
    a.part[14] = b.part[14];
    a.part[15] = b.part[15];
    a.part[16] = b.part[16];
    a.part[17] = b.part[17];
    a.part[18] = b.part[18];
    a.part[19] = b.part[19];
    a.part[20] = b.part[20];
    a.part[21] = b.part[21];
    a.part[22] = b.part[22];
    a.part[23] = b.part[23];
    return old;
}

__attribute__((noinline)) void global_store(long *p) {
    a.part[0] = b.part[0];
    a.part[1] = b.part[1];
    a.part[2] = b.part[2];
    a.part[3] = b.part[3];
    a.part[4] = b.part[4];
    a.part[5] = b.part[5];
    a.part[6] = b.part[6];
    a.part[7] = b.part[7];
    a.part[8] = b.part[8];
    a.part[9] = b.part[9];
    a.part[10] = b.part[10];
    a.part[11] = b.part[11];
    *p = 99;
    a.part[12] = b.part[12];
    a.part[13] = b.part[13];
    a.part[14] = b.part[14];
    a.part[15] = b.part[15];
    a.part[16] = b.part[16];
    a.part[17] = b.part[17];
    a.part[18] = b.part[18];
    a.part[19] = b.part[19];
    a.part[20] = b.part[20];
    a.part[21] = b.part[21];
    a.part[22] = b.part[22];
    a.part[23] = b.part[23];
}

struct Longs { long f0, f1, f2, f3, f4, f5, f6, f7, f8, f9,
              f10, f11, f12, f13, f14, f15, f16, f17, f18, f19,
              f20, f21, f22, f23, f24, f25, f26, f27, f28, f29,
              f30, f31, f32, f33, f34, f35, f36, f37, f38, f39; };

__attribute__((noinline)) long clear(Longs *s, long *p) {
    s->f0 = 0;
    s->f1 = 0;
    s->f2 = 0;
    s->f3 = 0;
    s->f4 = 0;
    s->f5 = 0;
    s->f6 = 0;
    s->f7 = 0;
    s->f8 = 0;
    s->f9 = 0;
    s->f10 = 0;
    s->f11 = 0;
    s->f12 = 0;
    s->f13 = 0;
    s->f14 = 0;
    s->f15 = 0;
    s->f16 = 0;
    s->f17 = 0;
    s->f18 = 0;
    s->f19 = 0;
    long old = *p;
    *p = 7;
    s->f20 = 0;
    s->f21 = 0;
    s->f22 = 0;
    s->f23 = 0;
    s->f24 = 0;
    s->f25 = 0;
    s->f26 = 0;
    s->f27 = 0;
    s->f28 = 0;
    s->f29 = 0;
    return old;
}

void fill(Block &b, long base) {
    for (int i = 0; i < 24; ++i)
        for (int j = 0; j < 8; ++j) b.part[i].v[j] = base + i * 8 + j;
}

int main() {
    fill(a, 0);
    fill(b, 1000);
    assert(load_between(&a, &b, &a.part[15].v[1]) == 121);
    assert(a.part[15].v[1] == 1121 && a.part[23].v[7] == 1191);
    fill(a, 0);
    store_between(&a, &b, &b.part[16].v[1]);
    assert(a.part[16].v[1] == 99 && a.part[0].v[0] == 1000);
    fill(a, 0);
    store_between(&a, &b, &a.part[2].v[3]);
    assert(a.part[2].v[3] == 99);

    fill(a, 0);
    fill(b, 1000);
    assert(global_load(&a.part[15].v[1]) == 121 && a.part[15].v[1] == 1121);
    fill(a, 0);
    global_store(&b.part[16].v[1]);
    assert(a.part[16].v[1] == 99 && a.part[23].v[7] == 1191);

    Longs s;
    long *words = &s.f0;
    for (int i = 0; i < 40; ++i) words[i] = i + 1;
    assert(clear(&s, &s.f25) == 26 && s.f25 == 0 && s.f24 == 0);
    assert(s.f29 == 0 && s.f30 == 31);
    for (int i = 0; i < 40; ++i) words[i] = i + 1;
    assert(clear(&s, &s.f5) == 0 && s.f5 == 7 && s.f35 == 36);
}
