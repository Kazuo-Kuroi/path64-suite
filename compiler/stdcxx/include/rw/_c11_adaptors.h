// -*- C++ -*-
/***************************************************************************
 *
 * _c11_adaptors.h - C++11 and C++14 container adaptors: stack, queue,
 *                   priority_queue [container.adaptors]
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

#ifndef _RWSTD_RW_C11_ADAPTORS_H_INCLUDED
#define _RWSTD_RW_C11_ADAPTORS_H_INCLUDED

#include <rw/_defs.h>
#include <memory>
#include <functional>
#include <utility>
#include <rw/_heap.h>

namespace std {

// the allocator-extended constructors exist when the container uses the
// allocator ([container.adaptors] 3)
#define _RWSTD_C11_IF_ALLOC(_Alloc) \
    , class = typename enable_if<uses_allocator<container_type, _Alloc>::value>::type

#define _RWSTD_C11_SEQ_ADAPTOR(_Class, _Default, _Top)                         \
template <class _Tp, class _Container = _Default<_Tp> >                         \
class _Class                                                                   \
{                                                                              \
public:                                                                        \
    typedef _Container container_type;                                         \
    typedef typename container_type::value_type value_type;                    \
    typedef typename container_type::reference reference;                      \
    typedef typename container_type::const_reference const_reference;          \
    typedef typename container_type::size_type size_type;                      \
    static_assert (is_same<_Tp, value_type>::value,                            \
                   "the container's value_type must be T");                    \
                                                                               \
protected:                                                                     \
    container_type c;                                                          \
                                                                               \
public:                                                                        \
    _Class () : c () { }                                                       \
    explicit _Class (const container_type& __c) : c (__c) { }                  \
    explicit _Class (container_type&& __c) : c (std::move (__c)) { }           \
    _Class (const _Class&) = default;                                          \
    _Class (_Class&&) = default;                                               \
    _Class& operator= (const _Class&) = default;                               \
    _Class& operator= (_Class&& __q)                                           \
        noexcept (is_nothrow_move_assignable<container_type>::value)           \
    { c = std::move (__q.c); return *this; }                                   \
                                                                               \
    template <class _Alloc _RWSTD_C11_IF_ALLOC (_Alloc)>                       \
    explicit _Class (const _Alloc& __a) : c (__a) { }                          \
    template <class _Alloc _RWSTD_C11_IF_ALLOC (_Alloc)>                       \
    _Class (const container_type& __c, const _Alloc& __a) : c (__c, __a) { }   \
    template <class _Alloc _RWSTD_C11_IF_ALLOC (_Alloc)>                       \
    _Class (container_type&& __c, const _Alloc& __a)                           \
        : c (std::move (__c), __a) { }                                         \
    template <class _Alloc _RWSTD_C11_IF_ALLOC (_Alloc)>                       \
    _Class (const _Class& __q, const _Alloc& __a) : c (__q.c, __a) { }         \
    template <class _Alloc _RWSTD_C11_IF_ALLOC (_Alloc)>                       \
    _Class (_Class&& __q, const _Alloc& __a) : c (std::move (__q.c), __a) { }  \
                                                                               \
    bool empty () const { return c.empty (); }                                 \
    size_type size () const { return c.size (); }                              \
    _Top                                                                       \
    void push (const value_type& __v) { c.push_back (__v); }                   \
    void push (value_type&& __v) { c.push_back (std::move (__v)); }            \
    template <class... _Args>                                                  \
    void emplace (_Args&&... __args)                                           \
    { c.emplace_back (std::forward<_Args>(__args)...); }                       \
                                                                               \
    void swap (_Class& __q)                                                    \
        noexcept (__rw_c11::__is_nothrow_swappable<container_type>::value)     \
    {                                                                          \
        using std::swap;                                                       \
        swap (c, __q.c);                                                       \
    }                                                                          \
                                                                               \
    template <class _T1, class _C1>                                            \
    friend bool operator== (const _Class<_T1, _C1>&, const _Class<_T1, _C1>&); \
    template <class _T1, class _C1>                                            \
    friend bool operator< (const _Class<_T1, _C1>&, const _Class<_T1, _C1>&);  \
};                                                                             \
                                                                               \
template <class _Tp, class _Container>                                         \
inline bool operator== (const _Class<_Tp, _Container>& __x,                    \
                        const _Class<_Tp, _Container>& __y)                    \
{ return __x.c == __y.c; }                                                     \
template <class _Tp, class _Container>                                         \
inline bool operator< (const _Class<_Tp, _Container>& __x,                     \
                       const _Class<_Tp, _Container>& __y)                     \
{ return __x.c < __y.c; }                                                      \
template <class _Tp, class _Container>                                         \
inline bool operator!= (const _Class<_Tp, _Container>& __x,                    \
                        const _Class<_Tp, _Container>& __y)                    \
{ return !(__x == __y); }                                                      \
template <class _Tp, class _Container>                                         \
inline bool operator> (const _Class<_Tp, _Container>& __x,                     \
                       const _Class<_Tp, _Container>& __y)                     \
{ return __y < __x; }                                                          \
template <class _Tp, class _Container>                                         \
inline bool operator>= (const _Class<_Tp, _Container>& __x,                    \
                        const _Class<_Tp, _Container>& __y)                    \
{ return !(__x < __y); }                                                       \
template <class _Tp, class _Container>                                         \
inline bool operator<= (const _Class<_Tp, _Container>& __x,                    \
                        const _Class<_Tp, _Container>& __y)                    \
{ return !(__y < __x); }                                                       \
template <class _Tp, class _Container>                                         \
inline typename enable_if<__rw_c11::__is_swappable<_Container>::value>::type   \
swap (_Class<_Tp, _Container>& __x, _Class<_Tp, _Container>& __y)              \
    noexcept (noexcept (__x.swap (__y)))                                       \
{ __x.swap (__y); }                                                            \
template <class _Tp, class _Container, class _Alloc>                           \
struct uses_allocator<_Class<_Tp, _Container>, _Alloc>                         \
    : uses_allocator<_Container, _Alloc> { };

}   // namespace std

#endif   // _RWSTD_RW_C11_ADAPTORS_H_INCLUDED
