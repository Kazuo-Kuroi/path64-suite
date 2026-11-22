// -*- C++ -*-
/***************************************************************************
 *
 * _c11_unordered.h - C++11 and C++14 unordered_map, unordered_multimap,
 *                    unordered_set, unordered_multiset [unord]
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

#ifndef _RWSTD_RW_C11_UNORDERED_H_INCLUDED
#define _RWSTD_RW_C11_UNORDERED_H_INCLUDED

#include <rw/_c11_hashtable.h>
#include <tuple>
#include <algorithm>

namespace std {

namespace __rw_c11 {
[[noreturn]] inline void __throw_unordered_map_at ()
{
#ifndef _RWSTD_NO_EXCEPTIONS
    throw out_of_range ("unordered_map::at: key not found");
#else
    __builtin_abort ();
#endif
}
}   // namespace __rw_c11

// the C++14 constructors with a bucket count and an allocator
#if __cplusplus >= 201402L
#  define _RWSTD_C11_UNORD_CXX14_CTORS(_Class)                                 \
    _Class (size_type __n, const allocator_type& __a)                          \
        : __t (__n, hasher (), key_equal (), __a) { }                          \
    _Class (size_type __n, const hasher& __h, const allocator_type& __a)       \
        : __t (__n, __h, key_equal (), __a) { }                                \
    template <class _InputIter>                                                \
    _Class (_InputIter __first, _InputIter __last, size_type __n,              \
            const allocator_type& __a)                                         \
        : __t (__n, hasher (), key_equal (), __a) { insert (__first, __last); } \
    template <class _InputIter>                                                \
    _Class (_InputIter __first, _InputIter __last, size_type __n,              \
            const hasher& __h, const allocator_type& __a)                      \
        : __t (__n, __h, key_equal (), __a) { insert (__first, __last); }      \
    _Class (initializer_list<value_type> __il, size_type __n,                  \
            const allocator_type& __a)                                         \
        : __t (__n, hasher (), key_equal (), __a)                              \
    { insert (__il.begin (), __il.end ()); }                                   \
    _Class (initializer_list<value_type> __il, size_type __n,                  \
            const hasher& __h, const allocator_type& __a)                      \
        : __t (__n, __h, key_equal (), __a)                                    \
    { insert (__il.begin (), __il.end ()); }
#else
#  define _RWSTD_C11_UNORD_CXX14_CTORS(_Class)
#endif

// the members all four share; _Iter and _LIter: the (local) iterators,
// constant for the sets
#define _RWSTD_C11_UNORD_COMMON(_Class, _Value, _KeyOf, _Iter, _LIter)         \
public:                                                                        \
    typedef _Key key_type;                                                     \
    typedef _Value value_type;                                                 \
    typedef _Hash hasher;                                                      \
    typedef _Pred key_equal;                                                   \
    typedef _Alloc allocator_type;                                             \
    typedef value_type& reference;                                             \
    typedef const value_type& const_reference;                                 \
    typedef typename allocator_traits<_Alloc>::pointer pointer;                \
    typedef typename allocator_traits<_Alloc>::const_pointer const_pointer;    \
    typedef typename allocator_traits<_Alloc>::size_type size_type;            \
    typedef typename allocator_traits<_Alloc>::difference_type difference_type; \
                                                                               \
private:                                                                       \
    typedef __rw_c11::__hash_table<value_type, _Key, __rw_c11::_KeyOf,         \
                                   _Hash, _Pred, _Alloc> _Table;               \
    _Table __t;                                                                \
                                                                               \
public:                                                                        \
    typedef typename _Table::_Iter iterator;                                   \
    typedef typename _Table::const_iterator const_iterator;                    \
    typedef typename _Table::_LIter local_iterator;                            \
    typedef typename _Table::const_local_iterator const_local_iterator;        \
                                                                               \
    /* [unord.req] construction */                                             \
    _Class () : __t (0, hasher (), key_equal (), allocator_type ()) { }        \
    explicit _Class (size_type __n, const hasher& __h = hasher (),             \
                     const key_equal& __e = key_equal (),                      \
                     const allocator_type& __a = allocator_type ())            \
        : __t (__n, __h, __e, __a) { }                                         \
    explicit _Class (const allocator_type& __a)                                \
        : __t (0, hasher (), key_equal (), __a) { }                            \
    template <class _InputIter>                                                \
    _Class (_InputIter __first, _InputIter __last, size_type __n = 0,          \
            const hasher& __h = hasher (), const key_equal& __e = key_equal (), \
            const allocator_type& __a = allocator_type ())                     \
        : __t (__n, __h, __e, __a) { insert (__first, __last); }               \
    _Class (const _Class& __u) : __t (__u.__t) { }                             \
    _Class (const _Class& __u, const allocator_type& __a) : __t (__u.__t, __a) { } \
    _Class (_Class&& __u) noexcept (is_nothrow_move_constructible<_Table>::value) \
        : __t (std::move (__u.__t)) { }                                        \
    _Class (_Class&& __u, const allocator_type& __a)                           \
        : __t (std::move (__u.__t), __a) { }                                   \
    _Class (initializer_list<value_type> __il, size_type __n = 0,              \
            const hasher& __h = hasher (), const key_equal& __e = key_equal (), \
            const allocator_type& __a = allocator_type ())                     \
        : __t (__n, __h, __e, __a) { insert (__il.begin (), __il.end ()); }    \
    _RWSTD_C11_UNORD_CXX14_CTORS (_Class)                                      \
                                                                               \
    _Class& operator= (const _Class& __u) { __t = __u.__t; return *this; }     \
    _Class& operator= (_Class&& __u)                                           \
        noexcept (is_nothrow_move_assignable<_Table>::value)                   \
    { __t = std::move (__u.__t); return *this; }                               \
    _Class& operator= (initializer_list<value_type> __il)                      \
    {                                                                          \
        __t.clear ();                                                          \
        insert (__il.begin (), __il.end ());                                   \
        return *this;                                                          \
    }                                                                          \
                                                                               \
    allocator_type get_allocator () const noexcept { return __t.get_allocator (); } \
                                                                               \
    bool empty () const noexcept { return __t.empty (); }                      \
    size_type size () const noexcept { return __t.size (); }                   \
    size_type max_size () const noexcept { return __t.max_size (); }           \
                                                                               \
    iterator begin () noexcept { return __t.begin (); }                        \
    iterator end () noexcept { return __t.end (); }                            \
    const_iterator begin () const noexcept { return __t.begin (); }            \
    const_iterator end () const noexcept { return __t.end (); }                \
    const_iterator cbegin () const noexcept { return __t.begin (); }           \
    const_iterator cend () const noexcept { return __t.end (); }               \
                                                                               \
    template <class _InputIter>                                                \
    void insert (_InputIter __first, _InputIter __last)                        \
    {                                                                          \
        for (; __first != __last; ++__first)                                   \
            __insert_one (*__first);                                           \
    }                                                                          \
    void insert (initializer_list<value_type> __il)                            \
    { insert (__il.begin (), __il.end ()); }                                   \
                                                                               \
    iterator erase (const_iterator __p) { return __t.erase (__p); }            \
    iterator erase (const_iterator __first, const_iterator __last)             \
    { return __t.erase (__first, __last); }                                    \
    void clear () noexcept { __t.clear (); }                                   \
                                                                               \
    void swap (_Class& __u) noexcept (noexcept (declval<_Table&>().swap (declval<_Table&>()))) \
    { __t.swap (__u.__t); }                                                    \
                                                                               \
    hasher hash_function () const { return __t.hash_function (); }            \
    key_equal key_eq () const { return __t.key_eq (); }                        \
                                                                               \
    iterator find (const key_type& __k) { return __t.find (__k); }             \
    const_iterator find (const key_type& __k) const { return __t.find (__k); } \
                                                                               \
    size_type bucket_count () const noexcept { return __t.bucket_count (); }   \
    size_type max_bucket_count () const noexcept { return __t.max_bucket_count (); } \
    size_type bucket_size (size_type __n) const { return __t.bucket_size (__n); } \
    size_type bucket (const key_type& __k) const { return __t.bucket (__k); }  \
    local_iterator begin (size_type __n) { return __t.begin (__n); }           \
    local_iterator end (size_type __n) { return __t.end (__n); }               \
    const_local_iterator begin (size_type __n) const { return __t.begin (__n); } \
    const_local_iterator end (size_type __n) const { return __t.end (__n); }   \
    const_local_iterator cbegin (size_type __n) const { return __t.begin (__n); } \
    const_local_iterator cend (size_type __n) const { return __t.end (__n); }  \
                                                                               \
    float load_factor () const noexcept { return __t.load_factor (); }         \
    float max_load_factor () const noexcept { return __t.max_load_factor (); } \
    void max_load_factor (float __z) { __t.max_load_factor (__z); }            \
    void rehash (size_type __n) { __t.rehash (__n); }                          \
    void reserve (size_type __n) { __t.reserve (__n); }

// the parts of the unique and the multi containers
#define _RWSTD_C11_UNORD_UNIQUE                                                \
    template <class... _Args>                                                  \
    pair<iterator, bool> emplace (_Args&&... __args)                           \
    { return __t.__emplace_unique (std::forward<_Args>(__args)...); }          \
    template <class... _Args>                                                  \
    iterator emplace_hint (const_iterator, _Args&&... __args)                  \
    { return __t.__emplace_unique (std::forward<_Args>(__args)...).first; }    \
    pair<iterator, bool> insert (const value_type& __v)                        \
    { return __t.__emplace_unique (__v); }                                     \
    pair<iterator, bool> insert (value_type&& __v)                             \
    { return __t.__emplace_unique (std::move (__v)); }                         \
    iterator insert (const_iterator, const value_type& __v)                    \
    { return __t.__emplace_unique (__v).first; }                               \
    iterator insert (const_iterator, value_type&& __v)                         \
    { return __t.__emplace_unique (std::move (__v)).first; }                   \
    size_type erase (const key_type& __k) { return __t.__erase_unique (__k); } \
    size_type count (const key_type& __k) const { return __t.__count_unique (__k); } \
    pair<iterator, iterator> equal_range (const key_type& __k)                 \
    { return __t.__equal_range_unique (__k); }                                 \
    pair<const_iterator, const_iterator> equal_range (const key_type& __k) const \
    { return __t.__equal_range_unique (__k); }                                 \
private:                                                                       \
    template <class _Vp>                                                       \
    void __insert_one (_Vp&& __v)                                              \
    {                                                                          \
        __t.__emplace_unique (static_cast<typename                                \
            __rw_c11::__insert_arg<value_type, _Vp>::type>(__v));              \
    } \
public:

#define _RWSTD_C11_UNORD_MULTI                                                 \
    template <class... _Args>                                                  \
    iterator emplace (_Args&&... __args)                                       \
    { return __t.__emplace_multi (std::forward<_Args>(__args)...); }           \
    template <class... _Args>                                                  \
    iterator emplace_hint (const_iterator __hint, _Args&&... __args)           \
    { return __t.__emplace_hint_multi (__hint, std::forward<_Args>(__args)...); } \
    iterator insert (const value_type& __v) { return __t.__emplace_multi (__v); } \
    iterator insert (value_type&& __v)                                         \
    { return __t.__emplace_multi (std::move (__v)); }                          \
    iterator insert (const_iterator __hint, const value_type& __v)             \
    { return __t.__emplace_hint_multi (__hint, __v); }                         \
    iterator insert (const_iterator __hint, value_type&& __v)                  \
    { return __t.__emplace_hint_multi (__hint, std::move (__v)); }             \
    size_type erase (const key_type& __k) { return __t.__erase_multi (__k); }  \
    size_type count (const key_type& __k) const { return __t.__count_multi (__k); } \
    pair<iterator, iterator> equal_range (const key_type& __k)                 \
    { return __t.__equal_range_multi (__k); }                                  \
    pair<const_iterator, const_iterator> equal_range (const key_type& __k) const \
    { return __t.__equal_range_multi (__k); }                                  \
private:                                                                       \
    template <class _Vp>                                                       \
    void __insert_one (_Vp&& __v)                                              \
    {                                                                          \
        __t.__emplace_multi (std::forward<_Vp>(__v));                          \
    } \
public:

#define _RWSTD_C11_UNORD_PAIR pair<const _Key, _Tp>

// [unord.map]
template <class _Key, class _Tp, class _Hash = hash<_Key>,
          class _Pred = equal_to<_Key>,
          class _Alloc = allocator<pair<const _Key, _Tp> > >
class unordered_map
{
    _RWSTD_C11_UNORD_COMMON (unordered_map, _RWSTD_C11_UNORD_PAIR, __hash_map_key,
                             iterator, local_iterator)
    typedef _Tp mapped_type;
    _RWSTD_C11_UNORD_UNIQUE

    template <class _Pp, class = typename enable_if<
        is_constructible<value_type, _Pp&&>::value>::type>
    pair<iterator, bool> insert (_Pp&& __p)
    { return __t.__emplace_unique (static_cast<typename __rw_c11::__insert_arg<value_type, _Pp>::type>(__p)); }
    template <class _Pp, class = typename enable_if<
        is_constructible<value_type, _Pp&&>::value>::type>
    iterator insert (const_iterator, _Pp&& __p)
    { return __t.__emplace_unique (static_cast<typename __rw_c11::__insert_arg<value_type, _Pp>::type>(__p)).first; }

    // (an iterator is not taken as a key)
    iterator erase (iterator __p) { return __t.erase (__p); }

    // [unord.map.elem]
    mapped_type& operator[] (const key_type& __k)
    {
        return __t.__emplace_unique_key (__k, piecewise_construct,
                                         std::forward_as_tuple (__k),
                                         tuple<>()).first->second;
    }
    mapped_type& operator[] (key_type&& __k)
    {
        return __t.__emplace_unique_key (__k, piecewise_construct,
                                         std::forward_as_tuple (std::move (__k)),
                                         tuple<>()).first->second;
    }
    mapped_type& at (const key_type& __k)
    {
        iterator __i = find (__k);
        if (__i == end ())
            __rw_c11::__throw_unordered_map_at ();
        return __i->second;
    }
    const mapped_type& at (const key_type& __k) const
    {
        const_iterator __i = find (__k);
        if (__i == end ())
            __rw_c11::__throw_unordered_map_at ();
        return __i->second;
    }
};

// [unord.multimap]
template <class _Key, class _Tp, class _Hash = hash<_Key>,
          class _Pred = equal_to<_Key>,
          class _Alloc = allocator<pair<const _Key, _Tp> > >
class unordered_multimap
{
    _RWSTD_C11_UNORD_COMMON (unordered_multimap, _RWSTD_C11_UNORD_PAIR,
                             __hash_map_key, iterator, local_iterator)
    typedef _Tp mapped_type;
    _RWSTD_C11_UNORD_MULTI

    template <class _Pp, class = typename enable_if<
        is_constructible<value_type, _Pp&&>::value>::type>
    iterator insert (_Pp&& __p) { return __t.__emplace_multi (std::forward<_Pp>(__p)); }
    template <class _Pp, class = typename enable_if<
        is_constructible<value_type, _Pp&&>::value>::type>
    iterator insert (const_iterator __hint, _Pp&& __p)
    { return __t.__emplace_hint_multi (__hint, std::forward<_Pp>(__p)); }

    iterator erase (iterator __p) { return __t.erase (__p); }
};

// [unord.set]: the elements are constant
template <class _Key, class _Hash = hash<_Key>, class _Pred = equal_to<_Key>,
          class _Alloc = allocator<_Key> >
class unordered_set
{
    _RWSTD_C11_UNORD_COMMON (unordered_set, _Key, __hash_set_key,
                             const_iterator, const_local_iterator)
    _RWSTD_C11_UNORD_UNIQUE
};

// [unord.multiset]
template <class _Key, class _Hash = hash<_Key>, class _Pred = equal_to<_Key>,
          class _Alloc = allocator<_Key> >
class unordered_multiset
{
    _RWSTD_C11_UNORD_COMMON (unordered_multiset, _Key, __hash_set_key,
                             const_iterator, const_local_iterator)
    _RWSTD_C11_UNORD_MULTI
};

#undef _RWSTD_C11_UNORD_CXX14_CTORS
#undef _RWSTD_C11_UNORD_COMMON
#undef _RWSTD_C11_UNORD_UNIQUE
#undef _RWSTD_C11_UNORD_MULTI
#undef _RWSTD_C11_UNORD_PAIR

// [unord.req] 12: equal when they hold the same elements, each group of
// equal keys a permutation of the other's
namespace __rw_c11 {
template <class _Up, class _Kp>
bool __unord_equal (const _Up& __x, const _Up& __y, _Kp __key)
{
    if (__x.size () != __y.size ())
        return false;
    typedef typename _Up::const_iterator _Iter;
    for (_Iter __i = __x.begin (), __e = __x.end (); __i != __e; ) {
        pair<_Iter, _Iter> __xr = __x.equal_range (__key (*__i));
        pair<_Iter, _Iter> __yr = __y.equal_range (__key (*__i));
        if (std::distance (__xr.first, __xr.second)
            != std::distance (__yr.first, __yr.second)
            || !std::is_permutation (__xr.first, __xr.second, __yr.first))
            return false;
        __i = __xr.second;
    }
    return true;
}
}   // namespace __rw_c11

#define _RWSTD_C11_UNORD_OPS(_Class, _Params, _Args, _KeyOf)                  \
template <_Params>                                                             \
inline bool operator== (const _Class<_Args>& __x, const _Class<_Args>& __y)    \
{ return __rw_c11::__unord_equal (__x, __y, __rw_c11::_KeyOf ()); }            \
template <_Params>                                                             \
inline bool operator!= (const _Class<_Args>& __x, const _Class<_Args>& __y)    \
{ return !(__x == __y); }                                                      \
template <_Params>                                                             \
inline void swap (_Class<_Args>& __x, _Class<_Args>& __y)                      \
    noexcept (noexcept (__x.swap (__y)))                                       \
{ __x.swap (__y); }

#define _RWSTD_C11_UNORD_MPARAMS class _Key, class _Tp, class _Hash, class _Pred, class _Alloc
#define _RWSTD_C11_UNORD_MARGS _Key, _Tp, _Hash, _Pred, _Alloc
#define _RWSTD_C11_UNORD_SPARAMS class _Key, class _Hash, class _Pred, class _Alloc
#define _RWSTD_C11_UNORD_SARGS _Key, _Hash, _Pred, _Alloc

_RWSTD_C11_UNORD_OPS (unordered_map, _RWSTD_C11_UNORD_MPARAMS, _RWSTD_C11_UNORD_MARGS,
                      __hash_map_key)
_RWSTD_C11_UNORD_OPS (unordered_multimap, _RWSTD_C11_UNORD_MPARAMS, _RWSTD_C11_UNORD_MARGS,
                      __hash_map_key)
_RWSTD_C11_UNORD_OPS (unordered_set, _RWSTD_C11_UNORD_SPARAMS, _RWSTD_C11_UNORD_SARGS,
                      __hash_set_key)
_RWSTD_C11_UNORD_OPS (unordered_multiset, _RWSTD_C11_UNORD_SPARAMS, _RWSTD_C11_UNORD_SARGS,
                      __hash_set_key)

#undef _RWSTD_C11_UNORD_OPS
#undef _RWSTD_C11_UNORD_MPARAMS
#undef _RWSTD_C11_UNORD_MARGS
#undef _RWSTD_C11_UNORD_SPARAMS
#undef _RWSTD_C11_UNORD_SARGS

}   // namespace std

#endif   // _RWSTD_RW_C11_UNORDERED_H_INCLUDED
