// Original: std::atomic under contention. psclang lowers __sync only for
// 4- and 8-byte operands, so 1- and 2-byte atomics compare-and-swap their
// aligned 4-byte word (neighbouring bytes, atomic or not, must survive),
// and other sizes take a pooled spin lock. Also __sync_synchronize, which
// psclang did not lower (atomic_thread_fence, atomic_flag).
#include <atomic>
#include <cassert>
#include <cstdint>
#include <pthread.h>

struct Big { std::int64_t a, b; };        // 16 bytes: the lock pool
struct Odd { char c [3]; };               // 3 bytes: the lock pool

struct Shared
{
    std::atomic<char> c1;
    char plain;                           // a neighbour written without atomics
    std::atomic<unsigned char> c2;
    std::atomic<short> s;
    std::atomic<int> i;
    std::atomic<long long> ll;
    std::atomic<Big> big;
    std::atomic<Odd> odd;
    std::atomic<int*> p;
    std::atomic_flag flag;
    long guarded;                         // updated under flag
};

Shared sh;
int arr [100000];
const int kThreads = 4, kIters = 20000;

void* work (void* arg)
{
    long id = (long)arg;
    for (int n = 0; n < kIters; ++n) {
        sh.c1.fetch_add (1);
        sh.c2++;
        sh.s += 2;
        sh.i.fetch_sub (1);
        sh.ll.fetch_add (3);
        Big b = sh.big.load ();
        while (!sh.big.compare_exchange_weak (b, Big { b.a + 1, b.b - 1 }))
            ;
        Odd o = sh.odd.load ();
        Odd o2;
        do {
            o2 = o;
            ++o2.c [1];
        } while (!sh.odd.compare_exchange_strong (o, o2));
        sh.p.fetch_add (1);
        while (sh.flag.test_and_set ())
            ;
        ++sh.guarded;
        sh.flag.clear ();
        std::atomic_thread_fence (std::memory_order_seq_cst);
        if (id == 0)
            sh.plain = char (n);              // racing only with atomics nearby
    }
    return 0;
}

int main ()
{
    sh.c1 = 0; sh.c2 = 0; sh.s = 0; sh.i = 0; sh.ll = 0;
    sh.big = Big { 0, 0 };
    sh.odd = Odd { { 7, 0, 9 } };
    sh.p = arr;
    sh.flag.clear ();
    sh.guarded = 0;
    pthread_t t [kThreads];
    for (long k = 0; k < kThreads; ++k)
        assert (pthread_create (&t [k], 0, work, (void*)k) == 0);
    for (int k = 0; k < kThreads; ++k)
        pthread_join (t [k], 0);
    const long total = long (kThreads) * kIters;
    assert ((unsigned char)sh.c1.load () == (unsigned char)total);
    assert (sh.c2.load () == (unsigned char)total);
    assert (sh.s.load () == short (2 * total));
    assert (sh.i.load () == -total);
    assert (sh.ll.load () == 3 * total);
    Big b = sh.big.load ();
    assert (b.a == total && b.b == -total);
    Odd o = sh.odd.load ();
    assert (o.c [0] == 7 && (unsigned char)o.c [1] == (unsigned char)total && o.c [2] == 9);
    assert (sh.p.load () == arr + total);
    assert (sh.guarded == total);
    assert (sh.plain == char (kIters - 1));
    assert (sh.c1.is_lock_free () && sh.s.is_lock_free () && sh.ll.is_lock_free ());
    assert (!sh.big.is_lock_free ());
    return 0;
}
