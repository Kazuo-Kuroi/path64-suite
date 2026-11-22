// -*- C++ -*-
/***************************************************************************
 *
 * _c11_mutex_base.h - C++11 mutex, lock_guard, unique_lock and
 *                     condition_variable on POSIX threads
 *
 * This is an internal header file used to implement the C++ Standard
 * Library. It should never be #included directly by a program.
 *
 ***************************************************************************
 *
 * Licensed to the Apache Software  Foundation (ASF) under one or more
 * contributor  license agreements.  See  the NOTICE  file distributed
 * with  this  work  for  additional information  regarding  copyright
 * ownership.   The ASF  licenses this  file to  you under  the Apache
 * License, Version  2.0 (the  "License"); you may  not use  this file
 * except in  compliance with the License.   You may obtain  a copy of
 * the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the  License is distributed on an  "AS IS" BASIS,
 * WITHOUT  WARRANTIES OR CONDITIONS  OF ANY  KIND, either  express or
 * implied.   See  the License  for  the  specific language  governing
 * permissions and limitations under the License.
 *
 * The interface follows the design of libc++ 8 (University of
 * Illinois/NCSA or MIT license; see LICENSE-libcxx.txt).
 *
 * Everything is inline: the library binary is C++98. State shared by
 * all translation units (the call_once lock, the thread-exit key) lives
 * in static data members of class templates.
 *
 **************************************************************************/

#ifndef _RWSTD_RW_C11_MUTEX_BASE_H_INCLUDED
#define _RWSTD_RW_C11_MUTEX_BASE_H_INCLUDED

#include <chrono>
#include <limits>
#include <system_error>
#include <type_traits>
#include <utility>
#include <rw/_c11_utility.h>   // addressof

#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <time.h>

namespace std {

namespace __rw_c11 {

inline void __throw_system_error (int __ec, const char* __what)
{
    throw system_error (error_code (__ec, system_category ()), __what);
}

inline void __throw_errc (errc __e, const char* __what)
{
    throw system_error (make_error_code (__e), __what);
}

}   // namespace __rw_c11

// [thread.mutex.class]
class mutex
{
    pthread_mutex_t __m;

public:
    typedef pthread_mutex_t* native_handle_type;

    constexpr mutex () noexcept : __m (PTHREAD_MUTEX_INITIALIZER) { }
    ~mutex () { ::pthread_mutex_destroy (&__m); }

    mutex (const mutex&) = delete;
    mutex& operator= (const mutex&) = delete;

    void lock ()
    {
        const int __ec = ::pthread_mutex_lock (&__m);
        if (__ec)
            __rw_c11::__throw_system_error (__ec, "mutex lock failed");
    }
    bool try_lock () noexcept { return ::pthread_mutex_trylock (&__m) == 0; }
    void unlock () noexcept { ::pthread_mutex_unlock (&__m); }

    native_handle_type native_handle () { return &__m; }
};

// [thread.lock]
struct defer_lock_t { explicit defer_lock_t () = default; };
struct try_to_lock_t { explicit try_to_lock_t () = default; };
struct adopt_lock_t { explicit adopt_lock_t () = default; };

// constexpr variables have internal linkage before C++17 (as in libc++ 8)
constexpr defer_lock_t defer_lock = defer_lock_t ();
constexpr try_to_lock_t try_to_lock = try_to_lock_t ();
constexpr adopt_lock_t adopt_lock = adopt_lock_t ();

// [thread.lock.guard]
template <class _Mutex>
class lock_guard
{
    _Mutex& __m;

public:
    typedef _Mutex mutex_type;

    explicit lock_guard (mutex_type& __mx) : __m (__mx) { __m.lock (); }
    lock_guard (mutex_type& __mx, adopt_lock_t) : __m (__mx) { }
    ~lock_guard () { __m.unlock (); }

    lock_guard (const lock_guard&) = delete;
    lock_guard& operator= (const lock_guard&) = delete;
};

// [thread.lock.unique]
template <class _Mutex>
class unique_lock
{
    _Mutex* __m;
    bool __owns;

public:
    typedef _Mutex mutex_type;

    unique_lock () noexcept : __m (0), __owns (false) { }
    explicit unique_lock (mutex_type& __mx) : __m (std::addressof (__mx)), __owns (true)
    { __m->lock (); }
    unique_lock (mutex_type& __mx, defer_lock_t) noexcept
        : __m (std::addressof (__mx)), __owns (false) { }
    unique_lock (mutex_type& __mx, try_to_lock_t)
        : __m (std::addressof (__mx)), __owns (__mx.try_lock ()) { }
    unique_lock (mutex_type& __mx, adopt_lock_t)
        : __m (std::addressof (__mx)), __owns (true) { }
    template <class _Clock, class _Duration>
    unique_lock (mutex_type& __mx, const chrono::time_point<_Clock, _Duration>& __t)
        : __m (std::addressof (__mx)), __owns (__mx.try_lock_until (__t)) { }
    template <class _Rep, class _Period>
    unique_lock (mutex_type& __mx, const chrono::duration<_Rep, _Period>& __d)
        : __m (std::addressof (__mx)), __owns (__mx.try_lock_for (__d)) { }

    ~unique_lock ()
    {
        if (__owns)
            __m->unlock ();
    }

    unique_lock (const unique_lock&) = delete;
    unique_lock& operator= (const unique_lock&) = delete;

    unique_lock (unique_lock&& __u) noexcept : __m (__u.__m), __owns (__u.__owns)
    {
        __u.__m = 0;
        __u.__owns = false;
    }
    unique_lock& operator= (unique_lock&& __u) noexcept
    {
        if (__owns)
            __m->unlock ();
        __m = __u.__m;
        __owns = __u.__owns;
        __u.__m = 0;
        __u.__owns = false;
        return *this;
    }

    void lock ()
    {
        __check ("unique_lock::lock");
        __m->lock ();
        __owns = true;
    }
    bool try_lock ()
    {
        __check ("unique_lock::try_lock");
        return __owns = __m->try_lock ();
    }
    template <class _Rep, class _Period>
    bool try_lock_for (const chrono::duration<_Rep, _Period>& __d)
    {
        __check ("unique_lock::try_lock_for");
        return __owns = __m->try_lock_for (__d);
    }
    template <class _Clock, class _Duration>
    bool try_lock_until (const chrono::time_point<_Clock, _Duration>& __t)
    {
        __check ("unique_lock::try_lock_until");
        return __owns = __m->try_lock_until (__t);
    }
    void unlock ()
    {
        if (!__owns)
            __rw_c11::__throw_errc (errc::operation_not_permitted,
                                    "unique_lock::unlock: not locked");
        __m->unlock ();
        __owns = false;
    }

    void swap (unique_lock& __u) noexcept
    {
        std::swap (__m, __u.__m);
        std::swap (__owns, __u.__owns);
    }
    mutex_type* release () noexcept
    {
        mutex_type* const __r = __m;
        __m = 0;
        __owns = false;
        return __r;
    }

    bool owns_lock () const noexcept { return __owns; }
    explicit operator bool () const noexcept { return __owns; }
    mutex_type* mutex () const noexcept { return __m; }

private:
    void __check (const char* __what) const
    {
        if (!__m)
            __rw_c11::__throw_errc (errc::operation_not_permitted, __what);
        if (__owns)
            __rw_c11::__throw_errc (errc::resource_deadlock_would_occur, __what);
    }
};

template <class _Mutex>
inline void swap (unique_lock<_Mutex>& __x, unique_lock<_Mutex>& __y) noexcept
{
    __x.swap (__y);
}

// [thread.condition]
enum class cv_status { no_timeout, timeout };

namespace __rw_c11 {

// rounds a duration up to _To
template <class _To, class _Rep, class _Period>
inline _To __ceil (const chrono::duration<_Rep, _Period>& __d)
{
    _To __r = chrono::duration_cast<_To>(__d);
    if (__r < __d)
        ++__r;
    return __r;
}

// a duration in nanoseconds, saturated, for nanosleep and timed waits
template <class _Rep, class _Period>
inline chrono::nanoseconds __saturated_ns (const chrono::duration<_Rep, _Period>& __d)
{
    typedef chrono::duration<long double> _Fsec;
    const _Fsec __max = chrono::nanoseconds::max ();
    if (_Fsec (__d) < __max)
        return __ceil<chrono::nanoseconds>(__d);
    return chrono::nanoseconds::max ();
}

inline timespec __to_timespec (chrono::nanoseconds __ns)
{
    typedef chrono::seconds::rep _Srep;
    const chrono::seconds __s = chrono::duration_cast<chrono::seconds>(__ns);
    timespec __ts;
    const _Srep __smax = _Srep (numeric_limits<time_t>::max ());
    if (__s.count () < __smax) {
        __ts.tv_sec = time_t (__s.count ());
        __ts.tv_nsec = long ((__ns - __s).count ());
    }
    else {
        __ts.tv_sec = numeric_limits<time_t>::max ();
        __ts.tv_nsec = 999999999;
    }
    if (__ts.tv_sec < 0) {
        __ts.tv_sec = 0;
        __ts.tv_nsec = 0;
    }
    return __ts;
}

// [thread.condition] 8, [futures.promise]: work done when a thread exits,
// a list per thread, run by the destructor of a pthread key
struct __at_thread_exit
{
    __at_thread_exit* __next;

    __at_thread_exit () : __next (0) { }
    virtual ~__at_thread_exit () { }
    virtual void __run () = 0;
};

template <class = void>
struct __thread_exit_key
{
    static pthread_once_t __once;
    static pthread_key_t __key;

    static void __destroy (void* __p)
    {
        // run in registration order
        __at_thread_exit* __list = 0;
        for (__at_thread_exit* __n = static_cast<__at_thread_exit*>(__p); __n; ) {
            __at_thread_exit* const __next = __n->__next;
            __n->__next = __list;
            __list = __n;
            __n = __next;
        }
        while (__list) {
            __at_thread_exit* const __next = __list->__next;
            __list->__run ();
            delete __list;
            __list = __next;
        }
    }

    static void __create () { ::pthread_key_create (&__key, &__destroy); }

    static void __add (__at_thread_exit* __n)
    {
        ::pthread_once (&__once, &__create);
        __n->__next = static_cast<__at_thread_exit*>(::pthread_getspecific (__key));
        ::pthread_setspecific (__key, __n);
    }
};

template <class _Tp> pthread_once_t __thread_exit_key<_Tp>::__once = PTHREAD_ONCE_INIT;
template <class _Tp> pthread_key_t __thread_exit_key<_Tp>::__key;

}   // namespace __rw_c11

class condition_variable
{
    pthread_cond_t __cv;

public:
    typedef pthread_cond_t* native_handle_type;

    constexpr condition_variable () noexcept : __cv (PTHREAD_COND_INITIALIZER) { }
    ~condition_variable () { ::pthread_cond_destroy (&__cv); }

    condition_variable (const condition_variable&) = delete;
    condition_variable& operator= (const condition_variable&) = delete;

    void notify_one () noexcept { ::pthread_cond_signal (&__cv); }
    void notify_all () noexcept { ::pthread_cond_broadcast (&__cv); }

    void wait (unique_lock<mutex>& __lk) noexcept
    {
        // [thread.condition.condvar] 10: terminates when the lock is not
        // held, since wait is noexcept
        ::pthread_cond_wait (&__cv, __lk.mutex ()->native_handle ());
    }
    template <class _Predicate>
    void wait (unique_lock<mutex>& __lk, _Predicate __pred)
    {
        while (!__pred ())
            wait (__lk);
    }

    template <class _Clock, class _Duration>
    cv_status wait_until (unique_lock<mutex>& __lk,
                          const chrono::time_point<_Clock, _Duration>& __t)
    {
        wait_for (__lk, __t - _Clock::now ());
        return _Clock::now () < __t ? cv_status::no_timeout : cv_status::timeout;
    }
    template <class _Clock, class _Duration, class _Predicate>
    bool wait_until (unique_lock<mutex>& __lk,
                     const chrono::time_point<_Clock, _Duration>& __t,
                     _Predicate __pred)
    {
        while (!__pred ()) {
            if (wait_until (__lk, __t) == cv_status::timeout)
                return __pred ();
        }
        return true;
    }

    template <class _Rep, class _Period>
    cv_status wait_for (unique_lock<mutex>& __lk,
                        const chrono::duration<_Rep, _Period>& __d)
    {
        using namespace chrono;
        if (__d <= __d.zero ())
            return cv_status::timeout;
        const steady_clock::time_point __c_now = steady_clock::now ();
        const nanoseconds __ns = __rw_c11::__saturated_ns (__d);
        const nanoseconds __s_now = system_clock::now ().time_since_epoch ();
        if (nanoseconds::max () - __ns > __s_now)
            __do_timed_wait (__lk, __s_now + __ns);
        else
            __do_timed_wait (__lk, nanoseconds::max ());
        return steady_clock::now () - __c_now < __d ? cv_status::no_timeout
                                                     : cv_status::timeout;
    }
    template <class _Rep, class _Period, class _Predicate>
    bool wait_for (unique_lock<mutex>& __lk,
                   const chrono::duration<_Rep, _Period>& __d, _Predicate __pred)
    {
        return wait_until (__lk, chrono::steady_clock::now () + __d,
                           std::move (__pred));
    }

    native_handle_type native_handle () { return &__cv; }

private:
    // waits until the system_clock time __abs (since the epoch)
    void __do_timed_wait (unique_lock<mutex>& __lk, chrono::nanoseconds __abs)
    {
        if (!__lk.owns_lock ())
            __rw_c11::__throw_errc (errc::operation_not_permitted,
                                    "condition_variable::timed wait: mutex not locked");
        const timespec __ts = __rw_c11::__to_timespec (__abs);
        const int __ec = ::pthread_cond_timedwait (
            &__cv, __lk.mutex ()->native_handle (), &__ts);
        if (__ec != 0 && __ec != ETIMEDOUT)
            __rw_c11::__throw_system_error (__ec, "condition_variable timed_wait failed");
    }
};

namespace __rw_c11 {

struct __notify_at_exit : __at_thread_exit
{
    condition_variable* __cv;
    mutex* __m;

    __notify_at_exit (condition_variable* __c, mutex* __mx) : __cv (__c), __m (__mx) { }
    void __run ()
    {
        __m->unlock ();
        __cv->notify_all ();
    }
};

}   // namespace __rw_c11

// [thread.condition] 8
inline void notify_all_at_thread_exit (condition_variable& __cond, unique_lock<mutex> __lk)
{
    __rw_c11::__thread_exit_key<>::__add (
        new __rw_c11::__notify_at_exit (&__cond, __lk.release ()));
}

}   // namespace std

#endif   // _RWSTD_RW_C11_MUTEX_BASE_H_INCLUDED
