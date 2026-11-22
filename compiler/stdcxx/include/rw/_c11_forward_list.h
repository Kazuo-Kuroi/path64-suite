// -*- C++ -*-
/***************************************************************************
 *
 * _c11_forward_list.h - C++11 and C++14 forward_list [forwardlist]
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

#ifndef _RWSTD_RW_C11_FORWARD_LIST_H_INCLUDED
#define _RWSTD_RW_C11_FORWARD_LIST_H_INCLUDED

#include <rw/_defs.h>
#include <memory>
#include <initializer_list>
#include <limits>
#include <iterator>
#include <algorithm>
#include <rw/_funcbase.h>

namespace std {

namespace __rw_c11 {

// the links; the list's head (before_begin) is a link without a value,
// so that forward_list<T> needs no complete T until it is used
struct __fl_link
{
    __fl_link* __next;
};

template <class _Tp>
struct __fl_node : __fl_link
{
    union { _Tp __value; };   // constructed and destroyed by the list
    __fl_node () { }
    ~__fl_node () { }
};

// remove's and unique's default predicates
template <class _Tp>
struct __fl_equal_to
{
    const _Tp& __v;
    explicit __fl_equal_to (const _Tp& __x) : __v (__x) { }
    bool operator() (const _Tp& __x) const { return __x == __v; }
};
struct __fl_equal
{
    template <class _Tp>
    bool operator() (const _Tp& __x, const _Tp& __y) const { return __x == __y; }
};

}   // namespace __rw_c11

template <class _Tp, class _Alloc> class forward_list;

// in namespace std: unqualified next () and the like find std's
template <class _Tp, class _Ptr, class _Ref, class _Diff>
class __rw_fl_iterator
{
    template <class, class, class, class> friend class __rw_fl_iterator;
    template <class, class> friend class forward_list;
    typedef __rw_c11::__fl_link __fl_link;

    __fl_link* __n;

    explicit __rw_fl_iterator (const __fl_link* __p) noexcept
        : __n (const_cast<__fl_link*>(__p)) { }

public:
    typedef forward_iterator_tag iterator_category;
    typedef _Tp                  value_type;
    typedef _Diff                difference_type;
    typedef _Ptr                 pointer;
    typedef _Ref                 reference;

    __rw_fl_iterator () noexcept : __n (0) { }

    template <class _P2, class _R2, class = typename enable_if<
        is_convertible<_P2, _Ptr>::value && !is_same<_P2, _Ptr>::value>::type>
    __rw_fl_iterator (const __rw_fl_iterator<_Tp, _P2, _R2, _Diff>& __i) noexcept
        : __n (__i.__n) { }

    reference operator* () const
    { return static_cast<__rw_c11::__fl_node<_Tp>*>(__n)->__value; }
    pointer operator-> () const
    {
        return pointer_traits<pointer>::pointer_to (
            static_cast<__rw_c11::__fl_node<_Tp>*>(__n)->__value);
    }

    __rw_fl_iterator& operator++ () { __n = __n->__next; return *this; }
    __rw_fl_iterator operator++ (int) { __rw_fl_iterator __t (*this); ++*this; return __t; }

    template <class _P2, class _R2>
    bool operator== (const __rw_fl_iterator<_Tp, _P2, _R2, _Diff>& __i) const noexcept
    { return __n == __i.__n; }
    template <class _P2, class _R2>
    bool operator!= (const __rw_fl_iterator<_Tp, _P2, _R2, _Diff>& __i) const noexcept
    { return __n != __i.__n; }
};

template <class _Tp, class _Alloc = allocator<_Tp> >
class forward_list
{
public:
    typedef _Tp value_type;
    typedef _Alloc allocator_type;
    typedef value_type& reference;
    typedef const value_type& const_reference;
    typedef allocator_traits<allocator_type> _ATraits;
    typedef typename _ATraits::pointer pointer;
    typedef typename _ATraits::const_pointer const_pointer;
    typedef typename _ATraits::size_type size_type;
    typedef typename _ATraits::difference_type difference_type;
    typedef __rw_fl_iterator<_Tp, pointer, _Tp&, difference_type> iterator;
    typedef __rw_fl_iterator<_Tp, const_pointer, const _Tp&, difference_type>
        const_iterator;

    static_assert (is_same<typename allocator_type::value_type, value_type>::value,
                   "the allocator's value_type must be T");

private:
    typedef __rw_c11::__fl_link __fl_link;
    typedef __rw_c11::__fl_node<_Tp> _Node;
    typedef typename _ATraits::template rebind_alloc<_Node> _NodeAlloc;
    typedef allocator_traits<_NodeAlloc> _NTraits;

    // the node allocator, usually empty, as a base
    struct _Impl : _NodeAlloc
    {
        __fl_link __head;
        _Impl () noexcept (is_nothrow_default_constructible<_NodeAlloc>::value)
            : _NodeAlloc () { __head.__next = 0; }
        _Impl (const _NodeAlloc& __a) : _NodeAlloc (__a) { __head.__next = 0; }
        _Impl (_NodeAlloc&& __a) noexcept
            : _NodeAlloc (std::move (__a)) { __head.__next = 0; }
    };

    _Impl __impl;

    _NodeAlloc& __nalloc () noexcept { return __impl; }
    const _NodeAlloc& __nalloc () const noexcept { return __impl; }
    __fl_link* __head () noexcept { return &__impl.__head; }
    const __fl_link* __head () const noexcept { return &__impl.__head; }

    static _Node* __node (__fl_link* __l) noexcept { return static_cast<_Node*>(__l); }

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
            __free_storage (__p);
            throw;
        }
#endif
        __p->__next = 0;
        return __p;
    }

    void __free_storage (_Node* __p) noexcept
    {
        __p->~_Node ();
        _NTraits::deallocate (__nalloc (),
            pointer_traits<typename _NTraits::pointer>::pointer_to (*__p), 1);
    }

    void __destroy_node (__fl_link* __l) noexcept
    {
        _Node* __p = __node (__l);
        allocator_type __va (__nalloc ());
        _ATraits::destroy (__va, std::addressof (__p->__value));
        __free_storage (__p);
    }

    void __free_chain (__fl_link* __l) noexcept
    {
        while (__l) {
            __fl_link* __n = __l->__next;
            __destroy_node (__l);
            __l = __n;
        }
    }

    // links the chain [__first, __last] after __p; returns __last
    static __fl_link* __link_after (__fl_link* __p, __fl_link* __first,
                                    __fl_link* __last) noexcept
    {
        __last->__next = __p->__next;
        __p->__next = __first;
        return __last;
    }

    // a chain of nodes from [__first, __last) after __p: built apart, so
    // that an exception leaves the list as it was
    template <class _InputIter>
    __fl_link* __insert_range_after (__fl_link* __p, _InputIter __first,
                                     _InputIter __last)
    {
        if (__first == __last)
            return __p;
        __fl_link* __h = __make_node (*__first);
        __fl_link* __t = __h;
#ifndef _RWSTD_NO_EXCEPTIONS
        try {
#endif
            for (++__first; __first != __last; ++__first)
                __t = __t->__next = __make_node (*__first);
#ifndef _RWSTD_NO_EXCEPTIONS
        }
        catch (...) {
            __free_chain (__h);
            throw;
        }
#endif
        return __link_after (__p, __h, __t);
    }

    template <class... _Args>
    __fl_link* __insert_n_after (__fl_link* __p, size_type __n, _Args&&... __args)
    {
        if (!__n)
            return __p;
        __fl_link* __h = __make_node (__args...);
        __fl_link* __t = __h;
#ifndef _RWSTD_NO_EXCEPTIONS
        try {
#endif
            for (--__n; __n; --__n)
                __t = __t->__next = __make_node (__args...);
#ifndef _RWSTD_NO_EXCEPTIONS
        }
        catch (...) {
            __free_chain (__h);
            throw;
        }
#endif
        return __link_after (__p, __h, __t);
    }

    void __steal (forward_list& __x) noexcept
    {
        __impl.__head.__next = __x.__impl.__head.__next;
        __x.__impl.__head.__next = 0;
    }

public:
    // [forwardlist.cons]
    forward_list () noexcept (is_nothrow_default_constructible<_NodeAlloc>::value) { }
    explicit forward_list (const allocator_type& __a) : __impl (_NodeAlloc (__a)) { }
    explicit forward_list (size_type __n) { __insert_n_after (__head (), __n); }
#if __cplusplus >= 201402L
    explicit forward_list (size_type __n, const allocator_type& __a)
        : __impl (_NodeAlloc (__a)) { __insert_n_after (__head (), __n); }
#endif
    forward_list (size_type __n, const value_type& __v)
    { __insert_n_after (__head (), __n, __v); }
    forward_list (size_type __n, const value_type& __v, const allocator_type& __a)
        : __impl (_NodeAlloc (__a)) { __insert_n_after (__head (), __n, __v); }
    template <class _InputIter, class = typename enable_if<
        !is_integral<_InputIter>::value>::type>
    forward_list (_InputIter __first, _InputIter __last)
    { __insert_range_after (__head (), __first, __last); }
    template <class _InputIter, class = typename enable_if<
        !is_integral<_InputIter>::value>::type>
    forward_list (_InputIter __first, _InputIter __last, const allocator_type& __a)
        : __impl (_NodeAlloc (__a)) { __insert_range_after (__head (), __first, __last); }
    forward_list (const forward_list& __x)
        : __impl (_NTraits::select_on_container_copy_construction (__x.__nalloc ()))
    { __insert_range_after (__head (), __x.begin (), __x.end ()); }
    forward_list (const forward_list& __x, const allocator_type& __a)
        : __impl (_NodeAlloc (__a))
    { __insert_range_after (__head (), __x.begin (), __x.end ()); }
    forward_list (forward_list&& __x)
        noexcept (is_nothrow_move_constructible<_NodeAlloc>::value)
        : __impl (std::move (__x.__nalloc ())) { __steal (__x); }
    forward_list (forward_list&& __x, const allocator_type& __a)
        : __impl (_NodeAlloc (__a))
    {
        if (__nalloc () == __x.__nalloc ())
            __steal (__x);
        else
            __insert_range_after (__head (), std::make_move_iterator (__x.begin ()),
                                  std::make_move_iterator (__x.end ()));
    }
    forward_list (initializer_list<value_type> __il)
    { __insert_range_after (__head (), __il.begin (), __il.end ()); }
    forward_list (initializer_list<value_type> __il, const allocator_type& __a)
        : __impl (_NodeAlloc (__a))
    { __insert_range_after (__head (), __il.begin (), __il.end ()); }

    ~forward_list () { __free_chain (__impl.__head.__next); }

    forward_list& operator= (const forward_list& __x)
    {
        if (this != &__x) {
            __copy_alloc (__x, typename _NTraits::propagate_on_container_copy_assignment ());
            assign (__x.begin (), __x.end ());
        }
        return *this;
    }

    forward_list& operator= (forward_list&& __x)
        noexcept (_NTraits::propagate_on_container_move_assignment::value
                  && is_nothrow_move_assignable<_NodeAlloc>::value)
    {
        __move_assign (__x, typename _NTraits::propagate_on_container_move_assignment ());
        return *this;
    }

    forward_list& operator= (initializer_list<value_type> __il)
    {
        assign (__il.begin (), __il.end ());
        return *this;
    }

private:
    void __copy_alloc (const forward_list& __x, true_type)
    {
        if (__nalloc () != __x.__nalloc ())
            clear ();
        __nalloc () = __x.__nalloc ();
    }
    void __copy_alloc (const forward_list&, false_type) { }

    void __move_assign (forward_list& __x, true_type)
        noexcept (is_nothrow_move_assignable<_NodeAlloc>::value)
    {
        clear ();
        __nalloc () = std::move (__x.__nalloc ());
        __steal (__x);
    }
    void __move_assign (forward_list& __x, false_type)
    {
        if (__nalloc () == __x.__nalloc ()) {
            clear ();
            __steal (__x);
        }
        else
            assign (std::make_move_iterator (__x.begin ()),
                    std::make_move_iterator (__x.end ()));
    }

public:
    // assignment reuses the existing nodes
    template <class _InputIter, class = typename enable_if<
        !is_integral<_InputIter>::value>::type>
    void assign (_InputIter __first, _InputIter __last)
    {
        __fl_link* __p = __head ();
        for (; __p->__next && __first != __last; ++__first) {
            __node (__p->__next)->__value = *__first;
            __p = __p->__next;
        }
        if (__p->__next)
            erase_after (const_iterator (__p), end ());
        else
            __insert_range_after (__p, __first, __last);
    }

    void assign (size_type __n, const value_type& __v)
    {
        __fl_link* __p = __head ();
        for (; __p->__next && __n; --__n) {
            __node (__p->__next)->__value = __v;
            __p = __p->__next;
        }
        if (__p->__next)
            erase_after (const_iterator (__p), end ());
        else
            __insert_n_after (__p, __n, __v);
    }

    void assign (initializer_list<value_type> __il) { assign (__il.begin (), __il.end ()); }

    allocator_type get_allocator () const noexcept { return allocator_type (__nalloc ()); }

    // [forwardlist.iter]
    iterator before_begin () noexcept { return iterator (__head ()); }
    const_iterator before_begin () const noexcept { return const_iterator (__head ()); }
    const_iterator cbefore_begin () const noexcept { return before_begin (); }
    iterator begin () noexcept { return iterator (__impl.__head.__next); }
    const_iterator begin () const noexcept { return const_iterator (__impl.__head.__next); }
    const_iterator cbegin () const noexcept { return begin (); }
    iterator end () noexcept { return iterator (0); }
    const_iterator end () const noexcept { return const_iterator (0); }
    const_iterator cend () const noexcept { return end (); }

    bool empty () const noexcept { return !__impl.__head.__next; }
    size_type max_size () const noexcept
    {
        size_type __m = _NTraits::max_size (__nalloc ());
        size_type __d = size_type (numeric_limits<difference_type>::max ());
        return __m < __d ? __m : __d;
    }

    // [forwardlist.access]
    reference front () { return __node (__impl.__head.__next)->__value; }
    const_reference front () const
    { return static_cast<const _Node*>(__impl.__head.__next)->__value; }

    // [forwardlist.modifiers]
    template <class... _Args>
    void emplace_front (_Args&&... __args)
    {
        _Node* __n = __make_node (std::forward<_Args>(__args)...);
        __link_after (__head (), __n, __n);
    }
    void push_front (const value_type& __v) { emplace_front (__v); }
    void push_front (value_type&& __v) { emplace_front (std::move (__v)); }
    void pop_front ()
    {
        __fl_link* __n = __impl.__head.__next;
        __impl.__head.__next = __n->__next;
        __destroy_node (__n);
    }

    template <class... _Args>
    iterator emplace_after (const_iterator __p, _Args&&... __args)
    {
        _Node* __n = __make_node (std::forward<_Args>(__args)...);
        return iterator (__link_after (__p.__n, __n, __n));
    }
    iterator insert_after (const_iterator __p, const value_type& __v)
    { return emplace_after (__p, __v); }
    iterator insert_after (const_iterator __p, value_type&& __v)
    { return emplace_after (__p, std::move (__v)); }
    iterator insert_after (const_iterator __p, size_type __n, const value_type& __v)
    { return iterator (__insert_n_after (__p.__n, __n, __v)); }
    template <class _InputIter, class = typename enable_if<
        !is_integral<_InputIter>::value>::type>
    iterator insert_after (const_iterator __p, _InputIter __first, _InputIter __last)
    { return iterator (__insert_range_after (__p.__n, __first, __last)); }
    iterator insert_after (const_iterator __p, initializer_list<value_type> __il)
    { return insert_after (__p, __il.begin (), __il.end ()); }

    iterator erase_after (const_iterator __p)
    {
        __fl_link* __n = __p.__n->__next;
        __p.__n->__next = __n->__next;
        __destroy_node (__n);
        return iterator (__p.__n->__next);
    }
    iterator erase_after (const_iterator __first, const_iterator __last)
    {
        __fl_link* __e = __last.__n;
        if (__first.__n != __e) {
            __fl_link* __n = __first.__n->__next;
            if (__n != __e) {
                __first.__n->__next = __e;
                while (__n != __e) {
                    __fl_link* __next = __n->__next;
                    __destroy_node (__n);
                    __n = __next;
                }
            }
        }
        return iterator (__e);
    }

    void swap (forward_list& __x)
#if __cplusplus >= 201402L
        noexcept
#else
        noexcept (!_NTraits::propagate_on_container_swap::value
                  || __rw_c11::__is_nothrow_swappable<_NodeAlloc>::value)
#endif
    {
        __swap_alloc (__x, typename _NTraits::propagate_on_container_swap ());
        __fl_link* __t = __impl.__head.__next;
        __impl.__head.__next = __x.__impl.__head.__next;
        __x.__impl.__head.__next = __t;
    }

private:
    void __swap_alloc (forward_list& __x, true_type)
    {
        using std::swap;
        swap (__nalloc (), __x.__nalloc ());
    }
    void __swap_alloc (forward_list&, false_type) noexcept { }

    template <class... _Args>
    void __resize (size_type __n, _Args&&... __args)
    {
        __fl_link* __p = __head ();
        for (; __p->__next && __n; --__n)
            __p = __p->__next;
        if (__p->__next)
            erase_after (const_iterator (__p), end ());
        else
            __insert_n_after (__p, __n, __args...);
    }

public:
    void resize (size_type __n) { __resize (__n); }
    void resize (size_type __n, const value_type& __v) { __resize (__n, __v); }
    void clear () noexcept
    {
        __free_chain (__impl.__head.__next);
        __impl.__head.__next = 0;
    }

    // [forwardlist.ops]
    void splice_after (const_iterator __p, forward_list& __x)
    {
        if (__fl_link* __f = __x.__impl.__head.__next) {
            __fl_link* __l = __f;
            while (__l->__next)
                __l = __l->__next;
            __x.__impl.__head.__next = 0;
            __link_after (__p.__n, __f, __l);
        }
    }
    void splice_after (const_iterator __p, forward_list&& __x) { splice_after (__p, __x); }

    // the element after __i
    void splice_after (const_iterator __p, forward_list&, const_iterator __i)
    {
        __fl_link* __n = __i.__n->__next;
        if (__p.__n != __i.__n && __p.__n != __n) {
            __i.__n->__next = __n->__next;
            __link_after (__p.__n, __n, __n);
        }
    }
    void splice_after (const_iterator __p, forward_list&& __x, const_iterator __i)
    { splice_after (__p, __x, __i); }

    // the elements in (__first, __last)
    void splice_after (const_iterator __p, forward_list&, const_iterator __first,
                       const_iterator __last)
    {
        if (__first != __last && __p != __first) {
            __fl_link* __f = __first.__n->__next;
            if (__f != __last.__n) {
                __fl_link* __l = __f;
                while (__l->__next != __last.__n)
                    __l = __l->__next;
                __first.__n->__next = __last.__n;
                __link_after (__p.__n, __f, __l);
            }
        }
    }
    void splice_after (const_iterator __p, forward_list&& __x, const_iterator __first,
                       const_iterator __last)
    { splice_after (__p, __x, __first, __last); }

    // the removed nodes are collected first: the value may be an element
    void remove (const value_type& __v)
    { remove_if (__rw_c11::__fl_equal_to<value_type>(__v)); }

    template <class _Predicate>
    void remove_if (_Predicate __pred)
    {
        forward_list __deleted (get_allocator ());
        __fl_link* __dt = __deleted.__head ();
        for (__fl_link* __p = __head (); __p->__next; ) {
            if (__pred (__node (__p->__next)->__value)) {
                __fl_link* __n = __p->__next;
                __p->__next = __n->__next;
                __dt = __dt->__next = __n;
                __n->__next = 0;
            }
            else
                __p = __p->__next;
        }
    }

    void unique () { unique (__rw_c11::__fl_equal ()); }

    template <class _BinaryPredicate>
    void unique (_BinaryPredicate __pred)
    {
        forward_list __deleted (get_allocator ());
        __fl_link* __dt = __deleted.__head ();
        for (__fl_link* __i = __impl.__head.__next; __i; __i = __i->__next) {
            while (__i->__next && __pred (__node (__i)->__value,
                                          __node (__i->__next)->__value)) {
                __fl_link* __n = __i->__next;
                __i->__next = __n->__next;
                __dt = __dt->__next = __n;
                __n->__next = 0;
            }
        }
    }

    void merge (forward_list& __x) { merge (__x, less<value_type>()); }
    void merge (forward_list&& __x) { merge (__x, less<value_type>()); }

    template <class _Compare>
    void merge (forward_list& __x, _Compare __comp)
    {
        if (this != &__x) {
            __impl.__head.__next = __merge (__impl.__head.__next,
                                            __x.__impl.__head.__next, __comp);
            __x.__impl.__head.__next = 0;
        }
    }
    template <class _Compare>
    void merge (forward_list&& __x, _Compare __comp) { merge (__x, __comp); }

    void sort () { sort (less<value_type>()); }
    template <class _Compare>
    void sort (_Compare __comp)
    {
        size_type __n = 0;
        for (__fl_link* __p = __impl.__head.__next; __p; __p = __p->__next)
            ++__n;
        __impl.__head.__next = __sort (__impl.__head.__next, __n, __comp);
    }

    void reverse () noexcept
    {
        __fl_link* __p = __impl.__head.__next;
        __fl_link* __r = 0;
        while (__p) {
            __fl_link* __n = __p->__next;
            __p->__next = __r;
            __r = __p;
            __p = __n;
        }
        __impl.__head.__next = __r;
    }

private:
    // merges the sorted chains __f1 and __f2, stably (__f1's first)
    template <class _Compare>
    static __fl_link* __merge (__fl_link* __f1, __fl_link* __f2, _Compare& __comp)
    {
        __fl_link __h = { 0 };
        __fl_link* __t = &__h;
        while (__f1 && __f2) {
            if (__comp (__node (__f2)->__value, __node (__f1)->__value)) {
                __t = __t->__next = __f2;
                __f2 = __f2->__next;
            }
            else {
                __t = __t->__next = __f1;
                __f1 = __f1->__next;
            }
        }
        __t->__next = __f1 ? __f1 : __f2;
        return __h.__next;
    }

    // sorts the chain of __n nodes at __f (null-terminated), stably
    template <class _Compare>
    static __fl_link* __sort (__fl_link* __f, size_type __n, _Compare& __comp)
    {
        if (__n < 2)
            return __f;
        if (__n == 2) {
            __fl_link* __s = __f->__next;
            if (__comp (__node (__s)->__value, __node (__f)->__value)) {
                __s->__next = __f;
                __f->__next = 0;
                return __s;
            }
            return __f;
        }
        size_type __half = __n / 2;
        __fl_link* __m = __f;
        for (size_type __i = __half - 1; __i; --__i)
            __m = __m->__next;
        __fl_link* __s = __m->__next;
        __m->__next = 0;
        return __merge (__sort (__f, __half, __comp), __sort (__s, __n - __half, __comp),
                        __comp);
    }
};

template <class _Tp, class _Alloc>
inline bool operator== (const forward_list<_Tp, _Alloc>& __x,
                        const forward_list<_Tp, _Alloc>& __y)
{
    typedef typename forward_list<_Tp, _Alloc>::const_iterator _Iter;
    _Iter __i = __x.begin (), __ie = __x.end ();
    _Iter __j = __y.begin (), __je = __y.end ();
    for (; __i != __ie && __j != __je; ++__i, ++__j)
        if (!(*__i == *__j))
            return false;
    return (__i == __ie) == (__j == __je);
}
template <class _Tp, class _Alloc>
inline bool operator!= (const forward_list<_Tp, _Alloc>& __x,
                        const forward_list<_Tp, _Alloc>& __y)
{ return !(__x == __y); }
template <class _Tp, class _Alloc>
inline bool operator< (const forward_list<_Tp, _Alloc>& __x,
                       const forward_list<_Tp, _Alloc>& __y)
{ return std::lexicographical_compare (__x.begin (), __x.end (), __y.begin (), __y.end ()); }
template <class _Tp, class _Alloc>
inline bool operator> (const forward_list<_Tp, _Alloc>& __x,
                       const forward_list<_Tp, _Alloc>& __y)
{ return __y < __x; }
template <class _Tp, class _Alloc>
inline bool operator>= (const forward_list<_Tp, _Alloc>& __x,
                        const forward_list<_Tp, _Alloc>& __y)
{ return !(__x < __y); }
template <class _Tp, class _Alloc>
inline bool operator<= (const forward_list<_Tp, _Alloc>& __x,
                        const forward_list<_Tp, _Alloc>& __y)
{ return !(__y < __x); }
template <class _Tp, class _Alloc>
inline void swap (forward_list<_Tp, _Alloc>& __x, forward_list<_Tp, _Alloc>& __y)
    noexcept (noexcept (__x.swap (__y)))
{ __x.swap (__y); }

}   // namespace std

#endif   // _RWSTD_RW_C11_FORWARD_LIST_H_INCLUDED
