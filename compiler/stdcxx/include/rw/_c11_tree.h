// -*- C++ -*-
/***************************************************************************
 *
 * _c11_tree.h - the red-black tree of the C++11 and C++14 associative
 *               containers (map, multimap, set, multiset)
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
 * The insertion and deletion algorithms follow Cormen, Leiserson and
 * Rivest, Introduction to Algorithms, with a header node linked to the
 * root, the leftmost and the rightmost nodes (as the C++98 tree in
 * rw/_tree.h). The interface follows the design of libc++ 8 (University
 * of Illinois/NCSA or MIT license; see LICENSE-libcxx.txt).
 *
 **************************************************************************/

#ifndef _RWSTD_RW_C11_TREE_H_INCLUDED
#define _RWSTD_RW_C11_TREE_H_INCLUDED

#include <rw/_defs.h>
#include <memory>
#include <initializer_list>
#include <limits>
#include <rw/_iterator.h>
#include <rw/_algobase.h>

namespace std {

namespace __rw_c11 {

// the links of a node; the header node is a bare __tree_link whose parent
// is the root, left the leftmost and right the rightmost node (itself when
// the tree is empty); the root's parent is the header
struct __tree_link
{
    __tree_link* __left;
    __tree_link* __right;
    __tree_link* __parent;
    bool         __red;
};

template <class _Tp>
struct __tree_node : __tree_link
{
    union { _Tp __value; };   // constructed and destroyed by the tree
    __tree_node () { }
    ~__tree_node () { }
};

inline bool __tree_is_header (const __tree_link* __x) noexcept
{
    // the header is the only red node whose parent's parent is itself
    // (for the root, whose parent is the header) or that is the header
    // of an empty tree
    return __x->__red && __x->__parent != 0 && __x->__parent->__parent == __x;
}

inline __tree_link* __tree_min (__tree_link* __x) noexcept
{
    while (__x->__left)
        __x = __x->__left;
    return __x;
}

inline __tree_link* __tree_max (__tree_link* __x) noexcept
{
    while (__x->__right)
        __x = __x->__right;
    return __x;
}

inline __tree_link* __tree_next (__tree_link* __x) noexcept
{
    if (__x->__right) {
        __x = __x->__right;
        while (__x->__left)
            __x = __x->__left;
        return __x;
    }
    __tree_link* __y = __x->__parent;
    while (__x == __y->__right) {
        __x = __y;
        __y = __y->__parent;
    }
    // with a root and no right child: x is the header's parent (root)
    // and y the header; then y is the answer
    if (__x->__right != __y)
        __x = __y;
    return __x;
}

inline __tree_link* __tree_prev (__tree_link* __x) noexcept
{
    // the header (end ()): the rightmost node
    if (__x->__red && __x->__parent->__parent == __x)
        return __x->__right;
    if (__x->__left) {
        __x = __x->__left;
        while (__x->__right)
            __x = __x->__right;
        return __x;
    }
    __tree_link* __y = __x->__parent;
    while (__x == __y->__left) {
        __x = __y;
        __y = __y->__parent;
    }
    return __y;
}

inline void __tree_rotate_left (__tree_link* __x, __tree_link*& __root) noexcept
{
    __tree_link* __y = __x->__right;
    __x->__right = __y->__left;
    if (__y->__left)
        __y->__left->__parent = __x;
    __y->__parent = __x->__parent;
    if (__x == __root)
        __root = __y;
    else if (__x == __x->__parent->__left)
        __x->__parent->__left = __y;
    else
        __x->__parent->__right = __y;
    __y->__left = __x;
    __x->__parent = __y;
}

inline void __tree_rotate_right (__tree_link* __x, __tree_link*& __root) noexcept
{
    __tree_link* __y = __x->__left;
    __x->__left = __y->__right;
    if (__y->__right)
        __y->__right->__parent = __x;
    __y->__parent = __x->__parent;
    if (__x == __root)
        __root = __y;
    else if (__x == __x->__parent->__right)
        __x->__parent->__right = __y;
    else
        __x->__parent->__left = __y;
    __y->__right = __x;
    __x->__parent = __y;
}

// links the new node __x as the left (__left) or right child of __p and
// rebalances; __h is the header
inline void __tree_insert_rebalance (bool __left, __tree_link* __x, __tree_link* __p,
                                     __tree_link& __h) noexcept
{
    __tree_link*& __root = __h.__parent;
    __x->__parent = __p;
    __x->__left = __x->__right = 0;
    __x->__red = true;

    if (__left) {
        __p->__left = __x;   // also the header's leftmost when __p is the header
        if (__p == &__h) {
            __h.__parent = __x;
            __h.__right = __x;
        }
        else if (__p == __h.__left)
            __h.__left = __x;
    }
    else {
        __p->__right = __x;
        if (__p == __h.__right)
            __h.__right = __x;
    }

    while (__x != __root && __x->__parent->__red) {
        __tree_link* __xpp = __x->__parent->__parent;
        if (__x->__parent == __xpp->__left) {
            __tree_link* __y = __xpp->__right;
            if (__y && __y->__red) {
                __x->__parent->__red = false;
                __y->__red = false;
                __xpp->__red = true;
                __x = __xpp;
            }
            else {
                if (__x == __x->__parent->__right) {
                    __x = __x->__parent;
                    __tree_rotate_left (__x, __root);
                }
                __x->__parent->__red = false;
                __xpp->__red = true;
                __tree_rotate_right (__xpp, __root);
            }
        }
        else {
            __tree_link* __y = __xpp->__left;
            if (__y && __y->__red) {
                __x->__parent->__red = false;
                __y->__red = false;
                __xpp->__red = true;
                __x = __xpp;
            }
            else {
                if (__x == __x->__parent->__left) {
                    __x = __x->__parent;
                    __tree_rotate_right (__x, __root);
                }
                __x->__parent->__red = false;
                __xpp->__red = true;
                __tree_rotate_left (__xpp, __root);
            }
        }
    }
    __root->__red = false;
}

// unlinks __z and rebalances; returns __z (to be freed)
inline __tree_link* __tree_erase_rebalance (__tree_link* __z, __tree_link& __h) noexcept
{
    __tree_link*& __root = __h.__parent;
    __tree_link*& __leftmost = __h.__left;
    __tree_link*& __rightmost = __h.__right;
    __tree_link* __y = __z;
    __tree_link* __x = 0;
    __tree_link* __x_parent = 0;

    if (!__y->__left)
        __x = __y->__right;
    else if (!__y->__right)
        __x = __y->__left;
    else {
        __y = __y->__right;
        while (__y->__left)
            __y = __y->__left;
        __x = __y->__right;
    }

    if (__y != __z) {
        // relink y in place of z (y is z's successor)
        __z->__left->__parent = __y;
        __y->__left = __z->__left;
        if (__y != __z->__right) {
            __x_parent = __y->__parent;
            if (__x)
                __x->__parent = __y->__parent;
            __y->__parent->__left = __x;
            __y->__right = __z->__right;
            __z->__right->__parent = __y;
        }
        else
            __x_parent = __y;
        if (__root == __z)
            __root = __y;
        else if (__z->__parent->__left == __z)
            __z->__parent->__left = __y;
        else
            __z->__parent->__right = __y;
        __y->__parent = __z->__parent;
        bool __c = __y->__red;
        __y->__red = __z->__red;
        __z->__red = __c;
        __y = __z;
    }
    else {
        __x_parent = __y->__parent;
        if (__x)
            __x->__parent = __y->__parent;
        if (__root == __z)
            __root = __x;
        else if (__z->__parent->__left == __z)
            __z->__parent->__left = __x;
        else
            __z->__parent->__right = __x;
        if (__leftmost == __z)
            __leftmost = __z->__right ? __tree_min (__x) : __z->__parent;
        if (__rightmost == __z)
            __rightmost = __z->__left ? __tree_max (__x) : __z->__parent;
    }

    if (!__y->__red) {
        while (__x != __root && (!__x || !__x->__red)) {
            if (__x == __x_parent->__left) {
                __tree_link* __w = __x_parent->__right;
                if (__w->__red) {
                    __w->__red = false;
                    __x_parent->__red = true;
                    __tree_rotate_left (__x_parent, __root);
                    __w = __x_parent->__right;
                }
                if ((!__w->__left || !__w->__left->__red)
                    && (!__w->__right || !__w->__right->__red)) {
                    __w->__red = true;
                    __x = __x_parent;
                    __x_parent = __x_parent->__parent;
                }
                else {
                    if (!__w->__right || !__w->__right->__red) {
                        __w->__left->__red = false;
                        __w->__red = true;
                        __tree_rotate_right (__w, __root);
                        __w = __x_parent->__right;
                    }
                    __w->__red = __x_parent->__red;
                    __x_parent->__red = false;
                    if (__w->__right)
                        __w->__right->__red = false;
                    __tree_rotate_left (__x_parent, __root);
                    break;
                }
            }
            else {
                __tree_link* __w = __x_parent->__left;
                if (__w->__red) {
                    __w->__red = false;
                    __x_parent->__red = true;
                    __tree_rotate_right (__x_parent, __root);
                    __w = __x_parent->__left;
                }
                if ((!__w->__right || !__w->__right->__red)
                    && (!__w->__left || !__w->__left->__red)) {
                    __w->__red = true;
                    __x = __x_parent;
                    __x_parent = __x_parent->__parent;
                }
                else {
                    if (!__w->__left || !__w->__left->__red) {
                        __w->__right->__red = false;
                        __w->__red = true;
                        __tree_rotate_left (__w, __root);
                        __w = __x_parent->__left;
                    }
                    __w->__red = __x_parent->__red;
                    __x_parent->__red = false;
                    if (__w->__left)
                        __w->__left->__red = false;
                    __tree_rotate_right (__x_parent, __root);
                    break;
                }
            }
        }
        if (__x)
            __x->__red = false;
    }
    return __y;
}

template <class _Tp, class _Key, class _KeyOf, class _Cmp, class _Alloc> class __tree;

}   // namespace __rw_c11

// the tree's iterator is in namespace std, so that unqualified calls such
// as next (m.begin ()) find the std functions (as with libc++'s iterators)
template <class _Tp, class _Ptr, class _Ref, class _Diff>
class __rw_tree_iterator
{
    template <class, class, class, class> friend class __rw_tree_iterator;
    template <class, class, class, class, class> friend class __rw_c11::__tree;
    typedef __rw_c11::__tree_link __tree_link;

    __tree_link* __n;

    explicit __rw_tree_iterator (const __tree_link* __p) noexcept
        : __n (const_cast<__tree_link*>(__p)) { }

public:
    typedef bidirectional_iterator_tag iterator_category;
    typedef _Tp                        value_type;
    typedef _Diff                      difference_type;
    typedef _Ptr                       pointer;
    typedef _Ref                       reference;

    __rw_tree_iterator () noexcept : __n (0) { }

    // iterator converts to const_iterator
    template <class _P2, class _R2, class = typename enable_if<
        is_convertible<_P2, _Ptr>::value && !is_same<_P2, _Ptr>::value>::type>
    __rw_tree_iterator (const __rw_tree_iterator<_Tp, _P2, _R2, _Diff>& __i) noexcept
        : __n (__i.__n) { }

    reference operator* () const
    { return static_cast<__rw_c11::__tree_node<_Tp>*>(__n)->__value; }
    pointer operator-> () const
    {
        return pointer_traits<pointer>::pointer_to (
            static_cast<__rw_c11::__tree_node<_Tp>*>(__n)->__value);
    }

    __rw_tree_iterator& operator++ () { __n = __rw_c11::__tree_next (__n); return *this; }
    __rw_tree_iterator operator++ (int) { __rw_tree_iterator __t (*this); ++*this; return __t; }
    __rw_tree_iterator& operator-- () { __n = __rw_c11::__tree_prev (__n); return *this; }
    __rw_tree_iterator operator-- (int) { __rw_tree_iterator __t (*this); --*this; return __t; }

    template <class _P2, class _R2>
    bool operator== (const __rw_tree_iterator<_Tp, _P2, _R2, _Diff>& __i) const noexcept
    { return __n == __i.__n; }
    template <class _P2, class _R2>
    bool operator!= (const __rw_tree_iterator<_Tp, _P2, _R2, _Diff>& __i) const noexcept
    { return __n != __i.__n; }

    __tree_link* __link () const noexcept { return __n; }
};

namespace __rw_c11 {

// C++14 heterogeneous lookup: the comparison has is_transparent
template <class _Cmp, class _Key, class = void>
struct __is_transparent : false_type { };
template <class _Cmp, class _Key>
struct __is_transparent<_Cmp, _Key, typename __rw_tt::__void_t<
    typename _Cmp::is_transparent>::type> : true_type { };

// _Tp: the value type; _KeyOf: gets the key of a value (identity for
// sets, .first for maps); _Cmp compares keys
template <class _Tp, class _Key, class _KeyOf, class _Cmp, class _Alloc>
class __tree
{
public:
    typedef _Tp value_type;
    typedef _Alloc allocator_type;
    typedef allocator_traits<allocator_type> _ATraits;
    typedef typename _ATraits::size_type size_type;
    typedef typename _ATraits::difference_type difference_type;
    typedef typename _ATraits::pointer pointer;
    typedef typename _ATraits::const_pointer const_pointer;
    typedef _Key key_type;
    typedef const _Key _KeyCRef;
    typedef _Cmp key_compare;

    typedef __rw_tree_iterator<_Tp, pointer, _Tp&, difference_type> iterator;
    typedef __rw_tree_iterator<_Tp, const_pointer, const _Tp&, difference_type>
        const_iterator;

private:
    typedef __tree_node<_Tp> _Node;
    typedef typename _ATraits::template rebind_alloc<_Node> _NodeAlloc;
    typedef allocator_traits<_NodeAlloc> _NTraits;

    // the header, the comparison, the node allocator, the size; the
    // comparison and the allocator, usually empty, as bases
    struct _Impl : _NodeAlloc, _Cmp
    {
        __tree_link __header;
        size_type   __size;

        _Impl (const _Cmp& __c, const _NodeAlloc& __a)
            : _NodeAlloc (__a), _Cmp (__c), __size (0) { __reset (); }
        _Impl (const _Cmp& __c, _NodeAlloc&& __a)
            : _NodeAlloc (std::move (__a)), _Cmp (__c), __size (0) { __reset (); }

        void __reset () noexcept
        {
            __header.__red = true;
            __header.__parent = 0;
            __header.__left = __header.__right = &__header;
            __size = 0;
        }
    };

    _Impl __impl;

    _NodeAlloc& __nalloc () noexcept { return __impl; }
    const _NodeAlloc& __nalloc () const noexcept { return __impl; }
    _Cmp& __cmp () noexcept { return __impl; }
    const _Cmp& __cmp () const noexcept { return __impl; }
    __tree_link* __header () noexcept { return &__impl.__header; }
    const __tree_link* __header () const noexcept { return &__impl.__header; }
    __tree_link* __root () const noexcept { return __impl.__header.__parent; }

    static const _KeyCRef& __key (const __tree_link* __x)
    { return _KeyOf ()(static_cast<const _Node*>(__x)->__value); }
    static _Tp& __value (__tree_link* __x)
    { return static_cast<_Node*>(__x)->__value; }

    // a node with a value constructed from __args (no links yet)
    template <class... _Args>
    _Node* __make_node (_Args&&... __args)
    {
        _Node* __p = __rw_c11::__raw_address (_NTraits::allocate (__nalloc (), 1));
        ::new ((void*)__p) _Node ();
#ifndef _RWSTD_NO_EXCEPTIONS
        try {
#endif
            allocator_type __va (__nalloc ());
            _ATraits::construct (__va, std::addressof (__p->__value),
                                 std::forward<_Args>(__args)...);
#ifndef _RWSTD_NO_EXCEPTIONS
        }
        catch (...) {
            __free_node_storage (__p);
            throw;
        }
#endif
        return __p;
    }

    void __free_node_storage (_Node* __p) noexcept
    {
        __p->~_Node ();
        _NTraits::deallocate (__nalloc (),
            pointer_traits<typename _NTraits::pointer>::pointer_to (*__p), 1);
    }

    void __destroy_node (__tree_link* __x) noexcept
    {
        _Node* __p = static_cast<_Node*>(__x);
        allocator_type __va (__nalloc ());
        _ATraits::destroy (__va, std::addressof (__p->__value));
        __free_node_storage (__p);
    }

    // frees the subtree at __x (no rebalancing)
    void __destroy_subtree (__tree_link* __x) noexcept
    {
        while (__x) {
            __destroy_subtree (__x->__right);
            __tree_link* __l = __x->__left;
            __destroy_node (__x);
            __x = __l;
        }
    }

    // the subtree of __x copied under __p, copying values with __copy
    template <class _Copy>
    __tree_link* __copy_subtree (const __tree_link* __x, __tree_link* __p, _Copy __copy)
    {
        __tree_link* __top = __copy (__x);
        __top->__red = __x->__red;
        __top->__parent = __p;
        __top->__left = __top->__right = 0;
#ifndef _RWSTD_NO_EXCEPTIONS
        try {
#endif
            if (__x->__right)
                __top->__right = __copy_subtree (__x->__right, __top, __copy);
            __p = __top;
            __x = __x->__left;
            while (__x) {
                __tree_link* __y = __copy (__x);
                __y->__red = __x->__red;
                __y->__left = __y->__right = 0;
                __p->__left = __y;
                __y->__parent = __p;
                if (__x->__right)
                    __y->__right = __copy_subtree (__x->__right, __y, __copy);
                __p = __y;
                __x = __x->__left;
            }
#ifndef _RWSTD_NO_EXCEPTIONS
        }
        catch (...) {
            __destroy_subtree (__top);
            throw;
        }
#endif
        return __top;
    }

    struct __copy_value
    {
        __tree* __t;
        __tree_link* operator() (const __tree_link* __x) const
        { return __t->__make_node (static_cast<const _Node*>(__x)->__value); }
    };
    // a node with a value moved from __v: for pair<const K, V> (map), the
    // key and the value moved piecewise (the pair can't be moved)
    template <class _K1, class _V1>
    _Node* __make_moved_node (pair<const _K1, _V1>& __v)
    {
        return __make_node (piecewise_construct,
                            std::forward_as_tuple (std::move (const_cast<_K1&>(__v.first))),
                            std::forward_as_tuple (std::move (__v.second)));
    }
    template <class _Vp>
    _Node* __make_moved_node (_Vp& __v) { return __make_node (std::move (__v)); }

    struct __move_value
    {
        __tree* __t;
        __tree_link* operator() (const __tree_link* __x) const
        {
            return __t->__make_moved_node (
                const_cast<_Node*>(static_cast<const _Node*>(__x))->__value);
        }
    };

    template <class _Copy>
    void __copy_from (const __tree& __t, _Copy __copy)
    {
        if (__t.__root ()) {
            __tree_link* __r = __copy_subtree (__t.__root (), __header (), __copy);
            __impl.__header.__parent = __r;
            __impl.__header.__left = __tree_min (__r);
            __impl.__header.__right = __tree_max (__r);
            __impl.__size = __t.__impl.__size;
        }
    }

    // steals __t's nodes (equal or propagated allocators)
    void __take (__tree& __t) noexcept
    {
        if (__t.__root ()) {
            __impl.__header.__parent = __t.__impl.__header.__parent;
            __impl.__header.__left = __t.__impl.__header.__left;
            __impl.__header.__right = __t.__impl.__header.__right;
            __impl.__size = __t.__impl.__size;
            __impl.__header.__parent->__parent = __header ();
            __t.__impl.__reset ();
        }
    }

public:
    // [associative.reqmts] construction
    explicit __tree (const _Cmp& __c, const allocator_type& __a)
        : __impl (__c, _NodeAlloc (__a)) { }

    __tree (const __tree& __t)
        : __impl (__t.__cmp (), _NTraits::select_on_container_copy_construction (
                                    __t.__nalloc ()))
    {
        __copy_from (__t, __copy_value { this });
    }

    __tree (const __tree& __t, const allocator_type& __a)
        : __impl (__t.__cmp (), _NodeAlloc (__a))
    {
        __copy_from (__t, __copy_value { this });
    }

    __tree (__tree&& __t) noexcept (is_nothrow_copy_constructible<_Cmp>::value)
        : __impl (__t.__cmp (), std::move (__t.__nalloc ()))
    {
        __take (__t);
    }

    __tree (__tree&& __t, const allocator_type& __a)
        : __impl (__t.__cmp (), _NodeAlloc (__a))
    {
        if (__nalloc () == __t.__nalloc ())
            __take (__t);
        else {
            __copy_from (__t, __move_value { this });
            __t.clear ();
        }
    }

    ~__tree () { __destroy_subtree (__root ()); }

    __tree& operator= (const __tree& __t)
    {
        if (this != &__t) {
            clear ();
            __cmp () = __t.__cmp ();
            __copy_alloc (__t, typename _NTraits::propagate_on_container_copy_assignment ());
            __copy_from (__t, __copy_value { this });
        }
        return *this;
    }

    __tree& operator= (__tree&& __t)
        noexcept (_NTraits::propagate_on_container_move_assignment::value
                  && is_nothrow_move_assignable<_Cmp>::value)
    {
        if (this != &__t) {
            clear ();
            __cmp () = std::move (__t.__cmp ());
            __move_assign (__t, typename _NTraits::propagate_on_container_move_assignment ());
        }
        return *this;
    }

private:
    void __copy_alloc (const __tree& __t, true_type) { __nalloc () = __t.__nalloc (); }
    void __copy_alloc (const __tree&, false_type) { }

    void __move_assign (__tree& __t, true_type)
    {
        __nalloc () = std::move (__t.__nalloc ());
        __take (__t);
    }
    void __move_assign (__tree& __t, false_type)
    {
        if (__nalloc () == __t.__nalloc ())
            __take (__t);
        else {
            // element-wise: the values are moved into this tree's nodes
            for (iterator __i = __t.begin (); __i != __t.end (); ++__i)
                __link_hint_multi (end (), __make_moved_node (const_cast<_Tp&>(*__i)));
            __t.clear ();
        }
    }

public:
    allocator_type get_allocator () const noexcept { return allocator_type (__nalloc ()); }
    key_compare key_comp () const { return __cmp (); }

    iterator begin () noexcept { return iterator (__impl.__header.__left); }
    const_iterator begin () const noexcept { return const_iterator (__impl.__header.__left); }
    iterator end () noexcept { return iterator (__header ()); }
    const_iterator end () const noexcept { return const_iterator (__header ()); }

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
        __destroy_subtree (__root ());
        __impl.__reset ();
    }

    void swap (__tree& __t)
        noexcept (__rw_c11::__is_nothrow_swappable<_Cmp>::value)
    {
        using std::swap;
        swap (__cmp (), __t.__cmp ());
        __swap_alloc (__t, typename _NTraits::propagate_on_container_swap ());
        __tree_link __tmp = __impl.__header;
        size_type __ts = __impl.__size;
        __impl.__header = __t.__impl.__header;
        __impl.__size = __t.__impl.__size;
        __t.__impl.__header = __tmp;
        __t.__impl.__size = __ts;
        __fix_header ();
        __t.__fix_header ();
    }

private:
    void __swap_alloc (__tree& __t, true_type)
    {
        using std::swap;
        swap (__nalloc (), __t.__nalloc ());
    }
    void __swap_alloc (__tree&, false_type) { }

    // after the header was copied: an empty tree points at itself, a
    // root at its header
    void __fix_header () noexcept
    {
        if (__impl.__size == 0 || !__impl.__header.__parent)
            __impl.__reset ();
        else
            __impl.__header.__parent->__parent = __header ();
    }

    // where __k goes: the parent and the side (multi: after equal keys)
    template <class _Kp>
    pair<__tree_link*, bool> __find_equal_pos (const _Kp& __k) const
    {
        __tree_link* __y = const_cast<__tree_link*>(__header ());
        __tree_link* __x = __root ();
        bool __left = true;
        while (__x) {
            __y = __x;
            __left = __cmp ()(__k, __key (__x));
            __x = __left ? __x->__left : __x->__right;
        }
        return pair<__tree_link*, bool>(__y, __left);
    }

    // for unique keys: the parent and side, or the node with an equal key
    template <class _Kp>
    __tree_link* __find_unique_pos (const _Kp& __k, __tree_link*& __parent, bool& __left) const
    {
        pair<__tree_link*, bool> __p = __find_equal_pos (__k);
        __parent = __p.first;
        __left = __p.second;
        __tree_link* __j = __p.first;
        if (__p.second) {
            if (__j == __impl.__header.__left)   // begin () (or empty)
                return 0;
            __j = __tree_prev (__j);
        }
        if (__cmp ()(__key (__j), __k))
            return 0;
        return __j;
    }

    // with a hint: the position just before __hint if __k fits there
    template <class _Kp>
    bool __hint_pos (__tree_link* __hint, const _Kp& __k, bool __multi,
                     __tree_link*& __parent, bool& __left) const
    {
        const __tree_link* __h = __header ();
        if (__hint == __h) {
            // end (): after the rightmost, if k is not less (or greater)
            if (__impl.__size != 0
                && (__multi ? !__cmp ()(__k, __key (__impl.__header.__right))
                            : __cmp ()(__key (__impl.__header.__right), __k))) {
                __parent = __impl.__header.__right;
                __left = false;
                return true;
            }
            return false;
        }
        // k < *hint (or <=, multi) and *(hint - 1) < k (or <=)
        if (__multi ? !__cmp ()(__key (__hint), __k) : __cmp ()(__k, __key (__hint))) {
            if (__hint == __impl.__header.__left) {
                __parent = __hint;
                __left = true;
                return true;
            }
            __tree_link* __before = __tree_prev (__hint);
            if (__multi ? !__cmp ()(__k, __key (__before)) : __cmp ()(__key (__before), __k)) {
                if (!__before->__right) {
                    __parent = __before;
                    __left = false;
                }
                else {
                    __parent = __hint;
                    __left = true;
                }
                return true;
            }
        }
        return false;
    }

    iterator __link_node (__tree_link* __n, __tree_link* __parent, bool __left) noexcept
    {
        __tree_insert_rebalance (__left || __parent == __header (), __n, __parent,
                                 __impl.__header);
        ++__impl.__size;
        return iterator (__n);
    }

    // a single argument the key can be taken from without constructing a
    // value: a key (set) or a pair with the key first (map), as libc++
    template <class _Arg, class = void>
    struct __extract : false_type { };
    template <class _Arg>
    struct __extract<_Arg, typename __rw_tt::__void_t<
        decltype (_KeyOf ()(declval<const _Arg&>()))>::type>
        : is_same<typename decay<decltype (_KeyOf ()(declval<const _Arg&>()))>::type,
                  key_type> { };

    template <class... _Args>
    struct __extractable : false_type { };
    template <class _Arg>
    struct __extractable<_Arg> : __extract<typename decay<_Arg>::type> { };
    // map: (key, mapped)
    template <class _A1, class _A2>
    struct __extractable<_A1, _A2>
        : integral_constant<bool, _KeyOf::__pair_key
                                  && is_same<typename decay<_A1>::type, key_type>::value> { };

public:
    // [associative.reqmts] insertion: the _unique forms for set and map,
    // the _multi forms for multiset and multimap
    template <class _Arg, class = typename enable_if<__extractable<_Arg>::value>::type>
    pair<iterator, bool> __emplace_unique (_Arg&& __arg)
    {
        return __emplace_unique_key (_KeyOf ()(__arg), std::forward<_Arg>(__arg));
    }

    template <class _A1, class _A2, class = typename enable_if<
        __extractable<_A1, _A2>::value>::type>
    pair<iterator, bool> __emplace_unique (_A1&& __a1, _A2&& __a2)
    {
        return __emplace_unique_key (__a1, std::forward<_A1>(__a1), std::forward<_A2>(__a2));
    }

    template <class... _Args, class = typename enable_if<
        !__extractable<_Args...>::value>::type, class = void>
    pair<iterator, bool> __emplace_unique (_Args&&... __args)
    {
        _Node* __n = __make_node (std::forward<_Args>(__args)...);
        __tree_link* __parent;
        bool __left;
        __tree_link* __eq = __find_unique_pos (_KeyOf ()(__n->__value), __parent, __left);
        if (__eq) {
            __destroy_node (__n);
            return pair<iterator, bool>(iterator (__eq), false);
        }
        return pair<iterator, bool>(__link_node (__n, __parent, __left), true);
    }

    // insertion of a value with a key: no node unless it is inserted
    template <class _Vp>
    pair<iterator, bool> __insert_unique (_Vp&& __v)
    {
        __tree_link* __parent;
        bool __left;
        __tree_link* __eq = __find_unique_pos (_KeyOf ()(__v), __parent, __left);
        if (__eq)
            return pair<iterator, bool>(iterator (__eq), false);
        return pair<iterator, bool>(
            __link_node (__make_node (std::forward<_Vp>(__v)), __parent, __left), true);
    }

    // map::try_emplace-style: the key looked up before any construction
    template <class _Kp, class... _Args>
    pair<iterator, bool> __emplace_unique_key (const _Kp& __k, _Args&&... __args)
    {
        __tree_link* __parent;
        bool __left;
        __tree_link* __eq = __find_unique_pos (__k, __parent, __left);
        if (__eq)
            return pair<iterator, bool>(iterator (__eq), false);
        return pair<iterator, bool>(
            __link_node (__make_node (std::forward<_Args>(__args)...), __parent, __left), true);
    }

    template <class _Arg, class = typename enable_if<__extractable<_Arg>::value>::type>
    iterator __emplace_hint_unique (const_iterator __hint, _Arg&& __arg)
    {
        __tree_link* __parent;
        bool __left;
        const _KeyCRef& __k = _KeyOf ()(__arg);
        if (!__hint_pos (__hint.__n, __k, false, __parent, __left)) {
            __tree_link* __eq = __find_unique_pos (__k, __parent, __left);
            if (__eq)
                return iterator (__eq);
        }
        return __link_node (__make_node (std::forward<_Arg>(__arg)), __parent, __left);
    }

    template <class _A1, class _A2, class = typename enable_if<
        __extractable<_A1, _A2>::value>::type>
    iterator __emplace_hint_unique (const_iterator __hint, _A1&& __a1, _A2&& __a2)
    {
        __tree_link* __parent;
        bool __left;
        if (!__hint_pos (__hint.__n, __a1, false, __parent, __left)) {
            __tree_link* __eq = __find_unique_pos (__a1, __parent, __left);
            if (__eq)
                return iterator (__eq);
        }
        return __link_node (__make_node (std::forward<_A1>(__a1), std::forward<_A2>(__a2)),
                            __parent, __left);
    }

    template <class... _Args, class = typename enable_if<
        !__extractable<_Args...>::value>::type, class = void>
    iterator __emplace_hint_unique (const_iterator __hint, _Args&&... __args)
    {
        _Node* __n = __make_node (std::forward<_Args>(__args)...);
        __tree_link* __parent;
        bool __left;
        if (__hint_pos (__hint.__n, _KeyOf ()(__n->__value), false, __parent, __left))
            return __link_node (__n, __parent, __left);
        __tree_link* __eq = __find_unique_pos (_KeyOf ()(__n->__value), __parent, __left);
        if (__eq) {
            __destroy_node (__n);
            return iterator (__eq);
        }
        return __link_node (__n, __parent, __left);
    }

    template <class _Vp>
    iterator __insert_hint_unique (const_iterator __hint, _Vp&& __v)
    {
        __tree_link* __parent;
        bool __left;
        if (!__hint_pos (__hint.__n, _KeyOf ()(__v), false, __parent, __left)) {
            __tree_link* __eq = __find_unique_pos (_KeyOf ()(__v), __parent, __left);
            if (__eq)
                return iterator (__eq);
        }
        return __link_node (__make_node (std::forward<_Vp>(__v)), __parent, __left);
    }

    template <class... _Args>
    iterator __emplace_multi (_Args&&... __args)
    {
        _Node* __n = __make_node (std::forward<_Args>(__args)...);
        // after the equal keys: go right on equal
        __tree_link* __y = __header ();
        __tree_link* __x = __root ();
        bool __left = true;
        while (__x) {
            __y = __x;
            __left = __cmp ()(_KeyOf ()(__n->__value), __key (__x));
            __x = __left ? __x->__left : __x->__right;
        }
        return __link_node (__n, __y, __left);
    }

    template <class... _Args>
    iterator __emplace_hint_multi (const_iterator __hint, _Args&&... __args)
    {
        return __link_hint_multi (__hint, __make_node (std::forward<_Args>(__args)...));
    }

private:
    iterator __link_hint_multi (const_iterator __hint, _Node* __n)
    {
        __tree_link* __parent;
        bool __left;
        const _KeyCRef& __k = _KeyOf ()(__n->__value);
        if (__hint_pos (__hint.__n, __k, true, __parent, __left))
            return __link_node (__n, __parent, __left);
        // not just before the hint: the closest place to it, the lower
        // bound of the equal keys if the hint is before them, else the
        // upper bound (as libc++)
        bool __low = __hint.__n != __header () && __cmp ()(__key (__hint.__n), __k);
        __tree_link* __y = __header ();
        __tree_link* __x = __root ();
        __left = true;
        while (__x) {
            __y = __x;
            __left = __low ? !__cmp ()(__key (__x), __k) : __cmp ()(__k, __key (__x));
            __x = __left ? __x->__left : __x->__right;
        }
        return __link_node (__n, __y, __left);
    }

public:
    // [associative.reqmts] erasure
    iterator erase (const_iterator __pos)
    {
        __tree_link* __n = __pos.__n;
        iterator __r (__tree_next (__n));
        __destroy_node (__tree_erase_rebalance (__n, __impl.__header));
        --__impl.__size;
        if (__impl.__size == 0)
            __impl.__reset ();
        return __r;
    }

    iterator erase (const_iterator __first, const_iterator __last)
    {
        if (__first == begin () && __last == end ()) {
            clear ();
            return end ();
        }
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
        pair<iterator, iterator> __r = equal_range (__k);
        size_type __n = 0;
        for (iterator __i = __r.first; __i != __r.second; ++__n)
            __i = erase (__i);
        return __n;
    }

    // [associative.reqmts] lookup (_Kp: the key type, or with a
    // transparent comparison any type)
    template <class _Kp>
    iterator lower_bound (const _Kp& __k)
    {
        __tree_link* __y = __header ();
        __tree_link* __x = __root ();
        while (__x) {
            if (!__cmp ()(__key (__x), __k)) {
                __y = __x;
                __x = __x->__left;
            }
            else
                __x = __x->__right;
        }
        return iterator (__y);
    }
    template <class _Kp>
    const_iterator lower_bound (const _Kp& __k) const
    { return const_iterator (const_cast<__tree*>(this)->lower_bound (__k).__n); }

    template <class _Kp>
    iterator upper_bound (const _Kp& __k)
    {
        __tree_link* __y = __header ();
        __tree_link* __x = __root ();
        while (__x) {
            if (__cmp ()(__k, __key (__x))) {
                __y = __x;
                __x = __x->__left;
            }
            else
                __x = __x->__right;
        }
        return iterator (__y);
    }
    template <class _Kp>
    const_iterator upper_bound (const _Kp& __k) const
    { return const_iterator (const_cast<__tree*>(this)->upper_bound (__k).__n); }

    template <class _Kp>
    iterator find (const _Kp& __k)
    {
        iterator __j = lower_bound (__k);
        return (__j == end () || __cmp ()(__k, __key (__j.__n))) ? end () : __j;
    }
    template <class _Kp>
    const_iterator find (const _Kp& __k) const
    { return const_iterator (const_cast<__tree*>(this)->find (__k).__n); }

    template <class _Kp>
    pair<iterator, iterator> equal_range (const _Kp& __k)
    { return pair<iterator, iterator>(lower_bound (__k), upper_bound (__k)); }
    template <class _Kp>
    pair<const_iterator, const_iterator> equal_range (const _Kp& __k) const
    {
        return pair<const_iterator, const_iterator>(lower_bound (__k), upper_bound (__k));
    }

    template <class _Kp>
    size_type __count_unique (const _Kp& __k) const { return find (__k) != end () ? 1 : 0; }
    template <class _Kp>
    size_type __count_multi (const _Kp& __k) const
    {
        pair<const_iterator, const_iterator> __r = equal_range (__k);
        size_type __n = 0;
        for (const_iterator __i = __r.first; __i != __r.second; ++__i)
            ++__n;
        return __n;
    }

    // the value of the node an iterator refers to (for map's mapped values)
    static _Tp& __value_of (const_iterator __i) { return __value (__i.__n); }
};

}   // namespace __rw_c11

}   // namespace std

#endif   // _RWSTD_RW_C11_TREE_H_INCLUDED
