// -*- C++ -*-
/***************************************************************************
 *
 * _c11_hashtable.h - the hash table of the C++11 and C++14 unordered
 *                    containers [unord]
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
 * The design follows libc++ 8 (University of Illinois/NCSA or MIT
 * license; see LICENSE-libcxx.txt): all the nodes on one singly-linked
 * list, each bucket pointing to the node before its first node; prime
 * (or power of two) bucket counts; the same growth.
 *
 **************************************************************************/

#ifndef _RWSTD_RW_C11_HASHTABLE_H_INCLUDED
#define _RWSTD_RW_C11_HASHTABLE_H_INCLUDED

#include <rw/_defs.h>
#include <memory>
#include <functional>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <rw/_iterator.h>
#include <rw/_algobase.h>

namespace std {

namespace __rw_c11 {

struct __hash_link
{
    __hash_link* __next;
};

template <class _Tp>
struct __hash_node : __hash_link
{
    size_t __hash;
    union { _Tp __value; };   // constructed and destroyed by the table
    __hash_node () { }
    ~__hash_node () { }
};

// the smallest prime >= n
inline size_t __next_prime (size_t __n)
{
    if (__n <= 2)
        return 2;
    if (__n % 2 == 0)
        ++__n;
    for (;; __n += 2) {
        bool __prime = true;
        for (size_t __d = 3; __d <= __n / __d; __d += 2)
            if (__n % __d == 0) {
                __prime = false;
                break;
            }
        if (__prime)
            return __n;
    }
}

inline bool __is_hash_power2 (size_t __bc) noexcept
{
    return __bc > 2 && !(__bc & (__bc - 1));
}

inline size_t __constrain_hash (size_t __h, size_t __bc) noexcept
{
    return !(__bc & (__bc - 1)) ? __h & (__bc - 1) : (__h < __bc ? __h : __h % __bc);
}

inline size_t __next_hash_pow2 (size_t __n) noexcept
{
    if (__n < 2)
        return __n;
    size_t __p = 1;
    while (__p < __n)
        __p <<= 1;
    return __p;
}

// how the unique containers' insert passes its argument on: a value_type
// other than a non-const rvalue as const value_type& (a copy), as libc++
// (its allocator tests look)
template <class _Vt, class _Pp> struct __insert_arg { typedef _Pp&& type; };
template <class _Vt> struct __insert_arg<_Vt, _Vt&> { typedef const _Vt& type; };
template <class _Vt> struct __insert_arg<_Vt, const _Vt> { typedef const _Vt& type; };

// the keys of the elements: of unordered_map's pairs, of unordered_set's
// values
struct __hash_map_key
{
    static const bool __pair_key = true;
    template <class _Pp>
    const typename _Pp::first_type& operator() (const _Pp& __p) const noexcept
    { return __p.first; }
};

struct __hash_set_key
{
    static const bool __pair_key = false;
    template <class _Tp>
    const _Tp& operator() (const _Tp& __v) const noexcept { return __v; }
};

template <class _Tp, class _Key, class _KeyOf, class _Hash, class _Eq, class _Alloc>
class __hash_table;

}   // namespace __rw_c11

// iterators in namespace std (unqualified next () etc. find std's)
template <class _Tp, class _Ptr, class _Ref, class _Diff>
class __rw_hash_iterator
{
    template <class, class, class, class> friend class __rw_hash_iterator;
    template <class, class, class, class, class, class>
    friend class __rw_c11::__hash_table;
    typedef __rw_c11::__hash_link __hash_link;

    __hash_link* __n;

    explicit __rw_hash_iterator (const __hash_link* __p) noexcept
        : __n (const_cast<__hash_link*>(__p)) { }

public:
    typedef forward_iterator_tag iterator_category;
    typedef _Tp                  value_type;
    typedef _Diff                difference_type;
    typedef _Ptr                 pointer;
    typedef _Ref                 reference;

    __rw_hash_iterator () noexcept : __n (0) { }

    template <class _P2, class _R2, class = typename enable_if<
        is_convertible<_P2, _Ptr>::value && !is_same<_P2, _Ptr>::value>::type>
    __rw_hash_iterator (const __rw_hash_iterator<_Tp, _P2, _R2, _Diff>& __i) noexcept
        : __n (__i.__n) { }

    reference operator* () const
    { return static_cast<__rw_c11::__hash_node<_Tp>*>(__n)->__value; }
    pointer operator-> () const
    {
        return pointer_traits<pointer>::pointer_to (
            static_cast<__rw_c11::__hash_node<_Tp>*>(__n)->__value);
    }

    __rw_hash_iterator& operator++ () { __n = __n->__next; return *this; }
    __rw_hash_iterator operator++ (int) { __rw_hash_iterator __t (*this); ++*this; return __t; }

    template <class _P2, class _R2>
    bool operator== (const __rw_hash_iterator<_Tp, _P2, _R2, _Diff>& __i) const noexcept
    { return __n == __i.__n; }
    template <class _P2, class _R2>
    bool operator!= (const __rw_hash_iterator<_Tp, _P2, _R2, _Diff>& __i) const noexcept
    { return __n != __i.__n; }
};

// local iterators: the nodes of one bucket
template <class _Tp, class _Ptr, class _Ref, class _Diff>
class __rw_hash_local_iterator
{
    template <class, class, class, class> friend class __rw_hash_local_iterator;
    template <class, class, class, class, class, class>
    friend class __rw_c11::__hash_table;
    typedef __rw_c11::__hash_link __hash_link;

    __hash_link* __n;
    size_t __bucket;
    size_t __bucket_count;

    __rw_hash_local_iterator (const __hash_link* __p, size_t __b, size_t __bc) noexcept
        : __n (const_cast<__hash_link*>(__p)), __bucket (__b), __bucket_count (__bc)
    {
        if (__n && __rw_c11::__constrain_hash (__hash (), __bc) != __b)
            __n = 0;
    }

    size_t __hash () const
    { return static_cast<__rw_c11::__hash_node<_Tp>*>(__n)->__hash; }

public:
    typedef forward_iterator_tag iterator_category;
    typedef _Tp                  value_type;
    typedef _Diff                difference_type;
    typedef _Ptr                 pointer;
    typedef _Ref                 reference;

    __rw_hash_local_iterator () noexcept : __n (0), __bucket (0), __bucket_count (0) { }

    template <class _P2, class _R2, class = typename enable_if<
        is_convertible<_P2, _Ptr>::value && !is_same<_P2, _Ptr>::value>::type>
    __rw_hash_local_iterator (const __rw_hash_local_iterator<_Tp, _P2, _R2, _Diff>& __i)
        noexcept
        : __n (__i.__n), __bucket (__i.__bucket), __bucket_count (__i.__bucket_count) { }

    reference operator* () const
    { return static_cast<__rw_c11::__hash_node<_Tp>*>(__n)->__value; }
    pointer operator-> () const
    {
        return pointer_traits<pointer>::pointer_to (
            static_cast<__rw_c11::__hash_node<_Tp>*>(__n)->__value);
    }

    __rw_hash_local_iterator& operator++ ()
    {
        __n = __n->__next;
        if (__n && __rw_c11::__constrain_hash (__hash (), __bucket_count) != __bucket)
            __n = 0;
        return *this;
    }
    __rw_hash_local_iterator operator++ (int)
    { __rw_hash_local_iterator __t (*this); ++*this; return __t; }

    template <class _P2, class _R2>
    bool operator== (const __rw_hash_local_iterator<_Tp, _P2, _R2, _Diff>& __i) const noexcept
    { return __n == __i.__n; }
    template <class _P2, class _R2>
    bool operator!= (const __rw_hash_local_iterator<_Tp, _P2, _R2, _Diff>& __i) const noexcept
    { return __n != __i.__n; }
};

namespace __rw_c11 {

template <class _Tp, class _Key, class _KeyOf, class _Hash, class _Eq, class _Alloc>
class __hash_table
{
public:
    typedef _Tp value_type;
    typedef _Key key_type;
    typedef _Hash hasher;
    typedef _Eq key_equal;
    typedef _Alloc allocator_type;
    typedef allocator_traits<allocator_type> _ATraits;
    typedef typename _ATraits::size_type size_type;
    typedef typename _ATraits::difference_type difference_type;
    typedef typename _ATraits::pointer pointer;
    typedef typename _ATraits::const_pointer const_pointer;

    typedef __rw_hash_iterator<_Tp, pointer, _Tp&, difference_type> iterator;
    typedef __rw_hash_iterator<_Tp, const_pointer, const _Tp&, difference_type>
        const_iterator;
    typedef __rw_hash_local_iterator<_Tp, pointer, _Tp&, difference_type> local_iterator;
    typedef __rw_hash_local_iterator<_Tp, const_pointer, const _Tp&, difference_type>
        const_local_iterator;

private:
    typedef __hash_node<_Tp> _Node;
    typedef typename _ATraits::template rebind_alloc<_Node> _NodeAlloc;
    typedef allocator_traits<_NodeAlloc> _NTraits;
    typedef typename _ATraits::template rebind_alloc<__hash_link*> _BucketAlloc;
    typedef allocator_traits<_BucketAlloc> _BTraits;

    // the hasher, the equality and the node allocator, usually empty, as
    // bases
    struct _Fns : _Hash, _Eq
    {
        _Fns (const _Hash& __h, const _Eq& __e) : _Hash (__h), _Eq (__e) { }
    };
    struct _Impl : _NodeAlloc, _Fns
    {
        __hash_link* __before_begin_next;   // __hash_link is just next
        __hash_link** __buckets;
        size_type __bucket_count;
        size_type __size;
        float __max_load;

        _Impl (const _Hash& __h, const _Eq& __e, const _NodeAlloc& __a)
            : _NodeAlloc (__a), _Fns (__h, __e), __before_begin_next (0),
              __buckets (0), __bucket_count (0), __size (0), __max_load (1.0f) { }
        _Impl (const _Hash& __h, const _Eq& __e, _NodeAlloc&& __a)
            : _NodeAlloc (std::move (__a)), _Fns (__h, __e), __before_begin_next (0),
              __buckets (0), __bucket_count (0), __size (0), __max_load (1.0f) { }
    };

    _Impl __impl;

    _NodeAlloc& __nalloc () noexcept { return __impl; }
    const _NodeAlloc& __nalloc () const noexcept { return __impl; }
    _Hash& __hash_fn () noexcept { return __impl; }
    const _Hash& __hash_fn () const noexcept { return __impl; }
    _Eq& __eq_fn () noexcept { return __impl; }
    const _Eq& __eq_fn () const noexcept { return __impl; }

    // the before-begin link: the list head (a __hash_link is only its next)
    __hash_link* __bb () noexcept
    { return reinterpret_cast<__hash_link*>(&__impl.__before_begin_next); }
    const __hash_link* __bb () const noexcept
    { return reinterpret_cast<const __hash_link*>(&__impl.__before_begin_next); }

    static _Node* __node (__hash_link* __l) noexcept { return static_cast<_Node*>(__l); }
    static const _Node* __node (const __hash_link* __l) noexcept
    { return static_cast<const _Node*>(__l); }
    static const _Key& __key (const __hash_link* __l)
    { return _KeyOf ()(__node (__l)->__value); }

    template <class _Kp>
    size_t __hash_of (const _Kp& __k) const { return __hash_fn ()(__k); }

    // nodes
    template <class... _Args>
    _Node* __make_node (_Args&&... __args)
    {
        _Node* __p = __rw_c11::__raw_address (_NTraits::allocate (__nalloc (), 1));
        ::new ((void*)__p) _Node ();
        __p->__next = 0;
#ifndef _RWSTD_NO_EXCEPTIONS
        try {
#endif
            allocator_type __va (__nalloc ());
            _ATraits::construct (__va, std::addressof (__p->__value),
                                 std::forward<_Args>(__args)...);
#ifndef _RWSTD_NO_EXCEPTIONS
        }
        catch (...) {
            __free_storage (__p);
            throw;
        }
        try {
#endif
            __p->__hash = __hash_of (_KeyOf ()(__p->__value));
#ifndef _RWSTD_NO_EXCEPTIONS
        }
        catch (...) {
            __destroy_node (__p);
            throw;
        }
#endif
        return __p;
    }

    void __free_storage (_Node* __p) noexcept
    {
        __p->~_Node ();
        _NTraits::deallocate (__nalloc (),
            pointer_traits<typename _NTraits::pointer>::pointer_to (*__p), 1);
    }

    void __destroy_node (__hash_link* __l) noexcept
    {
        _Node* __p = __node (__l);
        allocator_type __va (__nalloc ());
        _ATraits::destroy (__va, std::addressof (__p->__value));
        __free_storage (__p);
    }

    void __free_nodes (__hash_link* __l) noexcept
    {
        while (__l) {
            __hash_link* __n = __l->__next;
            __destroy_node (__l);
            __l = __n;
        }
    }

    void __free_buckets () noexcept
    {
        if (__impl.__buckets) {
            _BucketAlloc __ba (__nalloc ());
            _BTraits::deallocate (__ba, pointer_traits<typename _BTraits::pointer>::pointer_to (
                                            *__impl.__buckets), __impl.__bucket_count);
            __impl.__buckets = 0;
        }
    }

    // the bucket array of __nbc buckets, all nodes linked in again
    void __do_rehash (size_type __nbc)
    {
        __hash_link** __nb = 0;
        if (__nbc) {
            if (__nbc > _BTraits::max_size (_BucketAlloc (__nalloc ())))
                __throw_length ();
            _BucketAlloc __ba (__nalloc ());
            __nb = __rw_c11::__raw_address (_BTraits::allocate (__ba, __nbc));
            for (size_type __i = 0; __i != __nbc; ++__i)
                __nb [__i] = 0;
        }
        __free_buckets ();
        __impl.__buckets = __nb;
        __impl.__bucket_count = __nbc;
        if (!__nbc)
            return;
        __hash_link* __pp = __bb ();
        __hash_link* __cp = __pp->__next;
        if (!__cp)
            return;
        size_type __phash = __constrain_hash (__node (__cp)->__hash, __nbc);
        __nb [__phash] = __pp;
        __pp = __cp;
        for (__cp = __cp->__next; __cp; __cp = __pp->__next) {
            size_type __chash = __constrain_hash (__node (__cp)->__hash, __nbc);
            if (__chash == __phash)
                __pp = __cp;
            else if (!__nb [__chash]) {
                __nb [__chash] = __pp;
                __pp = __cp;
                __phash = __chash;
            }
            else {
                // move the group of keys equal to *__cp after the bucket's head
                __hash_link* __np = __cp;
                while (__np->__next && __eq_fn ()(__key (__cp), __key (__np->__next)))
                    __np = __np->__next;
                __pp->__next = __np->__next;
                __np->__next = __nb [__chash]->__next;
                __nb [__chash]->__next = __cp;
            }
        }
    }

    [[noreturn]] static void __throw_length ()
    {
#ifndef _RWSTD_NO_EXCEPTIONS
        throw length_error ("unordered container: too many buckets");
#else
        __builtin_abort ();
#endif
    }

    // before inserting one more element
    void __grow_for (size_type __n)
    {
        size_type __bc = __impl.__bucket_count;
        if (__bc == 0 || float (__n) > float (__bc) * __impl.__max_load) {
            size_type __want = size_type (__ceil_f (float (__n) / __impl.__max_load));
            size_type __g = 2 * __bc + !__is_hash_power2 (__bc);
            rehash (__g > __want ? __g : __want);
        }
    }

    static float __ceil_f (float __x) noexcept
    {
        size_type __i = size_type (__x);
        return float (__i) < __x ? float (__i + 1) : float (__i);
    }

    // links a node into its bucket: at the bucket's head (unique keys),
    // or after its group of equal keys (multi); returns the node
    __hash_link* __link_unique (_Node* __n) noexcept
    {
        size_type __bc = __impl.__bucket_count;
        size_type __chash = __constrain_hash (__n->__hash, __bc);
        __hash_link* __pn = __impl.__buckets [__chash];
        if (!__pn) {
            __pn = __bb ();
            __n->__next = __pn->__next;
            __pn->__next = __n;
            __impl.__buckets [__chash] = __pn;
            if (__n->__next)
                __impl.__buckets [__constrain_hash (__node (__n->__next)->__hash, __bc)] = __n;
        }
        else {
            __n->__next = __pn->__next;
            __pn->__next = __n;
        }
        ++__impl.__size;
        return __n;
    }

    __hash_link* __link_multi (_Node* __n)
    {
        __grow_for (__impl.__size + 1);
        size_type __bc = __impl.__bucket_count;
        size_type __chash = __constrain_hash (__n->__hash, __bc);
        __hash_link* __pn = __impl.__buckets [__chash];
        if (!__pn)
            return __link_unique (__n);
        // after the last of the equal keys in the bucket, if any
        bool __found = false;
        for (; __pn->__next && __constrain_hash (__node (__pn->__next)->__hash, __bc) == __chash;
             __pn = __pn->__next) {
            bool __eq = __node (__pn->__next)->__hash == __n->__hash
                        && __eq_fn ()(__key (__pn->__next), _KeyOf ()(__n->__value));
            if (__found && !__eq)
                break;
            if (__eq)
                __found = true;
        }
        if (!__found)
            __pn = __impl.__buckets [__chash];
        __n->__next = __pn->__next;
        __pn->__next = __n;
        if (__n->__next) {
            size_type __nhash = __constrain_hash (__node (__n->__next)->__hash, __bc);
            if (__nhash != __chash)
                __impl.__buckets [__nhash] = __n;
        }
        ++__impl.__size;
        return __n;
    }

    // the node with key __k (hash __h), or null
    template <class _Kp>
    __hash_link* __find_node (const _Kp& __k, size_t __h) const
    {
        size_type __bc = __impl.__bucket_count;
        if (!__bc)
            return 0;
        size_type __chash = __constrain_hash (__h, __bc);
        __hash_link* __nd = __impl.__buckets [__chash];
        if (!__nd)
            return 0;
        for (__nd = __nd->__next; __nd; __nd = __nd->__next) {
            const _Node* __p = __node (__nd);
            if (__p->__hash == __h) {
                if (__eq_fn ()(__key (__nd), __k))
                    return __nd;
            }
            else if (__constrain_hash (__p->__hash, __bc) != __chash)
                break;
        }
        return 0;
    }

    void __copy_nodes (const __hash_table& __t)
    {
        // into a table with enough buckets: link each node as multi does,
        // keeping the order of equal keys
        for (const __hash_link* __l = __t.__bb ()->__next; __l; __l = __l->__next)
            __link_multi (__make_node (__node (__l)->__value));
    }

    void __move_nodes (__hash_table& __t)
    {
        for (__hash_link* __l = __t.__bb ()->__next; __l; __l = __l->__next)
            __link_multi (__make_moved_node (__node (__l)->__value));
    }

    template <class _K1, class _V1>
    _Node* __make_moved_node (pair<const _K1, _V1>& __v)
    {
        return __make_node (piecewise_construct,
                            std::forward_as_tuple (std::move (const_cast<_K1&>(__v.first))),
                            std::forward_as_tuple (std::move (__v.second)));
    }
    template <class _Vp>
    _Node* __make_moved_node (_Vp& __v) { return __make_node (std::move (__v)); }

    // steals the nodes and buckets of __t
    void __take (__hash_table& __t) noexcept
    {
        __impl.__before_begin_next = __t.__impl.__before_begin_next;
        __impl.__buckets = __t.__impl.__buckets;
        __impl.__bucket_count = __t.__impl.__bucket_count;
        __impl.__size = __t.__impl.__size;
        __impl.__max_load = __t.__impl.__max_load;
        if (__impl.__before_begin_next)
            __impl.__buckets [__constrain_hash (__node (__impl.__before_begin_next)->__hash,
                                                __impl.__bucket_count)] = __bb ();
        __t.__impl.__before_begin_next = 0;
        __t.__impl.__buckets = 0;
        __t.__impl.__bucket_count = 0;
        __t.__impl.__size = 0;
    }

public:
    __hash_table (size_type __n, const _Hash& __h, const _Eq& __e, const allocator_type& __a)
        : __impl (__h, __e, _NodeAlloc (__a))
    {
        if (__n)
            rehash (__n);
    }

    __hash_table (const __hash_table& __t)
        : __impl (__t.__hash_fn (), __t.__eq_fn (),
                  _NTraits::select_on_container_copy_construction (__t.__nalloc ()))
    {
        __impl.__max_load = __t.__impl.__max_load;
        rehash (__t.__impl.__bucket_count);
        __copy_nodes (__t);
    }

    __hash_table (const __hash_table& __t, const allocator_type& __a)
        : __impl (__t.__hash_fn (), __t.__eq_fn (), _NodeAlloc (__a))
    {
        __impl.__max_load = __t.__impl.__max_load;
        rehash (__t.__impl.__bucket_count);
        __copy_nodes (__t);
    }

    __hash_table (__hash_table&& __t)
        noexcept (is_nothrow_copy_constructible<_Hash>::value
                  && is_nothrow_copy_constructible<_Eq>::value)
        : __impl (__t.__hash_fn (), __t.__eq_fn (), std::move (__t.__nalloc ()))
    {
        __take (__t);
    }

    __hash_table (__hash_table&& __t, const allocator_type& __a)
        : __impl (__t.__hash_fn (), __t.__eq_fn (), _NodeAlloc (__a))
    {
        if (__nalloc () == __t.__nalloc ())
            __take (__t);
        else {
            __impl.__max_load = __t.__impl.__max_load;
            rehash (__t.__impl.__bucket_count);
            __move_nodes (__t);
            __t.clear ();
        }
    }

    ~__hash_table ()
    {
        __free_nodes (__impl.__before_begin_next);
        __free_buckets ();
    }

    __hash_table& operator= (const __hash_table& __t)
    {
        if (this != &__t) {
            clear ();
            __hash_fn () = __t.__hash_fn ();
            __eq_fn () = __t.__eq_fn ();
            __impl.__max_load = __t.__impl.__max_load;
            __copy_alloc (__t, typename _NTraits::propagate_on_container_copy_assignment ());
            __copy_nodes (__t);
        }
        return *this;
    }

    __hash_table& operator= (__hash_table&& __t)
        noexcept (_NTraits::propagate_on_container_move_assignment::value
                  && is_nothrow_move_assignable<_Hash>::value
                  && is_nothrow_move_assignable<_Eq>::value)
    {
        if (this != &__t) {
            clear ();
            __hash_fn () = std::move (__t.__hash_fn ());
            __eq_fn () = std::move (__t.__eq_fn ());
            __move_assign (__t, typename _NTraits::propagate_on_container_move_assignment ());
        }
        return *this;
    }

private:
    void __copy_alloc (const __hash_table& __t, true_type)
    {
        if (__nalloc () != __t.__nalloc ()) {
            __free_buckets ();
            __impl.__bucket_count = 0;
        }
        __nalloc () = __t.__nalloc ();
    }
    void __copy_alloc (const __hash_table&, false_type) { }

    void __move_assign (__hash_table& __t, true_type)
    {
        __free_buckets ();
        __impl.__bucket_count = 0;
        __nalloc () = std::move (__t.__nalloc ());
        __take (__t);
    }
    void __move_assign (__hash_table& __t, false_type)
    {
        if (__nalloc () == __t.__nalloc ()) {
            __free_buckets ();
            __impl.__bucket_count = 0;
            __take (__t);
        }
        else {
            __impl.__max_load = __t.__impl.__max_load;
            __move_nodes (__t);
            __t.clear ();
        }
    }

public:
    allocator_type get_allocator () const noexcept { return allocator_type (__nalloc ()); }
    hasher hash_function () const { return __hash_fn (); }
    key_equal key_eq () const { return __eq_fn (); }

    iterator begin () noexcept { return iterator (__impl.__before_begin_next); }
    const_iterator begin () const noexcept { return const_iterator (__impl.__before_begin_next); }
    iterator end () noexcept { return iterator (0); }
    const_iterator end () const noexcept { return const_iterator (0); }

    bool empty () const noexcept { return __impl.__size == 0; }
    size_type size () const noexcept { return __impl.__size; }
    size_type max_size () const noexcept
    {
        size_type __m = _NTraits::max_size (__nalloc ());
        size_type __d = size_type (numeric_limits<difference_type>::max ());
        return __m < __d ? __m : __d;
    }

    void clear () noexcept
    {
        if (__impl.__size) {
            __free_nodes (__impl.__before_begin_next);
            __impl.__before_begin_next = 0;
            for (size_type __i = 0; __i != __impl.__bucket_count; ++__i)
                __impl.__buckets [__i] = 0;
            __impl.__size = 0;
        }
    }

    void swap (__hash_table& __t)
        noexcept (__rw_c11::__is_nothrow_swappable<_Hash>::value
                  && __rw_c11::__is_nothrow_swappable<_Eq>::value)
    {
        using std::swap;
        swap (__hash_fn (), __t.__hash_fn ());
        swap (__eq_fn (), __t.__eq_fn ());
        __swap_alloc (__t, typename _NTraits::propagate_on_container_swap ());
        swap (__impl.__before_begin_next, __t.__impl.__before_begin_next);
        swap (__impl.__buckets, __t.__impl.__buckets);
        swap (__impl.__bucket_count, __t.__impl.__bucket_count);
        swap (__impl.__size, __t.__impl.__size);
        swap (__impl.__max_load, __t.__impl.__max_load);
        __fix_head ();
        __t.__fix_head ();
    }

private:
    void __swap_alloc (__hash_table& __t, true_type)
    {
        using std::swap;
        swap (__nalloc (), __t.__nalloc ());
    }
    void __swap_alloc (__hash_table&, false_type) { }

    // the first node's bucket points to this table's before-begin link
    void __fix_head () noexcept
    {
        if (__impl.__before_begin_next)
            __impl.__buckets [__constrain_hash (__node (__impl.__before_begin_next)->__hash,
                                                __impl.__bucket_count)] = __bb ();
    }

public:
    // [unord.req] bucket interface and hash policy
    size_type bucket_count () const noexcept { return __impl.__bucket_count; }
    size_type max_bucket_count () const noexcept
    { return _BTraits::max_size (_BucketAlloc (__nalloc ())); }
    size_type bucket_size (size_type __n) const
    {
        size_type __r = 0;
        for (const_local_iterator __i = begin (__n), __e = end (__n); __i != __e; ++__i)
            ++__r;
        return __r;
    }
    template <class _Kp>
    size_type bucket (const _Kp& __k) const
    { return __constrain_hash (__hash_of (__k), __impl.__bucket_count); }

    local_iterator begin (size_type __n)
    {
        __hash_link* __h = __impl.__buckets [__n];
        return local_iterator (__h ? __h->__next : 0, __n, __impl.__bucket_count);
    }
    local_iterator end (size_type __n)
    { return local_iterator (0, __n, __impl.__bucket_count); }
    const_local_iterator begin (size_type __n) const
    {
        __hash_link* __h = __impl.__buckets [__n];
        return const_local_iterator (__h ? __h->__next : 0, __n, __impl.__bucket_count);
    }
    const_local_iterator end (size_type __n) const
    { return const_local_iterator (0, __n, __impl.__bucket_count); }

    float load_factor () const noexcept
    {
        return __impl.__bucket_count ? float (__impl.__size) / float (__impl.__bucket_count)
                                     : 0.0f;
    }
    float max_load_factor () const noexcept { return __impl.__max_load; }
    void max_load_factor (float __z)
    {
        __impl.__max_load = __z > load_factor () ? __z : load_factor ();
    }

    void rehash (size_type __n)
    {
        if (__n == 1)
            __n = 2;
        else if (__n & (__n - 1))
            __n = __next_prime (__n);
        size_type __bc = __impl.__bucket_count;
        if (__n > __bc)
            __do_rehash (__n);
        else if (__n < __bc) {
            size_type __need = size_type (__ceil_f (float (__impl.__size) / __impl.__max_load));
            __need = __is_hash_power2 (__bc) && __need > 2 ? __next_hash_pow2 (__need)
                                                           : __next_prime (__need);
            if (__need > __n)
                __n = __need;
            if (__n < __bc)
                __do_rehash (__n);
        }
    }

    void reserve (size_type __n)
    {
        rehash (size_type (__ceil_f (float (__n) / __impl.__max_load)));
    }

    // [unord.req] insertion: _unique for map and set, _multi otherwise
    // a single argument (or a map's (key, mapped)) the key is taken from
    // without constructing a value, as libc++
    template <class _Arg, class = void>
    struct __extract : false_type { };
    template <class _Arg>
    struct __extract<_Arg, typename __rw_tt::__void_t<
        decltype (_KeyOf ()(declval<const _Arg&>()))>::type>
        : is_same<typename decay<decltype (_KeyOf ()(declval<const _Arg&>()))>::type,
                  key_type> { };
    template <class... _Args> struct __extractable : false_type { };
    template <class _Arg>
    struct __extractable<_Arg> : __extract<typename decay<_Arg>::type> { };
    template <class _A1, class _A2>
    struct __extractable<_A1, _A2>
        : integral_constant<bool, _KeyOf::__pair_key
                                  && is_same<typename decay<_A1>::type, key_type>::value> { };

    // the key looked up first: a node only when it is inserted
    template <class _Kp, class... _Args>
    pair<iterator, bool> __emplace_unique_key (const _Kp& __k, _Args&&... __args)
    {
        size_t __h = __hash_of (__k);
        if (__hash_link* __f = __find_node (__k, __h))
            return pair<iterator, bool>(iterator (__f), false);
        _Node* __n = __make_node (std::forward<_Args>(__args)...);
#ifndef _RWSTD_NO_EXCEPTIONS
        try {
#endif
            __grow_for (__impl.__size + 1);
#ifndef _RWSTD_NO_EXCEPTIONS
        }
        catch (...) {
            __destroy_node (__n);
            throw;
        }
#endif
        return pair<iterator, bool>(iterator (__link_unique (__n)), true);
    }

    template <class _Arg, class = typename enable_if<__extractable<_Arg>::value>::type>
    pair<iterator, bool> __emplace_unique (_Arg&& __arg)
    { return __emplace_unique_key (_KeyOf ()(__arg), std::forward<_Arg>(__arg)); }

    template <class _A1, class _A2, class = typename enable_if<
        __extractable<_A1, _A2>::value>::type>
    pair<iterator, bool> __emplace_unique (_A1&& __a1, _A2&& __a2)
    { return __emplace_unique_key (__a1, std::forward<_A1>(__a1), std::forward<_A2>(__a2)); }

    template <class... _Args, class = typename enable_if<
        !__extractable<_Args...>::value>::type, class = void>
    pair<iterator, bool> __emplace_unique (_Args&&... __args)
    {
        _Node* __n = __make_node (std::forward<_Args>(__args)...);
        if (__hash_link* __f = __find_node (_KeyOf ()(__n->__value), __n->__hash)) {
            __destroy_node (__n);
            return pair<iterator, bool>(iterator (__f), false);
        }
#ifndef _RWSTD_NO_EXCEPTIONS
        try {
#endif
            __grow_for (__impl.__size + 1);
#ifndef _RWSTD_NO_EXCEPTIONS
        }
        catch (...) {
            __destroy_node (__n);
            throw;
        }
#endif
        return pair<iterator, bool>(iterator (__link_unique (__n)), true);
    }

    template <class... _Args>
    iterator __emplace_multi (_Args&&... __args)
    {
        _Node* __n = __make_node (std::forward<_Args>(__args)...);
#ifndef _RWSTD_NO_EXCEPTIONS
        try {
#endif
            return iterator (__link_multi (__n));
#ifndef _RWSTD_NO_EXCEPTIONS
        }
        catch (...) {
            __destroy_node (__n);
            throw;
        }
#endif
    }

    // with a hint (the hint is only used for equal keys, as libc++)
    template <class... _Args>
    iterator __emplace_hint_multi (const_iterator __hint, _Args&&... __args)
    {
        _Node* __n = __make_node (std::forward<_Args>(__args)...);
        if (__hint.__n && __node (__hint.__n)->__hash == __n->__hash
            && __eq_fn ()(__key (__hint.__n), _KeyOf ()(__n->__value))) {
            // just before the hint: find its predecessor
#ifndef _RWSTD_NO_EXCEPTIONS
            try {
#endif
                __grow_for (__impl.__size + 1);
#ifndef _RWSTD_NO_EXCEPTIONS
            }
            catch (...) {
                __destroy_node (__n);
                throw;
            }
#endif
            size_type __bc = __impl.__bucket_count;
            size_type __chash = __constrain_hash (__n->__hash, __bc);
            __hash_link* __pp = __impl.__buckets [__chash];
            while (__pp->__next != __hint.__n)
                __pp = __pp->__next;
            __n->__next = __hint.__n;
            __pp->__next = __n;
            ++__impl.__size;
            return iterator (__n);
        }
#ifndef _RWSTD_NO_EXCEPTIONS
        try {
#endif
            return iterator (__link_multi (__n));
#ifndef _RWSTD_NO_EXCEPTIONS
        }
        catch (...) {
            __destroy_node (__n);
            throw;
        }
#endif
    }

    // [unord.req] erasure
    iterator erase (const_iterator __pos)
    {
        __hash_link* __cn = __pos.__n;
        iterator __r (__cn->__next);
        __destroy_node (__unlink (__cn));
        return __r;
    }

    iterator erase (const_iterator __first, const_iterator __last)
    {
        while (__first != __last)
            __first = erase (__first);
        return iterator (__last.__n);
    }

    template <class _Kp>
    size_type __erase_unique (const _Kp& __k)
    {
        iterator __i = find (__k);
        if (__i == end ())
            return 0;
        erase (__i);
        return 1;
    }

    template <class _Kp>
    size_type __erase_multi (const _Kp& __k)
    {
        pair<iterator, iterator> __r = __equal_range_multi (__k);
        size_type __n = 0;
        for (iterator __i = __r.first; __i != __r.second; ++__n)
            __i = erase (__i);
        return __n;
    }

private:
    // unlinks __cn, keeping the buckets right; returns it
    __hash_link* __unlink (__hash_link* __cn) noexcept
    {
        size_type __bc = __impl.__bucket_count;
        size_type __chash = __constrain_hash (__node (__cn)->__hash, __bc);
        __hash_link* __pn = __impl.__buckets [__chash];
        while (__pn->__next != __cn)
            __pn = __pn->__next;
        // __pn is the node before __cn
        if (__pn == __bb () || __constrain_hash (__node (__pn)->__hash, __bc) != __chash) {
            if (!__cn->__next
                || __constrain_hash (__node (__cn->__next)->__hash, __bc) != __chash)
                __impl.__buckets [__chash] = 0;
        }
        if (__cn->__next) {
            size_type __nhash = __constrain_hash (__node (__cn->__next)->__hash, __bc);
            if (__nhash != __chash)
                __impl.__buckets [__nhash] = __pn;
        }
        __pn->__next = __cn->__next;
        __cn->__next = 0;
        --__impl.__size;
        return __cn;
    }

public:
    // [unord.req] lookup
    template <class _Kp>
    iterator find (const _Kp& __k) { return iterator (__find_node (__k, __hash_of (__k))); }
    template <class _Kp>
    const_iterator find (const _Kp& __k) const
    { return const_iterator (__find_node (__k, __hash_of (__k))); }

    template <class _Kp>
    size_type __count_unique (const _Kp& __k) const { return find (__k) != end () ? 1 : 0; }
    template <class _Kp>
    size_type __count_multi (const _Kp& __k) const
    {
        size_type __n = 0;
        const __hash_link* __f = __find_node (__k, __hash_of (__k));
        for (; __f && __eq_fn ()(__key (__f), __k); __f = __f->__next)
            ++__n;
        return __n;
    }

    template <class _Kp>
    pair<iterator, iterator> __equal_range_unique (const _Kp& __k)
    {
        iterator __i = find (__k);
        iterator __j = __i;
        if (__i != end ())
            ++__j;
        return pair<iterator, iterator>(__i, __j);
    }
    template <class _Kp>
    pair<const_iterator, const_iterator> __equal_range_unique (const _Kp& __k) const
    {
        const_iterator __i = find (__k);
        const_iterator __j = __i;
        if (__i != end ())
            ++__j;
        return pair<const_iterator, const_iterator>(__i, __j);
    }
    template <class _Kp>
    pair<iterator, iterator> __equal_range_multi (const _Kp& __k)
    {
        __hash_link* __f = __find_node (__k, __hash_of (__k));
        __hash_link* __l = __f;
        while (__l && __eq_fn ()(__key (__l), __k))
            __l = __l->__next;
        return pair<iterator, iterator>(iterator (__f), iterator (__f ? __l : 0));
    }
    template <class _Kp>
    pair<const_iterator, const_iterator> __equal_range_multi (const _Kp& __k) const
    {
        pair<iterator, iterator> __r = const_cast<__hash_table*>(this)->__equal_range_multi (__k);
        return pair<const_iterator, const_iterator>(__r.first, __r.second);
    }
};

}   // namespace __rw_c11

}   // namespace std

#endif   // _RWSTD_RW_C11_HASHTABLE_H_INCLUDED
