// -*- C++ -*-
/***************************************************************************
 *
 * _c11_stack.h - C++11 and C++14 stack [stack]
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

#ifndef _RWSTD_RW_C11_STACK_H_INCLUDED
#define _RWSTD_RW_C11_STACK_H_INCLUDED

#include <rw/_c11_adaptors.h>
#include <deque>

namespace std {

// [stack]
#  define _RWSTD_C11_STACK_TOP                                                 \
    reference top () { return c.back (); }                                     \
    const_reference top () const { return c.back (); }                         \
    void pop () { c.pop_back (); }
_RWSTD_C11_SEQ_ADAPTOR (stack, deque, _RWSTD_C11_STACK_TOP)
#  undef _RWSTD_C11_STACK_TOP

}   // namespace std

#endif   // _RWSTD_RW_C11_STACK_H_INCLUDED
