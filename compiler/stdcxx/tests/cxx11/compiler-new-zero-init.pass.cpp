// Original regression for zero-initialization of new-expressions.
// UNSUPPORTED: c++98, c++03
#include <cassert>
#include <cstddef>
#include <cstring>
#include <new>

struct Owner {
    int field;
    void method() {}
};
typedef int Owner::* DataMember;
typedef void (Owner::* MemberFunction)();

struct Base { DataMember pointer; };
struct Pair { DataMember pointers[2]; };
struct Member { Member() : value(7) {} int value; };
union FirstMember {
    unsigned : 3;
    DataMember pointer;
    unsigned char bytes[sizeof(DataMember)];
};

class Value : public Base {
    int number;
    DataMember local;
    MemberFunction method;
    FirstMember first;
    Pair pairs[2];
    Member member;

public:
    Value() = default;
    static void* operator new(std::size_t n) {
        void* memory = ::operator new(n);
        std::memset(memory, 0xa5, n);
        return memory;
    }
    static void* operator new[](std::size_t n) {
        void* memory = ::operator new[](n);
        std::memset(memory, 0xa5, n);
        return memory;
    }
    void check() const {
        assert(number == 0 && pointer == nullptr && local == nullptr);
        assert(method == nullptr && first.pointer == nullptr && member.value == 7);
        for (const Pair& pair : pairs)
            for (DataMember mp : pair.pointers) assert(mp == nullptr);
    }
};

struct Left : virtual Base {};
struct Right : virtual Base {};
struct Diamond : Left, Right {
    Diamond() = default;
    Pair pair;
};

int main() {
    Value* single = new Value();
    single->check();
    delete single;

    alignas(Value) unsigned char storage[sizeof(Value)];
    std::memset(storage, 0x5a, sizeof(storage));
    Value* placed = ::new (static_cast<void*>(storage)) Value();
    placed->check();
    placed->~Value();

    volatile int count = 3;
    Value* array = new Value[count]();
    for (int i = 0; i < count; ++i) array[i].check();
    delete[] array;
    Value* braced = new Value[count]{};
    for (int i = 0; i < count; ++i) braced[i].check();
    delete[] braced;

    Pair* trivial = new Pair[count]();
    for (int i = 0; i < count; ++i)
        for (DataMember mp : trivial[i].pointers) assert(mp == nullptr);
    delete[] trivial;

    Diamond* diamonds = new Diamond[count]();
    for (int i = 0; i < count; ++i) {
        assert(diamonds[i].pointer == nullptr);
        assert(diamonds[i].pair.pointers[1] == nullptr);
    }
    delete[] diamonds;

    DataMember* pointer = new DataMember();
    assert(*pointer == nullptr);
    delete pointer;
    DataMember* pointers = new DataMember[count]();
    for (int i = 0; i < count; ++i) assert(pointers[i] == nullptr);
    delete[] pointers;
}
