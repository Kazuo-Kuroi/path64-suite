// -*- C++ -*-
/***************************************************************************
 *
 * _c11_queue.h - C++11 and C++14 queue, priority_queue [queue], [priority.queue]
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
 **************************************************************************/

#ifndef _RWSTD_RW_C11_QUEUE_H_INCLUDED
#define _RWSTD_RW_C11_QUEUE_H_INCLUDED

#include <rw/_c11_adaptors.h>
#include <deque>
#include <vector>

namespace std {

// [queue]
#  define _RWSTD_C11_QUEUE_TOP                                                 \
    reference front () { return c.front (); }                                  \
    const_reference front () const { return c.front (); }                      \
    reference back () { return c.back (); }                                    \
    const_reference back () const { return c.back (); }                        \
    void pop () { c.pop_front (); }
_RWSTD_C11_SEQ_ADAPTOR (queue, deque, _RWSTD_C11_QUEUE_TOP)
#  undef _RWSTD_C11_QUEUE_TOP

// [priority.queue]
template <class _Tp, class _Container = vector<_Tp>,
          class _Compare = less<typename _Container::value_type> >
class priority_queue
{
public:
    typedef _Container container_type;
    typedef _Compare value_compare;
    typedef typename container_type::value_type value_type;
    typedef typename container_type::reference reference;
    typedef typename container_type::const_reference const_reference;
    typedef typename container_type::size_type size_type;
    static_assert (is_same<_Tp, value_type>::value,
                   "the container's value_type must be T");

protected:
    container_type c;
    value_compare comp;

public:
    priority_queue () : c (), comp () { }
    explicit priority_queue (const value_compare& __comp) : c (), comp (__comp) { }
    priority_queue (const value_compare& __comp, const container_type& __c)
        : c (__c), comp (__comp) { std::make_heap (c.begin (), c.end (), comp); }
    priority_queue (const value_compare& __comp, container_type&& __c)
        : c (std::move (__c)), comp (__comp) { std::make_heap (c.begin (), c.end (), comp); }

    template <class _InputIter>
    priority_queue (_InputIter __f, _InputIter __l,
                    const value_compare& __comp = value_compare ())
        : c (__f, __l), comp (__comp) { std::make_heap (c.begin (), c.end (), comp); }
    template <class _InputIter>
    priority_queue (_InputIter __f, _InputIter __l, const value_compare& __comp,
                    const container_type& __c)
        : c (__c), comp (__comp)
    {
        c.insert (c.end (), __f, __l);
        std::make_heap (c.begin (), c.end (), comp);
    }
    template <class _InputIter>
    priority_queue (_InputIter __f, _InputIter __l, const value_compare& __comp,
                    container_type&& __c)
        : c (std::move (__c)), comp (__comp)
    {
        c.insert (c.end (), __f, __l);
        std::make_heap (c.begin (), c.end (), comp);
    }

    priority_queue (const priority_queue&) = default;
    priority_queue (priority_queue&&) = default;
    priority_queue& operator= (const priority_queue&) = default;
    priority_queue& operator= (priority_queue&& __q)
        noexcept (is_nothrow_move_assignable<container_type>::value
                  && is_nothrow_move_assignable<value_compare>::value)
    {
        c = std::move (__q.c);
        comp = std::move (__q.comp);
        return *this;
    }

    template <class _Alloc _RWSTD_C11_IF_ALLOC (_Alloc)>
    explicit priority_queue (const _Alloc& __a) : c (__a), comp () { }
    template <class _Alloc _RWSTD_C11_IF_ALLOC (_Alloc)>
    priority_queue (const value_compare& __comp, const _Alloc& __a)
        : c (__a), comp (__comp) { }
    template <class _Alloc _RWSTD_C11_IF_ALLOC (_Alloc)>
    priority_queue (const value_compare& __comp, const container_type& __c,
                    const _Alloc& __a)
        : c (__c, __a), comp (__comp) { std::make_heap (c.begin (), c.end (), comp); }
    template <class _Alloc _RWSTD_C11_IF_ALLOC (_Alloc)>
    priority_queue (const value_compare& __comp, container_type&& __c, const _Alloc& __a)
        : c (std::move (__c), __a), comp (__comp)
    { std::make_heap (c.begin (), c.end (), comp); }
    template <class _Alloc _RWSTD_C11_IF_ALLOC (_Alloc)>
    priority_queue (const priority_queue& __q, const _Alloc& __a)
        : c (__q.c, __a), comp (__q.comp) { }
    template <class _Alloc _RWSTD_C11_IF_ALLOC (_Alloc)>
    priority_queue (priority_queue&& __q, const _Alloc& __a)
        : c (std::move (__q.c), __a), comp (std::move (__q.comp)) { }

    bool empty () const { return c.empty (); }
    size_type size () const { return c.size (); }
    const_reference top () const { return c.front (); }

    void push (const value_type& __v)
    {
        c.push_back (__v);
        std::push_heap (c.begin (), c.end (), comp);
    }
    void push (value_type&& __v)
    {
        c.push_back (std::move (__v));
        std::push_heap (c.begin (), c.end (), comp);
    }
    template <class... _Args>
    void emplace (_Args&&... __args)
    {
        c.emplace_back (std::forward<_Args>(__args)...);
        std::push_heap (c.begin (), c.end (), comp);
    }
    void pop ()
    {
        std::pop_heap (c.begin (), c.end (), comp);
        c.pop_back ();
    }

    void swap (priority_queue& __q)
        noexcept (__rw_c11::__is_nothrow_swappable<container_type>::value
                  && __rw_c11::__is_nothrow_swappable<value_compare>::value)
    {
        using std::swap;
        swap (c, __q.c);
        swap (comp, __q.comp);
    }
};

template <class _Tp, class _Container, class _Compare>
inline typename enable_if<__rw_c11::__is_swappable<_Container>::value
                          && __rw_c11::__is_swappable<_Compare>::value>::type
swap (priority_queue<_Tp, _Container, _Compare>& __x,
      priority_queue<_Tp, _Container, _Compare>& __y)
    noexcept (noexcept (__x.swap (__y)))
{ __x.swap (__y); }

template <class _Tp, class _Container, class _Compare, class _Alloc>
struct uses_allocator<priority_queue<_Tp, _Container, _Compare>, _Alloc>
    : uses_allocator<_Container, _Alloc> { };

}   // namespace std

#endif   // _RWSTD_RW_C11_QUEUE_H_INCLUDED
