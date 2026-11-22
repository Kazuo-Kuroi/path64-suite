// Original: a call's result register read after a conversion that the code
// generator expands with branches (floating point to a 64-bit unsigned on
// x86-64) in the same statement. At -O2, psclang's WHIRL left the call's
// result in a select whose other operand was that conversion, and CG
// localization asserted ("use of %rax ... not reached by CALL"): it only
// followed unique predecessors back to the call. Seen in an unordered
// container's rehash.
#include <cassert>
#include <cstddef>

inline bool pred (std::size_t b) { return b > 2 && b != 7; }

__attribute__((noinline)) std::size_t other (std::size_t n) { return n + 1; }

std::size_t pick (std::size_t b, float x)
{
    std::size_t n = std::size_t (x);
    return pred (b) ? n : 5;
}

std::size_t pick2 (std::size_t b, double x)
{
    std::size_t n = std::size_t (x);
    return pred (b) ? n * 2 : other (n);
}

int main (int argc, char**)
{
    assert (pick (argc + 2, 2.9f) == 2);
    assert (pick (7, 2.9f) == 5);
    assert (pick (argc + 3, 1e19f) == std::size_t (1e19f));
    assert (pick2 (argc + 2, 3.5) == 6);
    assert (pick2 (1, 3.5) == 4);
    assert (pick2 (argc + 2, 1.5e19) == std::size_t (1.5e19) * 2);
    return 0;
}
