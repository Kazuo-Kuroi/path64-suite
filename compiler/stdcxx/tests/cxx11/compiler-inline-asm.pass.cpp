// Operands of extended asm statements: numbers, names, "+" and matching
// constraints, memory, register variables. Also __builtin_assume.

#include <cassert>

#define NOINLINE __attribute__((noinline))

#if defined(__x86_64__)

NOINLINE int read_write(int a, int b)
{
    __asm__("addl %1, %0" : "+r"(a) : "r"(b));
    return a;
}

NOINLINE const char *select(unsigned index, unsigned low, const char *a, const char *b)
{
    __asm__("cmpl %1, %2\n\tcmova %3, %0" : "+r"(a) : "r"(index), "r"(low), "r"(b) : "cc");
    return a;
}

NOINLINE int named(int a, int b)
{
    int r;
    __asm__("addl %[b], %k[r]" : [r] "=r"(r) : "[r]"(a), [b] "r"(b));
    return r;
}

NOINLINE int memory_then_match(int a, int b)
{
    int m, r;
    __asm__("movl %3, %0\n\taddl %3, %1" : "=m"(m), "=r"(r) : "1"(a), "r"(b));
    return m * 100 + r;
}

NOINLINE int exchange(int *p, int v)
{
    __asm__ volatile("xchgl %0, %1" : "+r"(v), "+m"(*p) : : "memory");
    return v;
}

NOINLINE unsigned long multiply_high(unsigned long a, unsigned long b)
{
    unsigned long high, low;
    __asm__("mulq %3" : "=a"(low), "=d"(high) : "%0"(a), "rm"(b) : "cc");
    return high;
}

NOINLINE int general(int a)
{
    __asm__("addl %1, %0" : "+r"(a) : "g"(12));
    return a;
}

// The address of an output is computed once, before the asm.
NOINLINE int side_effect(int *p)
{
    int *q = p;
    __asm__("incl %0" : "+r"(*q++) : : "cc");
    return int(q - p);
}

NOINLINE bool pointer_and_target(int *p, int *next)
{
    __asm__("movl $7, %0\n\tmovq %2, %1" : "=&r"(*p), "=r"(p) : "r"(next));
    return p == next;
}

NOINLINE long register_variables(long x)
{
    register long a __asm__("r10") = x;
    register long b __asm__("r8") = x + 1;
    long r;
    __asm__ volatile("leaq (%%r10,%%r8,2), %0" : "=r"(r) : "r"(a), "r"(b));
    return r;
}

NOINLINE int assume(int a)
{
#ifdef __clang__
    __builtin_assume(a > 0);
#endif
    return a / 2;
}

long counted[4] = {1, 2, 3, 4};
int calls;

NOINLINE long *counted_address()
{
    return &counted[calls++];
}

// Side effects of an operand happen once, before the asm.
NOINLINE void operand_side_effects()
{
    long *q = counted;
    __asm__("addq $10, %0" : "+r"(*q++));
    assert(q == counted + 1 && counted[0] == 11 && counted[1] == 2);
    __asm__("addq $10, %0" : "+r"(*counted_address()));
    assert(calls == 1 && counted[0] == 21 && counted[1] == 2);
    int i = 2;
    __asm__("movq $7, %0" : "=r"(counted[i++]));
    assert(i == 3 && counted[2] == 7 && counted[3] == 4);
}

// An output that becomes part of a larger value.
NOINLINE int narrow_element()
{
    short v[2] = {1, 2};
    __asm__("addw $1, %w0; addw $5, %w1" : "+r"(v[1]), "+r"(v[0]));
    return v[0] * 10 + v[1];
}

int main()
{
    operand_side_effects();
    assert(narrow_element() == 63);
    assert(read_write(3, 4) == 7);
    const char text[2] = {0, 0};
    assert(select(1, 2, text, text + 1) == text + 1);
    assert(select(3, 2, text, text + 1) == text);
    assert(named(8, 9) == 17);
    assert(memory_then_match(3, 4) == 407);
    int value = 5;
    assert(exchange(&value, 7) == 5 && value == 7);
    assert(multiply_high(1ul << 63, 6) == 3);
    assert(general(3) == 15);
    int values[2] = {1, 1};
    assert(side_effect(values) == 1 && values[0] == 2 && values[1] == 1);
    assert(pointer_and_target(values, values + 1) && values[0] == 7 && values[1] == 1);
    assert(register_variables(5) == 17);
    assert(assume(9) == 4);
}

#else
int main() {}
#endif
