// Original regression: inline C++ functions, but not weak or noinline ones.
// PATH64_FLAGS: -O3
// The linker may replace a function that the user declared weak, so it must
// not be inlined. Ordinary inline functions are weak only to merge copies.
#include <cassert>

#define FRAME __builtin_frame_address(0)
__attribute__((weak)) inline void* weak_inline() { return FRAME; }
__attribute__((weak)) void* weak_plain() { return FRAME; }
__attribute__((noinline)) inline void* noinline_inline() { return FRAME; }
inline void* plain_inline() { return FRAME; }
struct object {
    void* plain_member() { return FRAME; }
    __attribute__((weak)) void* weak_member() { return FRAME; }
    __attribute__((noinline)) void* noinline_member() { return FRAME; }
};

// An inlined callee has the frame of its caller.
#define CHECK(name, call) \
    __attribute__((noinline)) bool name() { \
        object x; (void)x; \
        void* volatile callee = call; \
        return callee != FRAME; \
    }
CHECK(check_plain_inline, plain_inline())
CHECK(check_plain_member, x.plain_member())
CHECK(check_weak_inline, weak_inline())
CHECK(check_weak_plain, weak_plain())
CHECK(check_noinline_inline, noinline_inline())
CHECK(check_weak_member, x.weak_member())
CHECK(check_noinline_member, x.noinline_member())

int main() {
    assert(!check_plain_inline());
    assert(!check_plain_member());
    assert(check_weak_inline());
    assert(check_weak_plain());
    assert(check_noinline_inline());
    assert(check_weak_member());
    assert(check_noinline_member());
}
