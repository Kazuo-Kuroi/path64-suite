// -*- C++ -*-
/***************************************************************************
 *
 * _c11_map.h - C++11 and C++14 map and multimap [map], [multimap]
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

#ifndef _RWSTD_RW_C11_MAP_H_INCLUDED
#define _RWSTD_RW_C11_MAP_H_INCLUDED

#include <rw/_c11_tree.h>
#include <rw/_funcbase.h>
#include <stdexcept>

namespace std {

namespace __rw_c11 {
struct __map_key
{
    static const bool __pair_key = true;
    template <class _Pp>
    const typename _Pp::first_type& operator() (const _Pp& __p) const noexcept
    { return __p.first; }
};

[[noreturn]] inline void __throw_map_at ()
{
#ifndef _RWSTD_NO_EXCEPTIONS
    throw out_of_range ("map::at: key not found");
#else
    __builtin_abort ();
#endif
}
}   // namespace __rw_c11

// the members map and multimap share; _Multi: multimap
#define _RWSTD_C11_MAP_COMMON(_Class)                                          \
public:                                                                        \
    typedef _Key key_type;                                                     \
    typedef _Tp mapped_type;                                                   \
    typedef pair<const _Key, _Tp> value_type;                                  \
    typedef _Compare key_compare;                                              \
    typedef _Alloc allocator_type;                                             \
    typedef value_type& reference;                                             \
    typedef const value_type& const_reference;                                 \
    typedef typename allocator_traits<_Alloc>::pointer pointer;                \
    typedef typename allocator_traits<_Alloc>::const_pointer const_pointer;    \
    typedef typename allocator_traits<_Alloc>::size_type size_type;            \
    typedef typename allocator_traits<_Alloc>::difference_type difference_type; \
                                                                               \
private:                                                                       \
    typedef __rw_c11::__tree<value_type, _Key, __rw_c11::__map_key, _Compare, _Alloc> _Tree; \
    _Tree __t;                                                                 \
                                                                               \
    template <class _Kp>                                                       \
    struct __transparent                                                       \
        : __rw_c11::__is_transparent<_Compare, _Kp> { };                       \
                                                                               \
public:                                                                        \
    typedef typename _Tree::iterator iterator;                                 \
    typedef typename _Tree::const_iterator const_iterator;                     \
    typedef std::reverse_iterator<iterator> reverse_iterator;                  \
    typedef std::reverse_iterator<const_iterator> const_reverse_iterator;      \
                                                                               \
    class value_compare                                                        \
    {                                                                          \
        friend class _Class;                                                   \
    protected:                                                                 \
        _Compare comp;                                                         \
        value_compare (_Compare __c) : comp (__c) { }                          \
    public:                                                                    \
        typedef bool result_type;                                              \
        typedef value_type first_argument_type;                                \
        typedef value_type second_argument_type;                               \
        bool operator() (const value_type& __x, const value_type& __y) const   \
        { return comp (__x.first, __y.first); }                                \
    };                                                                         \
                                                                               \
    /* [map.cons] */                                                           \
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
    _Class (const _Class& __m) : __t (__m.__t) { }                             \
    _Class (const _Class& __m, const _Alloc& __a) : __t (__m.__t, __a) { }     \
    _Class (_Class&& __m)                                                      \
        noexcept (is_nothrow_copy_constructible<_Compare>::value)              \
        : __t (std::move (__m.__t)) { }                                        \
    _Class (_Class&& __m, const _Alloc& __a) : __t (std::move (__m.__t), __a) { } \
    _Class (initializer_list<value_type> __il, const _Compare& __c = _Compare (), \
            const _Alloc& __a = _Alloc ())                                     \
        : __t (__c, __a) { insert (__il.begin (), __il.end ()); }              \
    _Class (initializer_list<value_type> __il, const _Alloc& __a)              \
        : __t (_Compare (), __a) { insert (__il.begin (), __il.end ()); }      \
                                                                               \
    _Class& operator= (const _Class& __m) { __t = __m.__t; return *this; }     \
    _Class& operator= (_Class&& __m)                                           \
        noexcept (noexcept (declval<_Tree&>() = declval<_Tree&&>()))           \
    { __t = std::move (__m.__t); return *this; }                               \
    _Class& operator= (initializer_list<value_type> __il)                      \
    {                                                                          \
        __t.clear ();                                                          \
        insert (__il.begin (), __il.end ());                                   \
        return *this;                                                          \
    }                                                                          \
                                                                               \
    allocator_type get_allocator () const noexcept { return __t.get_allocator (); } \
                                                                               \
    /* iterators */                                                            \
    iterator begin () noexcept { return __t.begin (); }                        \
    const_iterator begin () const noexcept { return __t.begin (); }            \
    iterator end () noexcept { return __t.end (); }                            \
    const_iterator end () const noexcept { return __t.end (); }                \
    reverse_iterator rbegin () noexcept { return reverse_iterator (end ()); }  \
    const_reverse_iterator rbegin () const noexcept                            \
    { return const_reverse_iterator (end ()); }                                \
    reverse_iterator rend () noexcept { return reverse_iterator (begin ()); }  \
    const_reverse_iterator rend () const noexcept                              \
    { return const_reverse_iterator (begin ()); }                              \
    const_iterator cbegin () const noexcept { return begin (); }               \
    const_iterator cend () const noexcept { return end (); }                   \
    const_reverse_iterator crbegin () const noexcept { return rbegin (); }     \
    const_reverse_iterator crend () const noexcept { return rend (); }         \
                                                                               \
    /* capacity */                                                             \
    bool empty () const noexcept { return __t.empty (); }                      \
    size_type size () const noexcept { return __t.size (); }                   \
    size_type max_size () const noexcept { return __t.max_size (); }           \
                                                                               \
    /* modifiers */                                                            \
    iterator erase (const_iterator __pos) { return __t.erase (__pos); }        \
    iterator erase (iterator __pos) { return __t.erase (__pos); }              \
    iterator erase (const_iterator __first, const_iterator __last)             \
    { return __t.erase (__first, __last); }                                    \
    void clear () noexcept { __t.clear (); }                                   \
    template <class _InputIter>                                                \
    void insert (_InputIter __first, _InputIter __last)                        \
    {                                                                          \
        for (; __first != __last; ++__first)                                   \
            insert (cend (), *__first);                                        \
    }                                                                          \
    void insert (initializer_list<value_type> __il)                            \
    { insert (__il.begin (), __il.end ()); }                                   \
                                                                               \
    /* observers */                                                            \
    key_compare key_comp () const { return __t.key_comp (); }                  \
    value_compare value_comp () const { return value_compare (__t.key_comp ()); } \
                                                                               \
    /* operations */                                                           \
    iterator find (const key_type& __k) { return __t.find (__k); }             \
    const_iterator find (const key_type& __k) const { return __t.find (__k); } \
    iterator lower_bound (const key_type& __k) { return __t.lower_bound (__k); } \
    const_iterator lower_bound (const key_type& __k) const                     \
    { return __t.lower_bound (__k); }                                          \
    iterator upper_bound (const key_type& __k) { return __t.upper_bound (__k); } \
    const_iterator upper_bound (const key_type& __k) const                     \
    { return __t.upper_bound (__k); }                                          \
    pair<iterator, iterator> equal_range (const key_type& __k)                 \
    { return __t.equal_range (__k); }                                          \
    pair<const_iterator, const_iterator> equal_range (const key_type& __k) const \
    { return __t.equal_range (__k); }                                          \
    _RWSTD_C11_MAP_TRANSPARENT                                                 \
                                                                               \
    void swap (_Class& __m) noexcept (noexcept (declval<_Tree&>().swap (declval<_Tree&>()))) \
    { __t.swap (__m.__t); }

#if __cplusplus >= 201402L
// C++14 heterogeneous lookup with a transparent comparison
#  define _RWSTD_C11_MAP_TRANSPARENT                                           \
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type> \
    iterator find (const _Kp& __k) { return __t.find (__k); }                  \
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type> \
    const_iterator find (const _Kp& __k) const { return __t.find (__k); }      \
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type> \
    iterator lower_bound (const _Kp& __k) { return __t.lower_bound (__k); }    \
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type> \
    const_iterator lower_bound (const _Kp& __k) const { return __t.lower_bound (__k); } \
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type> \
    iterator upper_bound (const _Kp& __k) { return __t.upper_bound (__k); }    \
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type> \
    const_iterator upper_bound (const _Kp& __k) const { return __t.upper_bound (__k); } \
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type> \
    pair<iterator, iterator> equal_range (const _Kp& __k)                      \
    { return __t.equal_range (__k); }                                          \
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type> \
    pair<const_iterator, const_iterator> equal_range (const _Kp& __k) const    \
    { return __t.equal_range (__k); }
#else
#  define _RWSTD_C11_MAP_TRANSPARENT
#endif

template <class _Key, class _Tp, class _Compare = less<_Key>,
          class _Alloc = allocator<pair<const _Key, _Tp> > >
class map
{
    _RWSTD_C11_MAP_COMMON (map)

public:
    // [map.access]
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
            __rw_c11::__throw_map_at ();
        return __i->second;
    }
    const mapped_type& at (const key_type& __k) const
    {
        const_iterator __i = find (__k);
        if (__i == end ())
            __rw_c11::__throw_map_at ();
        return __i->second;
    }

    // [map.modifiers]
    template <class... _Args>
    pair<iterator, bool> emplace (_Args&&... __args)
    { return __t.__emplace_unique (std::forward<_Args>(__args)...); }
    template <class... _Args>
    iterator emplace_hint (const_iterator __hint, _Args&&... __args)
    { return __t.__emplace_hint_unique (__hint, std::forward<_Args>(__args)...); }

    pair<iterator, bool> insert (const value_type& __v) { return __t.__insert_unique (__v); }
    pair<iterator, bool> insert (value_type&& __v)
    { return __t.__insert_unique (std::move (__v)); }
    // (not for value_type itself: insert (const value_type&) copies)
    template <class _Pp, class = typename enable_if<
        is_constructible<value_type, _Pp&&>::value
        && !is_same<typename decay<_Pp>::type, value_type>::value>::type>
    pair<iterator, bool> insert (_Pp&& __p)
    { return __t.__emplace_unique (std::forward<_Pp>(__p)); }
    iterator insert (const_iterator __hint, const value_type& __v)
    { return __t.__insert_hint_unique (__hint, __v); }
    iterator insert (const_iterator __hint, value_type&& __v)
    { return __t.__insert_hint_unique (__hint, std::move (__v)); }
    template <class _Pp, class = typename enable_if<
        is_constructible<value_type, _Pp&&>::value
        && !is_same<typename decay<_Pp>::type, value_type>::value>::type>
    iterator insert (const_iterator __hint, _Pp&& __p)
    { return __t.__emplace_hint_unique (__hint, std::forward<_Pp>(__p)); }

    size_type erase (const key_type& __k) { return __t.__erase_unique (__k); }

    size_type count (const key_type& __k) const { return __t.__count_unique (__k); }
#if __cplusplus >= 201402L
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type>
    size_type count (const _Kp& __k) const { return __t.__count_multi (__k); }
#endif
};

template <class _Key, class _Tp, class _Compare = less<_Key>,
          class _Alloc = allocator<pair<const _Key, _Tp> > >
class multimap
{
    _RWSTD_C11_MAP_COMMON (multimap)

public:
    // [multimap.modifiers]
    template <class... _Args>
    iterator emplace (_Args&&... __args)
    { return __t.__emplace_multi (std::forward<_Args>(__args)...); }
    template <class... _Args>
    iterator emplace_hint (const_iterator __hint, _Args&&... __args)
    { return __t.__emplace_hint_multi (__hint, std::forward<_Args>(__args)...); }

    iterator insert (const value_type& __v) { return __t.__emplace_multi (__v); }
    iterator insert (value_type&& __v) { return __t.__emplace_multi (std::move (__v)); }
    template <class _Pp, class = typename enable_if<
        is_constructible<value_type, _Pp&&>::value>::type>
    iterator insert (_Pp&& __p) { return __t.__emplace_multi (std::forward<_Pp>(__p)); }
    iterator insert (const_iterator __hint, const value_type& __v)
    { return __t.__emplace_hint_multi (__hint, __v); }
    iterator insert (const_iterator __hint, value_type&& __v)
    { return __t.__emplace_hint_multi (__hint, std::move (__v)); }
    template <class _Pp, class = typename enable_if<
        is_constructible<value_type, _Pp&&>::value>::type>
    iterator insert (const_iterator __hint, _Pp&& __p)
    { return __t.__emplace_hint_multi (__hint, std::forward<_Pp>(__p)); }

    size_type erase (const key_type& __k) { return __t.__erase_multi (__k); }

    size_type count (const key_type& __k) const { return __t.__count_multi (__k); }
#if __cplusplus >= 201402L
    template <class _Kp, class = typename enable_if<__transparent<_Kp>::value>::type>
    size_type count (const _Kp& __k) const { return __t.__count_multi (__k); }
#endif
};

#undef _RWSTD_C11_MAP_COMMON
#undef _RWSTD_C11_MAP_TRANSPARENT

#define _RWSTD_C11_MAP_RELOPS(_Class)                                          \
template <class _Key, class _Tp, class _Compare, class _Alloc>                 \
inline bool operator== (const _Class<_Key, _Tp, _Compare, _Alloc>& __x,        \
                        const _Class<_Key, _Tp, _Compare, _Alloc>& __y)        \
{ return __x.size () == __y.size () && std::equal (__x.begin (), __x.end (), __y.begin ()); } \
template <class _Key, class _Tp, class _Compare, class _Alloc>                 \
inline bool operator!= (const _Class<_Key, _Tp, _Compare, _Alloc>& __x,        \
                        const _Class<_Key, _Tp, _Compare, _Alloc>& __y)        \
{ return !(__x == __y); }                                                      \
template <class _Key, class _Tp, class _Compare, class _Alloc>                 \
inline bool operator< (const _Class<_Key, _Tp, _Compare, _Alloc>& __x,         \
                       const _Class<_Key, _Tp, _Compare, _Alloc>& __y)         \
{                                                                              \
    return std::lexicographical_compare (__x.begin (), __x.end (),            \
                                         __y.begin (), __y.end ());            \
}                                                                              \
template <class _Key, class _Tp, class _Compare, class _Alloc>                 \
inline bool operator> (const _Class<_Key, _Tp, _Compare, _Alloc>& __x,         \
                       const _Class<_Key, _Tp, _Compare, _Alloc>& __y)         \
{ return __y < __x; }                                                          \
template <class _Key, class _Tp, class _Compare, class _Alloc>                 \
inline bool operator<= (const _Class<_Key, _Tp, _Compare, _Alloc>& __x,        \
                        const _Class<_Key, _Tp, _Compare, _Alloc>& __y)        \
{ return !(__y < __x); }                                                       \
template <class _Key, class _Tp, class _Compare, class _Alloc>                 \
inline bool operator>= (const _Class<_Key, _Tp, _Compare, _Alloc>& __x,        \
                        const _Class<_Key, _Tp, _Compare, _Alloc>& __y)        \
{ return !(__x < __y); }                                                       \
template <class _Key, class _Tp, class _Compare, class _Alloc>                 \
inline void swap (_Class<_Key, _Tp, _Compare, _Alloc>& __x,                    \
                  _Class<_Key, _Tp, _Compare, _Alloc>& __y)                    \
    noexcept (noexcept (__x.swap (__y)))                                       \
{ __x.swap (__y); }

_RWSTD_C11_MAP_RELOPS (map)
_RWSTD_C11_MAP_RELOPS (multimap)
#undef _RWSTD_C11_MAP_RELOPS

}   // namespace std

#endif   // _RWSTD_RW_C11_MAP_H_INCLUDED
