#if !defined(__ia64__) || !defined(__linux__) || defined(__x86_64__)
#error Unexpected frontend target
#endif
typedef char lp64_cxx[sizeof(void *) == 8 && sizeof(long) == 8 && sizeof(int) == 4 ? 1 : -1];
template<class T> T add(T a,T b) { return a+b; }
long ia64_cxx_probe(long a,long b) { return add(a,b); }
