#if !defined(__ia64__) || !defined(__linux__) || defined(__x86_64__)
#error Unexpected frontend target
#endif
typedef char lp64_c[sizeof(void *) == 8 && sizeof(long) == 8 && sizeof(int) == 4 ? 1 : -1];
long ia64_probe(long a, long b, double c) { return a + b + (long)c; }
