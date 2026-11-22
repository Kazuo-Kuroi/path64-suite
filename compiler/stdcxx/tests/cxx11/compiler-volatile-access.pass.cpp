// Original: volatile accesses. psclang dropped the volatile qualifier
// when converting types to WHIRL, so at -O2 a spin loop on a volatile flag
// loaded it once (and never saw another thread release it), and repeated
// volatile stores could be merged.
#include <cassert>
#include <pthread.h>

volatile int lock_word;
long counter;

struct Device { volatile unsigned status; unsigned data; };

void* worker (void*)
{
    for (int n = 0; n < 20000; ++n) {
        while (__sync_lock_test_and_set (&lock_word, 1))
            while (lock_word)          // must be reloaded every iteration
                ;
        ++counter;
        __sync_lock_release (&lock_word);
    }
    return 0;
}

volatile int ready;
int payload;

void* producer (void*)
{
    payload = 42;
    __sync_synchronize ();
    ready = 1;
    return 0;
}

int main ()
{
    pthread_t t [4];
    for (int k = 0; k < 4; ++k)
        assert (pthread_create (&t [k], 0, worker, 0) == 0);
    for (int k = 0; k < 4; ++k)
        pthread_join (t [k], 0);
    assert (counter == 80000);

    pthread_t p;
    assert (pthread_create (&p, 0, producer, 0) == 0);
    while (!ready)                     // a volatile flag set by another thread
        ;
    __sync_synchronize ();
    assert (payload == 42);
    pthread_join (p, 0);

    // through a pointer to a struct with a volatile member
    Device dev = { 0, 0 };
    Device* d = &dev;
    for (unsigned i = 0; i < 3; ++i)
        d->status = i;
    assert (d->status == 2);
    volatile int arr [4] = { 1, 2, 3, 4 };
    int sum = 0;
    for (int i = 0; i < 4; ++i)
        sum += arr [i];
    assert (sum == 10);
    return 0;
}
