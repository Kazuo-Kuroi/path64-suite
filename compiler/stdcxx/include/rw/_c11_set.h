// -*- C++ -*-
/***************************************************************************
 *
 * _c11_set.h - C++11 and C++14 set and multiset [set], [multiset]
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

#ifndef _RWSTD_RW_C11_SET_H_INCLUDED
#define _RWSTD_RW_C11_SET_H_INCLUDED

#include <rw/_c11_tree.h>
#include <rw/_funcbase.h>

namespace std {

namespace __rw_c11 {
struct __set_key
{
    static const bool __pair_key = false;
    template <class _Tp>
    const _Tp& operator() (const _Tp& __v) const noexcept { return __v; }
};
}

// the members set and multiset share
#define _RWSTD_C11_SET_COMMON(_Class)                                          \
public:                                                                        \
    typedef _Key key_type;                                                     \
    typedef _Key value_type;                                                   \
    typedef _Compare key_compare;                                              \
    typedef _Compare value_compare;                                            \
    typedef _Alloc allocator_type;                                             \
    typedef value_type& reference;                                             \
    typedef const value_type& const_reference;                                 \
    typedef typename allocator_traits<_Alloc>::pointer pointer;                \
    typedef typename allocator_traits<_Alloc>::const_pointer const_pointer;    \
    typedef typename allocator_traits<_Alloc>::size_type size_type;            \
    typedef typename allocator_traits<_Alloc>::difference_type difference_type; \
                                                                               \
private:                                                                       \
    typedef __rw_c11::__tree<value_type, _Key, __rw_c11::__set_key, _Compare, _Alloc> _Tree; \
    _Tree __t;                                                                 \
                                                                               \
    template <class _Kp>                                                       \
    struct __transparent                                                       \
        : __rw_c11::__is_transparent<_Compare, _Kp> { };                       \
                                                                               \
public:                                                                        \
    /* the elements are constant: iterator is const_iterator */                \
    typedef typename _Tree::const_iterator iterator;                           \
    typedef typename _Tree::const_iterator const_iterator;                     \
    typedef std::reverse_iterator<iterator> reverse_iterator;                  \
    typedef std::reverse_iterator<const_iterator> const_reverse_iterator;      \
                                                                               \
    /* [set.cons] */                                                           \
    _Class () : __t (_Compare (), _Alloc ()) { }                               \
    explicit _Class (const _Compare& __c, const _Alloc& __a = _Alloc ())       \
        : __t (__c, __a) { }                                                   \
    explicit _Class (const _Alloc& __a) : __t (_Compare (), __a) { }           \
    template <class _InputIter>                                                \
    _Class (_InputIter __first, _InputIter __last,                             \
            const _Compare& __c = _Compare (), const _Alloc& __a = _Alloc ())  \
        : __t (__c, __a) { insert (__first, __last); }                         \
    template <class _InputIter>                                                \
    _Class (_InputIter __first, _InputIter __last, const _Alloc& __a)          \
        : __t (_Compare (), __a) { insert (__first, __last); }                 \
    _Class (const _Class& __s) : __t (__s.__t) { }                             \
    _Class (const _Class& __s, const _Alloc& __a) : __t (__s.__t, __a) { }     \
    _Class (_Class&& __s)                                                      \
        noexcept (is_nothrow_copy_constructible<_Compare>::value)              \
        : __t (std::move (__s.__t)) { }                                        \
    _Class (_Class&& __s, const _Alloc& __a) : __t (std::move (__s.__t), __a) { } \
    _Class (initializer_list<value_type> __il, const _Compare& __c = _Compare (), \
            const _Alloc& __a = _Alloc ())                                     \
        : __t (__c, __a) { insert (__il.begin (), __il.end ()); }              \
    _Class (initializer_list<value_type> __il, const _Alloc& __a)              \
        : __t (_Compare (), __a) { insert (__il.begin (), __il.end ()); }      \
                                                                               \
    _Class& operator= (const _Class& __s) { __t = __s.__t; return *this; }     \
    _Class& operator= (_Class&& __s)                                           \
        noexcept (noexcept (declval<_Tree&>() = declval<_Tree&&>()))           \
    { __t = std::move (__s.__t); return *this; }                               \
    _Class& operator= (initializer_list<value_type> __il)                      \
    {                                                                          \
        __t.clear ();                                                          \
        insert (__il.begin (), __il.end ());                                   \
        return *this;                                                          \
    }                                                                          \
                                                                               \
    allocator_type get_allocator () const noexcept { return __t.get_allocator (); } \
                                                                               \
    const_iterator begin () const noexcept { return __t.begin (); }            \
    const_iterator end () const noexcept { return __t.end (); }                \
    const_reverse_iterator rbegin () const noexcept                            \
    { return const_reverse_iterator (end ()); }                                \
    const_reverse_iterator rend () const noexcept                              \
    { return const_reverse_iterator (begin ()); }                              \
    const_iterator cbegin () const noexcept { return begin (); }               \
    const_iterator cend () const noexcept { return end (); }                   \
    const_reverse_iterator crbegin () const noexcept { return rbegin (); }     \
    const_reverse_iterator crend () const noexcept { return rend (); }         \
                                                                               \
    bool empty () const noexcept { return __t.empty (); }                      \
    size_type size () const noexcept { return __t.size (); }                   \
    size_type max_size () const noexcept { return __t.max_size (); }           \
                                                                               \
    iterator erase (const_iterator __pos) { return __t.erase (__pos); }        \
    iterator erase (const_iterator __first, const_iterator __last)             \
    { return __t.erase (__first, __last); }                                    \
    void clear () noexcept { __t.clear (); }                                   \
    template <class _InputIter>                                                \
    void insert (_InputIter __first, _InputIter __last)                        \
    {                                                                          \
        for (; __first != __last; ++__first)                                   \
            __insert_one (*__first);                                           \
    }                                                                          \
    void insert (initializer_list<value_type> __il)                            \
    { insert (__il.begin (), __il.end ()); }                                   \
                                                                               \
    key_compare key_comp () const { return __t.key_comp (); }                  \
    value_compare value_comp () const { return __t.key_comp (); }              \
                                                                               \
    const_iterator find (const key_type& __k) const { return __t.find (__k); } \
    const_iterator lower_bound (const key_type& __k) const                     \
    { return __t.lower_bound (__k); }                                          \
    const_iterator upper_bound (const key_type& __k) const                     \
    { return __t.upper_bound (__k); }                                          \
    pair<const_iterator, const_iterator> equal_range (const key_type& __k) const \
    { return __t.equal_range (__k); }                                          \
    _RWSTD_C11_SET_TRANSPARENT                                                 \
                                                                               \
    void swap (_Class& __s) noexcept (noexcept (declval<_Tree&>().swap (declval<_Tree&>()))) \
    { __t.swap (__s.__t); }

#if __cplusplus >= 201402L
#  define _RWSTD_C11_SET_TRANSPARENT                                           \
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type> \
    const_iterator find (const _Kp& __k) const { return __t.find (__k); }      \
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type> \
    const_iterator lower_bound (const _Kp& __k) const { return __t.lower_bound (__k); } \
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type> \
    const_iterator upper_bound (const _Kp& __k) const { return __t.upper_bound (__k); } \
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type> \
    pair<const_iterator, const_iterator> equal_range (const _Kp& __k) const    \
    { return __t.equal_range (__k); }                                          \
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type> \
    size_type count (const _Kp& __k) const { return __t.__count_multi (__k); }
#else
#  define _RWSTD_C11_SET_TRANSPARENT
#endif

template <class _Key, class _Compare = less<_Key>, class _Alloc = allocator<_Key> >
class set
{
    _RWSTD_C11_SET_COMMON (set)

public:
    template <class... _Args>
    pair<iterator, bool> emplace (_Args&&... __args)
    { return __t.__emplace_unique (std::forward<_Args>(__args)...); }
    template <class... _Args>
    iterator emplace_hint (const_iterator __hint, _Args&&... __args)
    { return __t.__emplace_hint_unique (__hint, std::forward<_Args>(__args)...); }

    pair<iterator, bool> insert (const value_type& __v) { return __t.__insert_unique (__v); }
    pair<iterator, bool> insert (value_type&& __v)
    { return __t.__insert_unique (std::move (__v)); }
    iterator insert (const_iterator __hint, const value_type& __v)
    { return __t.__insert_hint_unique (__hint, __v); }
    iterator insert (const_iterator __hint, value_type&& __v)
    { return __t.__insert_hint_unique (__hint, std::move (__v)); }

    size_type erase (const key_type& __k) { return __t.__erase_unique (__k); }
    size_type count (const key_type& __k) const { return __t.__count_unique (__k); }

private:
    // range insertion copies (const value_type&) or moves, as libc++
    template <class _Vp>
    void __insert_one (_Vp&& __v) { insert (cend (), std::forward<_Vp>(__v)); }
};

template <class _Key, class _Compare = less<_Key>, class _Alloc = allocator<_Key> >
class multiset
{
    _RWSTD_C11_SET_COMMON (multiset)

public:
    template <class... _Args>
    iterator emplace (_Args&&... __args)
    { return __t.__emplace_multi (std::forward<_Args>(__args)...); }
    template <class... _Args>
    iterator emplace_hint (const_iterator __hint, _Args&&... __args)
    { return __t.__emplace_hint_multi (__hint, std::forward<_Args>(__args)...); }

    iterator insert (const value_type& __v) { return __t.__emplace_multi (__v); }
    iterator insert (value_type&& __v) { return __t.__emplace_multi (std::move (__v)); }
    iterator insert (const_iterator __hint, const value_type& __v)
    { return __t.__emplace_hint_multi (__hint, __v); }
    iterator insert (const_iterator __hint, value_type&& __v)
    { return __t.__emplace_hint_multi (__hint, std::move (__v)); }

    size_type erase (const key_type& __k) { return __t.__erase_multi (__k); }
    size_type count (const key_type& __k) const { return __t.__count_multi (__k); }

private:
    // range insertion emplaces, as libc++
    template <class _Vp>
    void __insert_one (_Vp&& __v) { emplace_hint (cend (), std::forward<_Vp>(__v)); }
};

#undef _RWSTD_C11_SET_COMMON
#undef _RWSTD_C11_SET_TRANSPARENT

#define _RWSTD_C11_SET_RELOPS(_Class)                                          \
template <class _Key, class _Compare, class _Alloc>                            \
inline bool operator== (const _Class<_Key, _Compare, _Alloc>& __x,             \
                        const _Class<_Key, _Compare, _Alloc>& __y)             \
{ return __x.size () == __y.size () && std::equal (__x.begin (), __x.end (), __y.begin ()); } \
template <class _Key, class _Compare, class _Alloc>                            \
inline bool operator!= (const _Class<_Key, _Compare, _Alloc>& __x,             \
                        const _Class<_Key, _Compare, _Alloc>& __y)             \
{ return !(__x == __y); }                                                      \
template <class _Key, class _Compare, class _Alloc>                            \
inline bool operator< (const _Class<_Key, _Compare, _Alloc>& __x,              \
                       const _Class<_Key, _Compare, _Alloc>& __y)              \
{                                                                              \
    return std::lexicographical_compare (__x.begin (), __x.end (),            \
                                         __y.begin (), __y.end ());            \
}                                                                              \
template <class _Key, class _Compare, class _Alloc>                            \
inline bool operator> (const _Class<_Key, _Compare, _Alloc>& __x,              \
                       const _Class<_Key, _Compare, _Alloc>& __y)              \
{ return __y < __x; }                                                          \
template <class _Key, class _Compare, class _Alloc>                            \
inline bool operator<= (const _Class<_Key, _Compare, _Alloc>& __x,             \
                        const _Class<_Key, _Compare, _Alloc>& __y)             \
{ return !(__y < __x); }                                                       \
template <class _Key, class _Compare, class _Alloc>                            \
inline bool operator>= (const _Class<_Key, _Compare, _Alloc>& __x,             \
                        const _Class<_Key, _Compare, _Alloc>& __y)             \
{ return !(__x < __y); }                                                       \
template <class _Key, class _Compare, class _Alloc>                            \
inline void swap (_Class<_Key, _Compare, _Alloc>& __x,                         \
                  _Class<_Key, _Compare, _Alloc>& __y)                         \
    noexcept (noexcept (__x.swap (__y)))                                       \
{ __x.swap (__y); }

_RWSTD_C11_SET_RELOPS (set)
_RWSTD_C11_SET_RELOPS (multiset)
#undef _RWSTD_C11_SET_RELOPS

}   // namespace std

#endif   // _RWSTD_RW_C11_SET_H_INCLUDED
