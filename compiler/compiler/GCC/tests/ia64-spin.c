#if !defined(__ia64__) || !defined(__linux__) || defined(__x86_64__)
#error Unexpected frontend target
#endif
typedef char lp64_c[sizeof(void *) == 8 && sizeof(long) == 8 && sizeof(int) == 4 ? 1 : -1];
typedef char extended_c[sizeof(long double) == 16 && __LDBL_MANT_DIG__ == 64 ? 1 : -1];
long double ia64_extended = 0x1.0000000000000002p0L;
long ia64_probe(long a, long b, double c)
{
    __asm__ volatile ("" : : : "r14", "f6", "out0", "b6", "ar.lc");
    return a + b + (long)c;
}
