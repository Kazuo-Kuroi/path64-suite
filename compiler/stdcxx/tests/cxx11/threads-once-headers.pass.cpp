// <memory> and <atomic> together (both need memory_order), and call_once
// from many threads where the first attempt throws: one thread retries,
// the rest wait, and the function runs to completion exactly once.
#include <atomic>
#include <cassert>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

static std::once_flag flag;
static std::atomic<int> attempts (0);
static int completed = 0;

static void init ()
{
    if (attempts.fetch_add (1) == 0) {
        std::this_thread::sleep_for (std::chrono::milliseconds (20));
        throw 1;
    }
    ++completed;
}

static void worker ()
{
    for (;;) {
        try {
            std::call_once (flag, init);
            return;
        }
        catch (int) {
        }
    }
}

int main ()
{
    std::shared_ptr<int> p = std::make_shared<int>(7);
    std::shared_ptr<int> q = std::atomic_load_explicit (&p, std::memory_order_acquire);
    assert (*q == 7);
    std::atomic<int> a (0);
    a.store (3, std::memory_order_release);
    assert (a.load (std::memory_order_acquire) == 3);

    std::vector<std::thread> threads;
    for (int i = 0; i != 8; ++i)
        threads.push_back (std::thread (worker));
    for (std::thread& t : threads)
        t.join ();
    assert (completed == 1);
    assert (attempts.load () == 2);

    // condition_variable_any over a unique_lock, woken by another thread
    std::mutex m;
    std::condition_variable_any cv;
    bool ready = false;
    std::thread t ([&] {
        std::lock_guard<std::mutex> g (m);
        ready = true;
        cv.notify_one ();
    });
    {
        std::unique_lock<std::mutex> lk (m);
        cv.wait (lk, [&] { return ready; });
        assert (lk.owns_lock ());
    }
    t.join ();
    return 0;
}
