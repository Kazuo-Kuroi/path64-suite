// Subscripts of a pointer that was cast: the element is the one of the type
// that the pointer was cast to, and a constant index of a store is kept.

#include <cassert>

#define NOINLINE __attribute__((noinline))

typedef unsigned char Byte;

struct Pair { int a, b; };
struct Object { int head; Byte bytes[32]; int words[8]; };

NOINLINE int from_void(const void *p) { return ((const Byte *)p)[2]; }
NOINLINE int from_void(const void *p, int i) { return ((const Byte *)p)[i]; }
NOINLINE int from_int(int *p) { return ((Byte *)p)[5]; }
NOINLINE int wider(char *p) { return ((int *)p)[2]; }
NOINLINE int record(void *p) { return ((Pair *)p)[2].b; }
NOINLINE const int *address(const void *p) { return &((const int *)p)[3]; }
NOINLINE void store(void *p) { ((Byte *)p)[2] = 99; }

NOINLINE int member(Object *o, unsigned i) { return ((Byte *)o->words)[i]; }
NOINLINE void store_member(Object *o) { ((signed char *)o->bytes)[29] = 75; }
NOINLINE void store_sum(Object *o) { *((signed char *)o->bytes + 28) = 74; }
NOINLINE void store_word(Object *o) { ((unsigned *)o->words)[5] = 73; }
NOINLINE void increment(Object *o) { ((signed char *)o->bytes)[27]++; }

// The offset is computed at the width of a pointer.
NOINLINE const char *far(const int *p, unsigned i) { return (const char *)&p[i]; }

int main()
{
    static int storage[16];
    Byte *bytes = (Byte *)storage;
    for (int i = 0; i < 64; ++i)
        bytes[i] = i;
    assert(from_void(storage) == 2);
    assert(from_void(storage, 7) == 7);
    assert(from_int(storage) == 5);
    assert(wider((char *)storage) == storage[2]);
    assert(record(storage) == storage[5]);
    assert(address(storage) == storage + 3);
    store(storage);
    assert(bytes[2] == 99 && bytes[0] == 0);

    static Object object;
    object.words[1] = 0x01020304;
    assert(member(&object, 4) == ((Byte *)&object.words[1])[0]);
    store_member(&object);
    store_sum(&object);
    store_word(&object);
    increment(&object);
    assert(object.bytes[29] == 75 && object.bytes[28] == 74 && object.bytes[27] == 1);
    assert(object.bytes[0] == 0 && object.words[5] == 73 && object.words[0] == 0);

    if (sizeof(long) == 8)
        assert((unsigned long)far(0, 0x60000000u) == 0x60000000ul * sizeof(int));
}
