# C++11 in stdcxx

The suite's C++ library is Apache stdcxx 5.0.0 (trunk). It is a C++98
library with a 2008 C++0x draft layer that is switched off and does not
build with a real C++11 compiler. This work adds the C++11 (and C++14)
library for the Clang front end. libc++ 8.0.1 (University of
Illinois/NCSA or MIT license; `compiler/stdcxx/LICENSE-libcxx.txt`) is
the reference for the design. Its test suite is the conformance test.

## Design

* **Gate.** `_RWSTD_CXX11` is defined when `__cplusplus >= 201103L` (psclang
  with `-std=c++11` and up; see `rw/_defs.h`). `_RWSTD_NO_CXX11` turns it
  off. In C++11 mode the 2008 draft layer is off (`_RWSTD_NO_EXT_CXX_0X`).
* **C++98 is unchanged.** The GCC front end, and psclang without
  `-std=c++11`, see the same headers as before. The library binary
  (`libstl`) is still built in C++98 and does not change.
* **Header-only.** The C++11 parts are templates and inline functions in
  `rw/_c11_*.h`, included by the standard headers in C++11 mode.
  `<type_traits>`, `<tuple>`, `<array>` and `<limits>` switch to them;
  `<utility>`, `<functional>` and `<memory>` add them. libcxxrt also supplies
  the C++14 sized-deallocation entry points declared by `<new>`.
* `_RWSTD_CONSTEXPR14` is `constexpr` from C++14 on (C++11 makes
  `constexpr` member functions `const`).

## Status

| Header | C++11/14 content | libc++ 8 tests (C++11, -O0) |
|---|---|---|
| `<initializer_list>` | new | (used throughout) |
| `<type_traits>` | all of C++11, C++14 `is_null_pointer` and `_t` aliases, on Clang's builtins | meta: 123/123 (+1 XFAIL for clang-4) |
| `<utility>` | `move`, `forward`, `move_if_noexcept`, `swap` (move, arrays), `declval`, C++11 `pair` (N4387 constructors, piecewise, `get`), `exchange`, `integer_sequence` | utility: 41/41 |
| `<tuple>` | `tuple` (allocator constructors, conversions), `get`, `make_tuple`, `tie`, `forward_as_tuple`, `tuple_cat`, comparisons, `ignore` | tuple: 54/55 |
| `<functional>` | `reference_wrapper`, `ref`/`cref`, INVOKE, `function` (small buffer), `bind` and placeholders, `mem_fn`, `hash` (scalars, pointers, enums), typed bitwise and C++14 transparent functors | function.objects: 88/88 |
| `<memory>` | `pointer_traits`, `allocator_traits`, `addressof`, `align`, `unique_ptr` (and `[]`), `make_unique`, `shared_ptr`, `weak_ptr`, `make_shared`, `allocate_shared`, `enable_shared_from_this`, pointer casts, `owner_less`, `get_deleter`, shared-pointer atomics | util.smartptr: 84/84; allocator.traits: 21/21; pointer.traits: 9/9 |
| `<vector>` | Normal and packed-bool C++11 constructors, allocator propagation, moves, initializer lists, emplacement and modifiers; bool proxy swaps and hashing | vector: 51/54 (three raw-pointer-incompatible reference tests; see TODO); vector.bool: 42/42 (C++11), 44/44 (C++14) |
| `<deque>` | C++11 constructors, allocator propagation, moves, initializer lists, emplacement, modern modifiers and map compaction | deque: 61/61 |
| `<iterator>` | Range access, move/reverse adapters and factories, move insertion, SFINAE-safe traits, constexpr input-iterator defaults | iterator reference tests: 156/157 (C++11), 157/158 (C++14); remaining test needs list move insertion |
| `<algorithm>` | Predicate/move algorithms, copy additions, query algorithms, min/max additions, bounded comparisons, move-only compaction, rotation, sort, heaps, partial sort, stable partition, selection and stable sorting | 143/143 applicable in C++14 at O2, including constexpr element queries and move-aware inplace_merge |
| `<string>` | Numeric formatting/parsing, UTF-16/32 aliases and traits, string hashes | conversions: 10/10; char.traits: 64/64 applicable |
| `<numeric>` | `iota`, move assignment in adjacent differences, safe inner-product iterator increments | numeric.ops: 9/9 applicable tests |
| `<exception>` | Exception handles, current/make/rethrow operations, nested exceptions, handler getters | propagation/nested: 10/10; original ownership/catch checks: 2/2 |
| `<array>` | `array` | array: 27/27 |
| `<map>`, `<set>` | Header-only red-black tree (`rw/_c11_tree.h`): allocator-aware nodes, POCCA/POCMA/POCS, piecewise moves of `pair<const K, V>`, libc++-style key extraction (no allocation for duplicate inserts), hints, C++14 transparent lookup | associative: 202/202 + 10 C++11 XFAIL (C++11), 220/220 (C++14) |
| `<unordered_map>`, `<unordered_set>` | Hash table (`rw/_c11_hashtable.h`) after libc++'s layout: one singly-linked list, each bucket pointing to the node before its first; prime or power-of-two bucket counts; local iterators; hash policy; `operator==` by equal-key groups | unord: 303/303 |
| `<forward_list>` | Header-only `forward_list` (`rw/_c11_forward_list.h`): links without values so `T` may be incomplete, chains built apart for exception safety, node-reusing `assign`, stable merge sort, aliasing-safe `remove`/`unique` | forwardlist: 64/64 |
| `<stack>`, `<queue>` | C++11 adaptors (`rw/_c11_adaptors.h`, `_c11_stack.h`, `_c11_queue.h`): container moves, allocator-extended constructors, `emplace`, `swap`, `uses_allocator` | container.adaptors: 96/96 |
| `<ratio>` | `ratio`, SI typedefs, overflow-checked arithmetic and comparisons | ratio: 13/13 |
| `<chrono>` | `duration`, `time_point`, casts, `system_clock`, `steady_clock` (inline `clock_gettime`), C++14 literals | time: 72/72 (C++11), 75/75 (C++14); the rest are C++17/20 |
| `<typeindex>` | `type_index`, `hash<type_index>`; inline `type_info::hash_code` | type.index: 10/10 |
| `<atomic>` | `atomic` (generic, integral, pointer), `atomic_flag`, free functions, fences, typedefs and lock-free macros on `__sync`: sequentially consistent throughout, 1/2-byte objects by a CAS on their aligned word, other sizes from a spin-lock pool | atomics: 51/51 |
| `<thread>`, `<mutex>`, `<condition_variable>`, `<shared_mutex>` | Header-only on pthreads (`rw/_c11_mutex_base.h`): `thread` and `this_thread`, the four mutexes (timed ones as a flag under a mutex and condition), `lock_guard`, `unique_lock`, variadic `lock`/`try_lock`, `call_once` (one shared lock, exception retry), `condition_variable(_any)`, `notify_all_at_thread_exit` (a pthread-key destructor), C++14 `shared_timed_mutex`/`shared_lock` | thread (without futures): 112/112 (C++11), 143/143 (C++14) |
| `<future>` | `promise`, `future`, `shared_future`, `packaged_task`, `async` (async and deferred), `future_error`/`future_category`; reference-counted shared states, allocator-aware for `promise` and `packaged_task` | futures: 66/66 |
| `<scoped_allocator>` | `scoped_allocator_adaptor`: uses-allocator construction through the outermost allocator, piecewise `pair` construction, propagation traits from all allocators | allocator.adaptor: 30/30 |
| `<cstddef>`, `<cstdint>` | `nullptr_t`, `max_align_t`; `<cstdint>` in C++11 mode | |
| `<limits>` | constexpr/noexcept numeric limits, lowest/max_digits10, Unicode/cv types and header-defined static-member storage | 34/37 psclang, 37/37 host; three runtime int128 compiler failures |
| `<cmath>` | C99 functions and suffixed forms, arithmetic overloads, boolean classification and comparison predicates | c.math: 3/3 |
| `<cinttypes>`, `<cfenv>`, `<cuchar>`, `<ctgmath>`, `<cstdbool>` | Native C interfaces imported into `std`, type-generic math/complex access, boolean compatibility | remaining C-header reference checks: 5/5 (including cstdint) |

New headers under validation are `<random>` (seed sequences, engines/adapters,
POSIX entropy, all C++11 distribution templates and shuffle) and `<regex>`
(traits, capture results, ECMAScript lookahead, POSIX grammar modes,
match and token iteration, and replacement). Fixed-sample random reference
differences and some regex syntax and locale coverage remain open.

The libc++ tuple-extension test `PR31384` differs from stdcxx and the
system C++ library. The remaining C++11 library work includes
container extensions, remaining algorithms, streams and the new headers
listed in the TODO.

**What's left:** `doc/stdcxx-cxx11-TODO.md`, item by item, with the
test tools in `compiler/stdcxx/tests/cxx11`.

**Next phases:**
1. Containers: move, `initializer_list` and `emplace` members for `list`,
   `basic_string`, `map`/`set`.
2. Remaining algorithm dependencies (`<random>`) and list-backed insertion coverage.
3. Streams and bitset additions. Exception handles and nested exceptions are implemented.
4. New headers: the rest of `<regex>` (`<thread>`, `<mutex>`,
   `<condition_variable>`, `<shared_mutex>` and `<future>` are done).

## Compiler bugs found on the way (psclang, fixed)

The library work turned up these clang2whirl bugs, most of them in
C++98 code as well:

* **`main` without `return`** returned garbage instead of 0.
* **Trivial copy and move constructors** were skipped:
  * in member initializers (`R(S& x) : s(x) {}` left `s` unset);
  * in `new T(t)`, including placement new.
* **Trivial copy inside an object.** A trivial copy into a member used
  the enclosing object's type.
* **Temporaries stored with the wrong type.** A temporary bound to a
  reference parameter was stored with its pointer type.
* **`&` of a reference** loaded one more time. This affected reference
  members, calls returning references and lambda captures.
* **Member operator calls on temporaries.** `C()(x)` passed the object's
  value as `this`.
* **Member pointers:**
  * a member function pointer could not initialize an aggregate member;
  * a member function pointer bound to a forwarding reference crashed.
* **`__builtin_addressof`** worked only on variables.
* **Constructor initialization state** leaked between empty bases and members.
* **Return expressions** read scalar values after local destructors ran.
* **Nontrivial value parameters** use invisible references through function
  signatures, ordinary calls and inherited constructor forwarding.
* **Member destructors** handle typedefs and specialized template types.
* **Conditional lifetimes** keep statement temporaries within their branch
  and construct class-valued alternatives into one destination.
* **Narrow enum casts** retain WHIRL's widened register types.
* **Nontrivial class results** use the caller's return area through direct,
  indirect and virtual calls, member pointers and adjusting thunks. This
  preserves self-referential objects and interoperation with host-compiled
  functions; a completed result must not be copied as raw aggregate bytes.
* **Cleanup sharing** compares destructor sequences without modifying them
  on a failed match, preserving reverse construction order on exceptional exits.
* **Optimized x86 exception unwinding** retains frame pointers in C++ functions
  with exceptions enabled, including helpers without local handlers. The
  existing frameless path lacks stack-adjustment CFI and could skip cleanups.
* **Returned class objects** are materialized before ordinary member calls.
  Inherited member operators on prvalues copy their base subobject's value
  into the object temporary.
* **Unbraced loop bodies** destroy expression temporaries on each iteration.
* **Empty-object pointer arithmetic** uses a nonzero stride while retaining
  empty-base layout optimization.
* **EH branch traversal** finds throwing calls after nonthrowing constructors,
  including exception objects thrown from an unbraced `if` body.
* **Class static data members** retain external linkage and ODR coalescing.
  This also fixes optimized string assignment across the runtime boundary.
* **Member calls through pointer prvalues** pass the allocated object address.
* **Namespace-scope initializer lists** receive runtime initialization.
* **Constructor exception cleanup** preserves argument temporary ownership.
* **Static-local destruction** registers the object address with `__cxa_atexit`.
* **Virtual-base construction** passes VTT arguments and initializes vptrs
  from construction vtables. Base casts use the active virtual-base offsets.
* **Nontrivial return values** use the hidden return pointer convention.
* **Out-of-line methods, vtables and thunks** export their ABI entry points.
* **Template static members** instantiate definitions through Sema.
* **Unconstructed temporaries** are not destroyed when their constructing
  call (or an earlier one) throws.
* **Aggregate members initialized by a constructor call** (`{ W (x) }`)
  compile; they asserted in `WN_CreateIstore`.
* **`return f (...);` in a void function** destroys the argument temporaries
  and the locals; it skipped both.
* **Class prvalues from a comma expression** are built in the destination;
  `return T (), f (), T ();` double-freed and leaked.
* **Temporaries of a store or return whose call throws** are destroyed; they
  had no landing pad.
* **Inline-function local statics and guards** coalesce across object files,
  so shared-pointer atomic operations share one lock pool. Inline function
  definitions also use weak external linkage.

`compiler/stdcxx/tests/cxx11/compiler-lifetime.pass.cpp` covers the reduced
lifetime, conditional construction, pointer call and enum regressions.
`compiler-virtual-base.pass.cpp` covers diamond inheritance, construction
dispatch, null and reference base casts, bit iterators and exact stream output.


Expanded x86-64 validation passes 488/489 tests in C++11 and 503/504 in
C++14 at both `-O0` and `-O2`. The remaining run failure is the libc++
tuple extension described above. Mixed GCC/psclang object files verify
nontrivial return values, value parameters, virtual-base construction and
thunks. Cross-file static initialization and threaded shared-pointer atomic
operations also pass.

Checking method: the same test is built with psclang and with the host
Clang over the same stdcxx headers and runtime. When the host build is
right and psclang's is wrong, the bug is in psclang.


Phase 3 adds the existing-header algorithm and numeric APIs listed above.
The original `phase3-algorithms.pass.cpp` checks min/max tie selection and
comparison complexity exhaustively on small sequences through forward
iterators, as well as counted copy, bounded comparisons and C++14 constant
evaluation. `shuffle` and reference tests that include `<random>` remain
pending Phase 4. Insertion adapters accept moved values, input iterators
have constexpr default constructors, and stream-buffer iterator traits are
corrected. The remaining insertion test depends on unfinished C++11 `list`
support. `remove`, `remove_if`, `unique` and `rotate` accept move-only values;
`rotate` returns the required iterator. Transform, replacement, swap, lexical
comparison and permutation loops avoid user-defined comma operators.
Sorting, heap operations and partial sorting move values through their helpers;
the sort pivot remains in the range until partitioning completes. Temporary
heap values use iterator value types rather than proxy aliases. `iter_swap`
finds ADL swaps for proxy references and otherwise preserves a value.
Stable partition owns raw temporary storage and its successfully constructed
prefix, reuses partial buffers recursively and falls back to rotation when no
buffer is available. `nth_element` keeps its pivot in the range and partitions
less/equal/greater keys separately, supporting move-only values and packed-bit
proxies without repeatedly scanning equal keys. `stable_sort` shares the owned
raw-buffer helper, moves the left merge run into available storage, and uses
rotation-based merging when the buffer is too small or allocation fails.
Left-run ties preserve stable order. Successfully constructed buffered values
are destroyed even when a move or comparison throws. Its reference suite and
the selection reference suite require the missing `<random>` header.
`stable-sorting.pass.cpp` supplies original coverage for both comparison
directions, partial/failed allocations, packed bits, object identity, stable
ordering, comparison bounds and resource cleanup on exceptions. It passes
with both compilers in C++11/14 at `-O0` and `-O2`.

The original `nth-element.pass.cpp` covers every selection position on small
inputs, descending comparisons, duplicate-heavy inputs, object identity,
packed-bit proxies and cleanup after comparison exceptions. It also exposed
psclang skipping loop-body destructors on `continue`. psclang now emits the
exited scopes' destructors before both `break` and `continue`, preserving
fallthrough paths and enclosing objects. `compiler-loop-cleanup.pass.cpp`
checks reverse destruction order across nested blocks, loops, switches and
range-for. Both new tests pass with psclang and the host compiler in C++11 and
C++14 at `-O0` and `-O2`.

The updated iterator/algorithm/numeric batch plus all original regressions
passes 299/330 selected tests in C++11 at `-O0` and 301/332 in C++14 at `-O2`.
There are no runtime failures: the same 31 compile failures remain (28 missing
`<random>`, two unmarked C++17 clamp tests and one list move-insertion test).
All original regressions pass at both levels: 19 applicable in C++11 and 20
in C++14. The loop cleanup regression and legacy sorting/partition probe also
pass in C++98 at `-O0` and `-O2`.

psclang keeps materialization statements inside each short-circuit operand.
Conditional class temporaries have guards for operand selection and successful
construction; normal and unwind cleanup respect those guards. The original
`compiler-short-circuit.pass.cpp` checks skipped and nested operands, null
pointers, full-expression lifetime and throwing constructors/consumers.
The eight previously failing stream-buffer iterator runtime tests now pass.
`phase3-move-iterators.pass.cpp` checks all insertion adapters with move-only
deque elements and the C++11 rotate return iterator. `<cstdio>` stops importing
`gets` in C++14, where the C library declaration is removed.

Phase 3 validation runs the full iterator, algorithm and numeric-operation
reference directories and eight original library/compiler regressions.
Both compilers pass 288/319 in C++11 and 289/320 in C++14 at `-O0` and
`-O2`, with no runtime failures in this batch. The 31 compile failures are
classified in the TODO. The broader C++14 `-O2` foundations
run, including all fourteen original passing regressions, passes 613/617:
three vector tests assume class iterators and the tuple extension test
`PR31384` differs from stdcxx and the system library. The packed-bool and move
iterator follow-up passes 74/74 at `-O2`. Shared and static C++98 library
objects rebuild, and all 11 legacy C++98/C++03 probes pass at both optimization
levels.


The sorting work also fixes psclang materialization into member addresses:
register-returned trivial class values are evaluated and stored at the member's
address, including nonzero offsets. Scalar pseudo-destructors and trivial
class destructors evaluate their object expression even though no destructor
call is needed. `compiler-member-return.pass.cpp` covers both reductions.
Constructor initializer calls now have unwind regions even before the ordinary
body scope. Each region snapshots the completed record members and bases;
escaping exceptions destroy that prefix in reverse order. Catches within the
constructor retain its members, references do not own their referents, and
initializer argument temporaries survive the consuming call. Construction must
succeed before its temporary is registered for destruction. The formerly
failing `compiler-member-init-unwind.pass.cpp` and the expanded
`compiler-constructor-cleanup.pass.cpp` cover these paths.

`<new>` exposes `get_new_handler` and `bad_array_new_length`. libcxxrt serializes
handler access with boolean CAS and explicit barriers, copies the callback
under the lock, and invokes it after unlocking. This also avoids the existing
MIPS value-CAS result bug and unsupported lock-release intrinsic. The runtime
supplies the new exception's constructors, assignment, destructor, RTTI and
`what()`. psclang now checks C++11 array bounds before allocation, including
payload/cookie limits and initializer-list counts. Invalid bounds select
`bad_array_new_length` for throwing allocation, or null for nonthrowing
allocation. Null allocation results skip cookie writes and initialization.
The new `compiler-array-length.pass.cpp` checks these paths, bound evaluation,
valid allocations and ordinary allocation failure. All eighteen original
regressions pass with psclang in C++14 at `-O0` and `-O2`; seventeen apply in
C++11 and pass at both levels. The runtime helper also cross-builds for IRIX.

The six allocation-error reference tests plus all seventeen original regressions
pass 22/22 in C++11 and 23/23 in C++14 (sized deletion is C++14-only), with both
compilers at `-O0` and `-O2`. The broader C++14 optimized foundations batch stays
599/603 without original tests, with the same four reference incompatibilities.
Shared and static libcxxrt rebuild on Linux and cross-build for big-endian
IRIX n32/MIPS IV. No new IRIX hardware execution is claimed.

## C library header checkpoint

The C++11 `<cmath>` additions live in `rw/_c11_cmath.h`; the C++98 overloads
remain unchanged. The new overloads preserve float and long-double return
types and promote integral/mixed arithmetic arguments as required. Constraints
keep unrelated user-defined types available for ADL. Classification predicates
return `bool`, include integral and long-double arguments, and use the compiler's
classification/sign builtins. Ordered comparisons first exclude NaNs, avoiding
the backend's unfinished C comparison intrinsics and preserving floating-point
flags for quiet NaNs. The reference cmath test includes overload/type checks.

`<cinttypes>`, `<cfenv>` and `<cuchar>` import libc's types and functions, while `<ctgmath>`
includes the math and complex interfaces and `<cstdbool>` provides the C++11
compatibility macro. `<cstdint>` already uses the native C types on the tested
configuration and passes the reference test. `c-library.pass.cpp` additionally
checks integer formatting/parsing and type identity, mixed overloads, ADL,
negative zero, subnormals, long-double classification, rounding modes, exception
flags and stateful UTF-16/32 conversions. Supplementary Unicode conversions
run when the host supplies the `C.UTF-8` locale; ASCII conversion is unconditional.

All eight selected C-header reference tests plus the original stable-sort and
C-header tests pass 10/10 with psclang and host Clang in C++11/14 at `-O0` and
`-O2`. All 200 shared/static C++98 library objects rebuild, and a legacy
stable-sort/math probe passes with GCC, psclang and host Clang at both levels.
The combined iterator/algorithm/numeric/C-header batch and all original
regressions pass 309/340 selected tests in C++11 at `-O0` and 311/342 in C++14
at `-O2`. The 31 compile failures are unchanged (missing random support, two
C++17 clamp tests and list move insertion), with no runtime failures.
These are Linux x86-64 results. IRIX's C++ library port still needs configuration
and execution coverage; its sysroot lacks `<uchar.h>`, and several fenv
functions use older `void` return signatures requiring adapters.

The integration work also exposed a psclang/library ABI problem with
namespaced external numeric-limits constants. It is now fixed by the variable
mangling change described below; `compiler-limits-constants.pass.cpp` is the
promoted reproducer. C math `nan` and `nextafter` work independently of those
constants.

## Numeric string conversion checkpoint

`rw/_c11_string_conversions.h` supplies all nine `to_string`/`to_wstring`
overloads and the narrow/wide `stoi`, `stol`, `stoul`, `stoll`, `stoull`,
`stof`, `stod` and `stold` interfaces. Parsing uses the matching libc function,
checks `ERANGE` and any narrower `int` range, and distinguishes invalid input
from out-of-range values. A scope guard restores the caller's errno on success
or exception; consumed positions change only after successful conversion.
Integer bases, locale rules, floating special values and signed zero follow libc.

Formatting uses the specified printf conversion forms, starts with a small
buffer and grows storage when necessary. The wide path handles libc returning
a negative value rather than the required size for an undersized buffer.
Maximum double and long-double fixed-point output is checked against libc.
The string and C-header additions are selected only in C++11/14 mode.

The ten reference conversion tests and `string-conversions.pass.cpp` pass 11/11
with psclang and host Clang in C++11 and C++14 at `-O0` and `-O2`. The original
checks cover signed/unsigned limits, range errors, unchanged error positions,
errno restoration, bases, embedded NULs, infinities, NaNs, signed zero and
large narrow/wide output. The follow-up `<cstdio>`/`<cstdlib>` exports also
pass both reference header tests across that matrix: bounded and variadic
formatting/scanning, C numeric conversions, long-long absolute value/division,
and `_Exit`. Unicode string aliases/traits are covered by the following checkpoint.

The combined C++14 `-O2` foundations/conversion/original-regression run is
629/633: three raw-pointer-incompatible vector reference tests still fail to
compile, and the unchanged tuple extension `PR31384` differs at runtime. All
23 original regressions pass in C++14 at both levels; 22 apply in C++11 and
pass at both levels. The eleven C++98/C++03 language probes remain green at
`-O0` and `-O2`.

## Unicode string checkpoint

The C++11 layer now supplies `u16string` and `u32string`, corresponding hashes,
dedicated `char_traits<char16_t>`/`char_traits<char32_t>` specializations and
`u16streampos`/`u32streampos`. The traits use `uint_least16_t`/`uint_least32_t`
as their integer types and compare numeric code-unit values rather than raw
byte order. Bounded search returns without inspecting an element after the
range, including null pointers with zero length. Memory moves support overlap.
Narrow, wide and Unicode scalar trait operations support C++11 constant
expressions; the new internal constexpr macro expands to nothing in C++98.

All 64 applicable character-trait reference tests pass; 15 C++20 char8_t tests
are excluded. With the ten numeric-conversion reference tests and
`unicode-strings.pass.cpp`, the focused batch passes 75/75 with psclang and
host Clang in C++11/14 at `-O0` and `-O2`. The original test checks position and
integer types, constant expressions, numeric ordering, overlapping moves,
zero-length operations and searches adjacent to a protected memory page.
String checks cover UTF-16 surrogate pairs, UTF-32 code points, embedded NULs,
noncharacter code units, copies/mutation, modifiers, reserve/resize and hashes.
These aliases store code units; they do not perform Unicode transcoding.

All 200 shared/static C++98 library objects rebuild. These results are from
Linux x86-64; IRIX C++ library configuration and execution remain separate work.
The Phase 3 string feature list is complete; Phase 2 basic_string
move/emplacement modernization is still open.

## Variable linkage checkpoint

psclang previously inferred variable mangling from the immediate declaration
context. An `extern "C++"` block inside a namespace hid that namespace, so
references to the GCC-built library's `__rw` numeric-limits constants used
unmangled names. Two namespaces declaring the same variable name inside these
blocks could also emit duplicate assembler symbols.

Variables with global storage now use Clang's ABI mangling decision. This
preserves C linkage and handles namespaced variables, static data members and
static locals, while ordinary function/template locals retain their local names.
The old failing limits test is now `compiler-limits-constants.pass.cpp`.
`compiler-variable-linkage.pass.cpp` checks distinct namespace variables,
constant data, shared C linkage, static members, guarded local initialization
and template-local values. Its provider/consumer build modes support separate
translation units produced by different compilers.

The linkage/Unicode/limits checks pass 3/3 with psclang and host Clang in
C++11/14 at `-O0` and `-O2`. All original regressions pass at both levels:
25 applicable in C++11 and 26 in C++14. C++98 linkage/limits/sorting checks
pass 3/3 at both levels, and all eleven C++98/C++03 language probes remain
green. Separately compiled psclang/host-Clang and psclang/GCC provider/consumer
objects link and run in both directions at `-O0` and `-O2` (eight combinations).
The combined C++14 `-O2` foundations/strings/traits/original-regression batch
passes 696/700 selected checks, with the same three raw-pointer-incompatible
vector compile failures and tuple-extension `PR31384` runtime difference.
There are 69 reference-marker exclusions and one expected failure.

## Catch-parameter and handler-exit checkpoint

psclang now invokes a nontrivial catch parameter's copy constructor instead
of copying its bytes. The parameter belongs to the handler's compound scope,
including empty handlers, and is destroyed after body locals. Temporary default
arguments to the copy constructor finish before the handler body begins. A
failure during parameter initialization enters a termination cleanup rather
than propagating to another handler.

Return, break and continue now end the catches they leave, interleaved with
lexical object destruction. Return values are evaluated before that cleanup.
This fixes a retained exception when returning an exception handle from a catch.
`compiler-catch-cleanup.pass.cpp` is an original C++98/11/14 regression for
copy/destruction counts, cleanup order, scalar and void returns, loop exits,
empty handlers, throwing parameter destructors, default arguments and the
required termination when copying a catch parameter throws.

## Exception handle and nesting checkpoint

`rw/_c11_exception.h` implements a pointer-sized `exception_ptr` with shared
primary-exception ownership, nullable comparisons, assignment and swap.
`current_exception` adopts the owned reference returned by libcxxrt;
copying retains a reference, and destruction releases it. `rethrow_exception`
uses the runtime's dependent-exception path, preserving object identity while
each throw owns its own unwind state. The runtime helper previously treated
an exception object pointer as an unwind-header pointer; it now locates the
primary header by the actual object layout. `make_exception_ptr` captures
failures thrown while copying the requested exception too.

`nested_exception` captures the current exception, supports shared copies and
terminates when asked to rethrow an empty handle. `throw_with_nested` wraps
eligible class types, preserving final types and existing nested-exception
bases. Its final-class query works in C++11 as well as C++14.
`rethrow_if_nested` excludes inaccessible/ambiguous bases, uses `addressof`
and checks polymorphic objects through RTTI. The header also exposes the
runtime's existing terminate/unexpected-handler getters. Header inclusion and
empty-handle use compile with `-fno-exceptions` in C++11/14.

The ten propagation/nested reference tests and two original regressions pass
12/12 with psclang and host Clang in C++11/14 at `-O0` and `-O2`.
`exception-handles.pass.cpp` checks ownership beyond a handler, cross-thread
copies/rethrows and identity, catch-copy independence, returns and loop exits,
throwing exception copies, nesting a runtime_error and required termination
for empty nesting or failed catch-parameter initialization. The full exception
reference directory passes 18/19 selected tests; the remaining unmarked test
requires the C++17 `uncaught_exceptions` counter API.

All 28 original regressions pass in C++14 and all 27 applicable ones pass in
C++11 at both optimization levels. The C++98 catch/loop/sorting checks pass
3/3 with both compilers at both levels, and all eleven C++98/C++03 language
probes remain green. Linux shared/static libcxxrt and all 200 C++98 stdcxx
objects rebuild; shared/static libcxxrt cross-build for IRIX n32 also succeeds.
These exception tests execute on Linux x86-64; no IRIX C++11 execution is claimed.

The combined C++14 `-O2` foundations/strings/traits/exceptions/original-regression
run passes 708/712 selected checks. The three vector reference compile failures
and tuple-extension PR31384 runtime difference are unchanged, with 69 reference
marker exclusions and one expected failure.


### Bitset and stream checkpoint

Bitset now provides the C++11 constexpr constructors, bounded character-pointer
constructor, `to_ullong`, `all` and hashing. Empty instances and shifts at or
beyond the logical size are handled in C++98 too. All 38 approved reference
checks pass with host Clang and psclang at `-O0`/`-O2`. The optimized mask
regression is fixed by limiting legacy signed-constant normalization to
32-bit operations; canonical constants also represent 64-bit results.

Streams support constrained rvalue insertion/extraction and the six money,
time and floating-format manipulators. Six reference checks and the original
integration test pass in C++11/14 at both optimization levels with both
compilers. Four locale-dependent references are excluded by the runner.
Error categories remain pending; the subsequent move/swap checkpoint is below. Hexadecimal floating output
uses the existing shared formatter: both float flags select `%a`/`%A` and
precision is ignored. This also changes that explicit flag combination for
C++98 callers of the shared library; ordinary formats retain their behavior.

This work also fixes x86-64 return-value lowering: only the low byte or word
is defined for narrow integral returns from native callees. Sixteen mixed
provider/consumer checks pass across GCC, host Clang and both PathScale
frontends at `-O0`/`-O2`. The IRIX backend builds with this guarded change;
these execution results are Linux x86-64 only. The broad C++14 `-O2` checkpoint
has 754/759 passes, 73 unsupported and one expected failure: the known three
vector reference incompatibilities, tuple extension mismatch, and the new
mask-expression compiler issue account for the five failures.

The subsequent wide-mask fix clears the fifth failure above: all 38 bitset
references now pass at psclang `-O2`. `compiler-wide-mask.pass.cpp` covers
the isolated optimizer regression in C++98/11/14 at three optimization levels.


### Stream move and swap checkpoint

Protected moves and swaps now cover `basic_ios`, input/output streams and the
shared virtual base of `basic_iostream`. Formatting, state, exception masks,
fill, ties, callbacks and user storage transfer without invoking callbacks.
Stream buffers expose protected copying and swapping. String/file buffers and
all six owning stream classes provide move construction, move assignment and
member/nonmember swap. Buffer allocations, get/put positions, file positions,
conversion state and caller-owned buffers travel with the resource; each
stream retains its own `rdbuf()` object. File-buffer assignment closes the
previous destination file before transferring ownership.

C++11 callers instantiate the affected classes instead of using the C++98
`extern template` declarations, which otherwise suppress emission of new
members absent from the shared library. Class layouts are unchanged. Both
C++98 shared/static libraries have been rebuilt. The older read/write
string-buffer constructor also incorrectly placed output at the end without
`ate`/`app`; the corrected positioning has C++98/C++14 narrow/wide checks.

The three original move suites and wide-mask regression pass with psclang and
host Clang in C++11/C++14 at `-O0`/`-O2`. The latest complete PathScale C++14
`-O2` original suite passes 35/35; the additional positioning regression passes
separately in both compiler modes. Eleven legacy C++98/03 probes still pass at
both optimization levels, and the IRIX backend builds with the mask fix.
The full host-original suite retains its compiler-array-length incompatibility;
its new stream tests pass.

Expanded base/string references give 49/62 passes with both compilers at
C++14 `-O2`, plus eight locale exclusions. Twelve assertions assume default
`flags()` contains no implementation bits; this library exposes extra legacy
bits. One allocator test needs a non-default-constructible allocator, which
string buffers do not yet preserve. Four ifstream move/swap references use
supplied input fixtures. Four file-buffer move/swap references cannot compile
their support header until `<codecvt>` exists. These limits remain in the TODO;
stream error categories depend on the forthcoming `<system_error>` header.


### Stream compatibility follow-up

The subsequent base/string/formatting reference checkpoint passes 71/71 with
both compilers at C++14 `-O2`, with eight locale exclusions. This clears the
allocator compile failure and twelve flag assertions recorded above.

Public `flags()` and flag-setting return values omit the cached numeric radix
and stdio synchronization marker. Numeric facets and internal manipulators
use an explicit internal accessor. Ordinary streams now start with exactly
`skipws|dec`, with locking enabled; callers can still explicitly request the
existing `nolock`/`nolockbuf` extensions. The stdio synchronization marker stays
attached to the stream when formatting is changed. C++98/C++11/C++14 tests cover
public flag round trips, decimal/octal/hex output, automatic-base input, radix-3
extensions and preservation of stdio synchronization.

String buffers retain the allocator supplied by the initial string and use it
for growth, destruction, external-buffer replacement and returned strings.
Moves and swaps keep allocations paired with a compatible allocator. Moving
between unequal nonpropagating allocators copies into destination-owned storage,
including get/put positions and locale. Failed growth or replacement preserves
the old contents. An empty allocator-storage specialization retains the measured
128-byte default char/wchar string-buffer and 256-byte string-stream layouts on
Linux x86-64. The C++98 shared/static libraries are rebuilt with these changes.
Original tests track allocation owners/counts and require all storage to be
released, including propagation, unequal allocator moves, narrow/wide streams,
caller-owned buffers and allocation failures.

The latest full PathScale original C++14 `-O2` run passes 38/38. New flag and
allocator checks pass with both compilers in C++11/14 at `-O0`/`-O2`; flags and
positioning also pass in C++98. All eleven legacy C++98/03 probes pass at both
optimization levels. A separate numeric-facet review exposed remaining iterator
comma, psclang constructor-expression, string-back and unsigned-overflow-state
issues; its 2/16 result is recorded in the TODO. `<codecvt>` and the
`<system_error>` dependency for stream error categories remain pending.


### Numeric facets and Unicode conversion

All sixteen numeric-facet references now pass with both compilers at C++14
`-O2`. The iterator loop uses builtin comma; psclang normalizes parenthesized
member callees consistently before lowering. Narrow unsigned extraction checks
the magnitude before applying negation at destination width and reports range
failure on saturation. Failed conversions store zero. Numeric bool conversion
sets a value on failure, and named booleans report EOF consistently. Clearing
basefield bits also invalidates the cached radix used for autodetection.

Floating input accepts hexadecimal exponents and infinity/NaN forms. Digit and
grouping buffers grow beyond their old fixed limits; grouping errors consume
the token and retain the converted value while setting failbit. The original
regression covers generic iterators with deleted comma, integer boundaries,
malformed grouping, long tokens, bool errors, float forms and string COW
endpoint mutation. These shared parsing fixes apply to C++98 callers too.
C++11 string `front()`/`back()` use the existing detaching element access.

The new original `<codecvt>` supplies UTF-8/UCS, UTF-16-byte/UCS, and
UTF-8/UTF-16-code-unit facets, with Maxcode limits, BOM modes, byte order,
surrogate validation, partial input/output, length and unshift. Complete scalars
are committed together; truncated or invalid input leaves the scalar's first
byte unconsumed. All 24 approved codecvt references pass with both compilers.
Original checks cover scalar boundaries, malformed/overlong UTF-8, partial
buffers, surrogate units, little-endian BOMs and a wide-file UTF-8 round trip.

The header also clears the file-buffer test-support dependency. File buffers
and owning file streams accept C++11 std::string filenames; all twelve selected
file-buffer/ofstream/fstream move/swap references pass. Together with numeric
and codecvt references and three originals, the checkpoint is 55/55 with both
compilers at C++14 `-O2`. New originals pass in C++11/14 at `-O0`/`-O2`; the
PathScale original suite passes 40 tests in C++11 and 41 in C++14. Parenthesized
calls and stream flags also pass in C++98, and the eleven legacy probes pass
at both levels. Libraries and the frontend have been rebuilt. IRIX backend
builds; Unicode/file execution is checked only on Linux x86-64.

The subsequent system-error/category checkpoint is below.


### System-error and stream-category checkpoint

The original `<system_error>` implements `errc`, error enum traits,
`error_category`, `error_code`, `error_condition`, factories, comparisons,
stream insertion, hashes and `system_error`. Generic/system category singletons
map available POSIX errors and preserve errno while forming messages. On Linux,
FreeBSD and Solaris, message conversion uses the available strerror_r ABI;
other platforms use the C library strerror fallback. Category identity is shared
across translation units. Stream headers add `io_errc`, `iostream_category`
and the corresponding trait/factories.

Concrete standard categories have explicit runtime constructors. This keeps
coalesced singleton objects and guard variables consistent between native Clang
and PathScale while psclang lacks static vptr initialization for some constexpr
polymorphic objects. The broader limitation remains in the TODO. The new header
also exposed virtual lowering bugs: vtable indices now use canonical method
declarations, calls through returned references dispatch virtually, and the
implicit object expression is evaluated once.

All 56 applicable system-error references and four stream-category references
pass with both compilers at C++14 `-O2`; the trait-variable reference is C++17.
Together with the stream/numeric/Unicode batch, the checkpoint is 171/171 with
nine exclusions. Original tests check custom ADL enums, equivalence in both
directions, messages, errno, hashing, threaded singleton use and exceptions.
Four mixed-compiler checks confirm shared category identity, returned codes
and thrown system_error objects at `-O0`/`-O2`. New originals pass in C++11/14
with both compilers at both levels; PathScale's full original suite passes
42 tests in C++11 and 43 in C++14. The virtual-call check also passes in C++98,
and exception-free C++11 header use passes with both compilers at both levels.
Eleven legacy C++98/03 probes remain clear. Execution coverage is Linux x86-64.

The modern `ios_base::failure` interface is still pending. Shared C++98 library
code throws `__rw_failure` and its existing subclasses; those objects currently
have the legacy base hierarchy and layout. Changing the header typedef alone
would make modern catches disagree with shared-library throws. Its system_error
base, stored code and code-aware constructors need a coordinated runtime/ABI
transition. The two modern failure references remain outside the passing
checkpoint. System_error also inherits the legacy runtime_error copy guarantees;
allocation-free/noexcept exception copying belongs in that transition audit.

### Guarded initialization and legacy atomic checkpoint (2026-11-20)

The later stream-failure ABI work supersedes the pending items in the preceding
historical checkpoint; see `stdcxx-cxx11-TODO.md` for the current status.
Throwing local-static initializers now unwind initializer locals/temporaries,
abort the guard, and allow waiting threads or later calls to retry. Successful
full-expression cleanup precedes guard release and object destructor
registration. Nested guards, catches/rethrows, static lambda captures and
mixed host/psclang inline statics have original regression coverage.

Discarded atomic results no longer make code expansion treat the following
EH region as an expression. x86 bitwise/exchange operations retain their
32-/64-bit width when their result is unused. Compiler barriers around legacy
`__sync` operations prevent optimized post-atomic reads from reusing earlier
memory values. The original atomic regression passes C++98/11/14 at `-O0`/`-O2`,
and the threaded initializer reproducer passes 50 consecutive executions.
The system-error/smart-pointer references pass 140/140 applicable tests in
C++14 at both optimization levels (three later-standard exclusions).
The full original regression target passes 54/54 in C++11 and 55/55 in C++14
at both optimization levels. The IRIX backend rebuilds with the shared fix.
This does not implement the remaining Phase 4 `<atomic>` header or complete
native ordered-atomic lowering. Execution coverage is Linux x86-64.

### Random and regex foundation checkpoint (2026-11-20)

The original header-only random implementation adds seed_seq, minstd/MT/ranlux
base engines, stream state, unbiased uniform sampling, canonical real generation,
Bernoulli trials and shuffle. Overflow-safe modular multiplication supports
full-width congruential parameters. Engine/seed/canonical references pass 45/45
with psclang in C++14 at both levels. The selected random and regex foundations
pass 106/110: two missing-adapter distribution compile failures, one missing
legacy ctype_base::blank compile failure, and a regex_error diagnostic-text
difference remain recorded, alongside seven locale exclusions. The validated
subset plus two originals passes 108/108 with both compilers at C++14 O0/O2.
Original tests
check full signed/unsigned ranges, narrow/nonzero-minimum generators, rejected
samples, state round trips, shuffling and custom locale facets.

Adding random unblocks algorithm references: 137/145 now pass at both levels,
up from 115/145. Remaining failures cover C++14 constexpr element queries,
move-only/self-move inplace_merge and C++17 clamp references. The original
suite passes 56/56 in C++11 and 57/57 in C++14 at both levels; both new originals
also pass with host Clang across that matrix. C++98 probes and both runtime
library targets remain clear. Runtime execution is Linux x86-64.

Random adapters, random_device, other distributions and the regex parser,
matching/results/iteration/replacement APIs remain separate TODO work. The
regex traits provide portable named characters and locale facets; full primary
collation and locale-specific multicharacter elements remain open.

### Random adapters and regex capture ranges (2026-11-20)

The header-only random implementation now includes discard-block,
independent-bits and shuffle-order engines, plus ranlux24, ranlux48 and knuth_b.
Shuffle-order indexing computes its scaled integer quotient exactly, including
full-width generators, without overflowing a product or using floating point.
The independent-bits engine implements the standard draw partition/rejection
sequence. Adapter serialization saves/restores decimal stream grammar and
formatting; failed or throwing extraction preserves the prior engine state.
The two previously blocked uniform-distribution evaluation references compile
and pass with the new aliases.

Regex capture ranges now provide the sub_match API and narrow/wide aliases,
including constexpr defaults, length/string conversion, comparisons against
captures/strings/pointers/characters and stream insertion. Unmatched ranges
behave as empty strings. Capture ranges do not implement match_results or
regex parsing/matching; the locale blank-mask gap also remains open.
The adapter/predefined-engine/uniform and capture reference batch passes
100/100 with both compilers in C++14 at O0/O2; its adapter/predefined-engine/
capture subset passes 63/63 with both compilers in C++11 at both levels.
Original checks add full-width arithmetic, narrow-generator rejection, unusual
stream formatting, extraction rollback, embedded NULs and list iterators.

The original matrix passes 58/58 in C++11 and 59/59 in C++14 at both levels.
An initial stream-flags compiler crash in C++14 O2 did not recur in four
isolated runs or the full affected-configuration rerun; neither changed header
is included by that test. This observation remains recorded in the TODO.

### Entropy, stateful sampling and initial regex matching (2026-11-20)

Original header-only additions include POSIX random_device and exponential,
normal and lognormal distributions. The entropy source accepts /dev/urandom,
owns a close-on-exec descriptor, retries interrupted/short reads and throws
system_error on open/read failure. It reports an unknown entropy estimate
(zero) and supplies no deterministic substitute. Cached normal samples survive
copying/serialization; reset clears them. Distribution extraction preserves
prior state on failure and restores formatting/precision across exceptions.

The original regex instruction compiler and ordered VM now support a subset
of ECMAScript: classes/ranges, shorthands, literals/escapes, dot, anchors, word
boundaries, alternatives, captures/noncapturing groups, backreferences and
bounded/unbounded greedy/lazy repeats. Empty iterations terminate; explicit
pattern/code/work/saved-state limits report regex_error. Match/search fill
allocator-aware match_results, preserving iterator-based captures, prefixes,
suffixes and positions; results format default and sed replacement strings.
Failed pattern assignment preserves the prior program, and moved-from regex
objects remain usable. Other grammars, lookahead, iterators and regex_replace
remain open, as do complete syntax/collation conformance. No whole-header
conformance is claimed. Element positions follow the distance-to-first-iterator
rule in the [element-access specification](https://eel.is/c++draft/re.results.acc).

The entropy/distribution references pass 57/57. The validated combined subset
passes 111/111 with both compilers in C++14 at O0/O2, with nine exclusions.
The new originals, including the explicit exception-disabled probe, pass with
both compilers in C++11/14 at both levels. A broad
80-test regex constructor/results/algorithm sample records remaining failures;
some reference files have disabled bodies, so counts do not prove grammar
support. Original checks cover short/interrupted/error reads, fd zero, cached
samples, stream rollback, captures/formatting, byte/wide/list input and resource
exhaustion. Execution coverage remains Linux x86-64.

The work also fixes psclang memory-reading builtin lowering: memcmp/strcmp/
strlen require memory-reference dependencies through intrinsic calls, and
intrinsic calls need conservative effect flags. The reduced optimized memcmp
failure and subsequent string/memory writes have an original regression.
Optimized host regex error cleanup requires frame pointers with the bundled
unwinder; hostcc.sh now retains them, as the PathScale driver already does.
This does not fix the underlying frameless-unwind limitation.

Exception-disabled library use exposed two more mismatches: psclang was lowering
header catch handlers despite absent exception tables, and the driver did not
forward exception/RTTI flags to preprocessing. Disabled-EH try lowering now
keeps only normal body scopes, and macro-changing options reach both phases.
The original exception-disabled source runs automatically using PATH64_FLAGS
metadata; runner self-checks verify that flags are honored.

The final original target passes 62/62 in C++11 and 63/63 in C++14 at both
optimization levels. All four runner self-checks pass. The explicit disabled-EH
regression passes with both compilers across the language/optimization matrix;
C++98 memory-intrinsic probes pass with psclang, host Clang and the GCC frontend.
The IRIX driver rebuilds; IRIX C++11 runtime execution remains unvalidated.

### Integer sampling and regex iteration/replacement checkpoint (2026-11-20)

Original implementations add geometric, binomial and Poisson distributions,
with parameter overrides, equality/reset and transactional stream extraction.
Binomial sampling conditions on beta order statistics; Poisson sampling uses
conditional arrival times and binomial draws. Large parameters avoid loops
proportional to trial/event counts. A private gamma proposal supports these
samplers; the public gamma_distribution API remains open.

regex_iterator preserves original-input positions and advances correctly after
empty matches, including a nonempty alternative at the same position.
regex_replace supplies all six overloads, default/sed formats, first-only and
no-copy flags. String formats preserve embedded NULs. Capture conversion also
supports iterators with a deleted overloaded comma. Iteration currently repeats
input materialization; performance optimization remains follow-up work.

The 66 selected distribution/iterator/replacement reference checks record
**60 PASS, six RUN** with psclang and host Clang in C++14 at O0/O2. The six
are eval.pass.cpp and eval_param.pass.cpp for binomial, geometric and Poisson:
fixed-seed sample skewness exceeds their relative tolerances. Unmodified
system-library control runs of each family's eval.pass.cpp also fail a
higher-moment threshold (binomial/Poisson kurtosis, geometric skewness).
These remain reported statistical differences, not passing references.
Original tests independently check PMF histograms, calibrated mean/variance
bounds over three seeds, central/rare binomial cases, large-parameter variance,
stream rollback, iterator progression and replacement flags.
The full original suite passes **64/64 C++11 and 65/65 C++14**, at O0/O2.
Execution coverage remains Linux x86-64; Phase 4 is still incomplete.

### Gamma and negative-binomial checkpoint (2026-11-20)

Original gamma_distribution supports float, double and long double, extending
our typed gamma proposal to shapes below one by uniform-power scaling.
negative_binomial_distribution samples a gamma mixture of Poisson rates;
p=1 returns zero without drawing from the engine. Both classes implement
parameter overrides, reset/equality, bounds and transactional serialization,
restoring stream formatting on failure or exceptions. Neither sampler keeps
cached state. Large success counts avoid one loop per success.

All three affected original distribution fixtures pass with psclang and host
Clang across C++11/C++14 at O0/O2. Coverage includes closed-form gamma CDF bins,
negative-binomial PMFs, calibrated multi-seed mean/variance bounds, small shapes,
large success counts, all gamma floating types and stream rollback.
The new 36-reference batch records **32 PASS and four RUN** in C++14 with
psclang at O0/O2 and host Clang at O2. The four RUNs are the gamma and
negative-binomial eval.pass.cpp/eval_param.pass.cpp fixed-sample kurtosis
checks. Unmodified system-library eval.pass.cpp controls also fail a kurtosis
threshold in both families. These remain reported differences; the strict
checkpoint selects the 32 passing API/state checks and retains the original
CDF/PMF/moment regression. No third-party implementation code was imported.

Weibull, extreme-value, chi-squared, Cauchy, Fisher-F, Student-t, discrete and
the two piecewise distributions remain open, alongside the other Phase 4 headers.
The full original suite passes **65/65 C++11 and 66/66 C++14**, at O0/O2.
Execution coverage remains native Linux x86-64.

### Continuous distribution checkpoint (2026-11-20)

Original implementations add Weibull, extreme-value, chi-squared, Cauchy,
Fisher-F and Student-t distributions. Inverse CDFs handle the first, second
and fourth; gamma/normal composition handles the others. The extreme-value
sampler retries a zero canonical sample before taking logarithms. All support
float/double/long double, parameter overrides, reset/equality and transactional
stream extraction with formatting and precision restoration. These samplers
keep no persistent cached state; serialization records their parameters.

The 108 selected references record **102 PASS, six RUN** with psclang and
host Clang in C++14 at O2. The six RUNs are eval.pass.cpp/eval_param.pass.cpp
for chi-squared, Student-t and extreme-value, failing fixed-sample kurtosis
thresholds. Unmodified system-library eval.pass.cpp controls fail chi-squared
kurtosis and Student-t skewness checks; the extreme-value control passes.
All failures remain recorded; reference files and thresholds are unchanged.
The strict checkpoint adds the 102 passing references, with independent
CDF-bin and calibrated mean/variance tests covering all six new samplers.
Original coverage also includes alternate parameters, float/long-double laws,
precision-preserving round trips, failed/throwing input, wide streams and zero
canonical endpoints. The original regression passes with psclang and host
Clang in C++11/C++14 at O0/O2. No third-party implementation code was imported.

Discrete and the two piecewise distributions remain open, alongside the other
Phase 4 headers and the remaining regex items. The full original suite passes
**66/66 C++11 and 67/67 C++14**, at O0/O2. Execution coverage is Linux x86-64.

### Weighted distributions checkpoint (2026-11-20)

Original discrete_distribution, piecewise_constant_distribution and
piecewise_linear_distribution complete the C++11 distribution template
inventory. They provide default/range/initializer/function/parameter
constructors, observers, parameter overrides, equality/reset and narrow/wide
streaming. Single-pass input is consumed once. Empty/single-boundary piecewise
ranges use the default unit interval; a zero requested interval count uses one
interval over the supplied endpoints.

Discrete and piecewise-constant weights specify probability mass; constant
densities account for interval widths. Piecewise-linear weights specify endpoint
heights and are normalized by trapezoidal area. See the standard formulas for
[discrete](https://eel.is/c++draft/rand.dist.samp.discrete),
[piecewise-constant](https://eel.is/c++draft/rand.dist.samp.pconst) and
[piecewise-linear](https://eel.is/c++draft/rand.dist.samp.plinear) distributions.
Normalization scales weights before summation and before narrowing to a real
result type. Cached cumulative masses support logarithmic interval selection,
skipping zero-mass bins at canonical zero. A rationalized quadratic inversion
samples linear densities, including rising, falling and nearly flat segments;
rounded samples are kept below their selected interval's upper boundary.

Stream extraction validates sizes, finite increasing boundaries and nonnegative
nonzero density/weight vectors before committing a replacement. Failed or
throwing reads preserve the previous parameters. Stored normalized values are
restored directly, avoiding a second normalization that could change equality.
Original regressions check multi-seed histograms/CDFs, all three real types,
parameter overrides, function evaluation points, single-pass input, overflow-
resistant normalization, adjacent endpoints and transactional narrow/wide I/O.
Subnormal round trips exposed an existing shared num_get defect: ERANGE from
strtof/strtod/strtold replaced a converted subnormal or signed zero with the
smallest normal value. The validator now preserves that conversion result;
the strtod-to-float fallback also stops clamping representable subnormals.
Overflow handling remains covered. Both runtime libraries were rebuilt, and
an independent iostream regression covers all floating types in narrow/wide
streams. See the [numeric extraction rules](https://eel.is/c++draft/facet.num.get.virtuals).
No third-party implementation code was imported.

The weighted reference subtree passes **73/73** with psclang and host Clang
in C++14 at O2, with no exclusions. The original weighted regression passes
with both compilers in C++11/C++14 at O0/O2. After rebuilding both runtime
libraries, the full original suite passes **68/68 C++11 and 69/69 C++14**,
at O0/O2; the weighted and subnormal fixtures also pass the full host matrix.

The earlier 16 fixed-sample higher-moment reference differences remain open;
this batch adds no new statistical exclusions. Phase 4 still has substantial
container, time, threading and regex work. Execution coverage is Linux x86-64.

### Numeric limits and constant lowering checkpoint (2026-11-20)

An original rw/_c11_limits.h supplies C++11 numeric_limits. It adds lowest(),
max_digits10, constexpr/noexcept value functions, char16_t/char32_t and cv
forwarding. Integer bounds and floating values come from compiler target
constants; plain-char signedness follows the compilation mode. The IEEE-format
check excludes double-double long double. Template base members have out-of-
class constexpr definitions so taking addresses works across translation units.
The C++98 header path and compiled-runtime interface remain available.

The reference batch has 37 checks. Host Clang passes all 37; psclang passes 34
and records three COMPILE failures in min.pass.cpp, max.pass.cpp and
lowest.pass.cpp. Those tests include runtime __int128 results: clang2whirl's
existing type mapping narrows that extension to I8 and wide integer literals
assert. This remains an explicit compiler follow-up, not a passing extension
claim. The strict checkpoint includes the 34 passing references.

New constexpr constants exposed two independent compiler defects, now fixed:
float/double APFloat constants no longer pass through host long double during
TCON creation, preserving signaling bits and NaN payloads; an enclosing integral
constant omitted from a lambda's capture list is folded at lvalue-to-rvalue
conversion instead of loading an outer function's stack slot. Actual capture
fields and address-taking retain their lvalue behavior. The existing oversized-
container regression now passes with constexpr size_t::max().

Original checks cover constexpr finite/nonfinite values, all standard integer
and floating types, Unicode types, primary/cv templates, ODR-used data, NaN
representation bits, omitted/nested captures and capture/local addresses.
Two-translation-unit address identity passes with both compilers at O0, and
unsigned plain-char mode passes at O2. C++98 host/GCC-front-end probes pass.
The full original suite passes **70/70 C++11 and 71/71 C++14**, at O0/O2.
The 37-reference plus four-original matrix passes 41/41 with host Clang and
38/41 with psclang across both language modes and levels; the three failures
are exactly the recorded int128 runtime cases.
No third-party implementation code was imported. Execution is Linux x86-64;
Phase 4 and the earlier statistical reference follow-ups remain open.

### Containers, ratio, chrono, typeindex and scoped_allocator (2026-11-21)

`map`/`set` and their multi forms use a new header-only red-black tree;
`unordered_map`/`unordered_set` and their multi forms a new hash table; both
follow libc++ 8's observable allocator behaviour, which its allocator
requirement tests check exactly (the argument types passed to `construct`,
no allocation for a duplicate key). The C++98 headers are unchanged under
`!_RWSTD_CXX11`. `stack`, `queue` and `priority_queue` are rewritten for
C++11. `<forward_list>`, `<ratio>`, `<chrono>`, `<typeindex>` and
`<scoped_allocator>` are new and header-only;
`steady_clock::is_steady` and `system_clock::is_steady` come from a class
template base so that odr-uses link without a library definition.

Two compiler defects were found and fixed. clang2whirl copied a byte for a
trivially copied empty class with an empty base, overwriting the subobject
sharing its address. The back end's localization asserted when a call's
result register was read in the block after a branchy conversion expansion
(float to unsigned 64-bit at -O2); it now follows merge blocks whose
predecessors all reach the same call.

The reference suites (associative, unord, forwardlist, container.adaptors, array,
vector.bool, ratio, time, type.index, allocator.adaptor) are in the checkpoint; all pass with
psclang in C++11 and C++14 at -O0/-O2 and with host Clang. The full check
(`check.py`) passed 849/851/854/854 before this batch; the C/C++ probes,
compiler-rt and ABI checks are unchanged.

### Atomics (2026-11-22)

`<atomic>` is header-only on the `__sync` builtins, the only ones psclang
lowers (4- and 8-byte operands). Every operation is sequentially consistent.
1- and 2-byte objects are updated by a compare-and-swap of their aligned
4-byte word (endian-aware), which fails and retries if any other byte of the
word changed; other sizes take a spin lock from a 64-entry pool keyed by
address. An original test (`atomic-contention.pass.cpp`) runs four threads
over neighbouring 1/2/4/8-byte, 3-byte and 16-byte atomics, a pointer, a
flag-guarded counter and a plain byte beside the atomics.

It found two psclang defects: volatile qualifiers were dropped in type
conversion (a spin loop on a volatile flag never terminated at -O2), and
`__sync_synchronize` was unimplemented. Both are fixed. The legacy front
end's 1-byte `__sync` returns wrong values, so the narrow back-end forms
remain an open compiler item.

### Threads (2026-11-22)

`<thread>`, `<mutex>`, `<condition_variable>` and C++14 `<shared_mutex>` are
header-only on pthreads, in `rw/_c11_mutex_base.h` (mutex, locks,
`condition_variable`, the thread-exit list) and the public headers. State
shared by every translation unit (the `call_once` lock and condition, the
pthread key whose destructor runs `notify_all_at_thread_exit` work) lives in
static data members of class templates, because the library binary stays
C++98. Timed mutexes wait on a condition instead of using
`pthread_mutex_timedlock`, which IRIX lacks; condition waits time out on
`system_clock` through `pthread_cond_timedwait` and are measured against
`steady_clock`, as in libc++.

Including both `<memory>` and `<atomic>` used to fail, because each defined
`memory_order`; the enum is now in `rw/_c11_memory_order.h`.
`threads-once-headers.pass.cpp` covers that, concurrent `call_once` whose
first attempt throws, and `condition_variable_any`. The libc++ thread tests
(except futures) pass with psclang and with host Clang, repeatedly at -O2.

`<future>` (2026-11-22) adds a reference-counted shared state with a
mutex and condition (allocator-aware for `promise` and `packaged_task`),
deferred and asynchronous states that run their function in `__execute`
(the future from `async` waits in its last release), and a type-erased,
move-only `packaged_task` function. `futures`: 66/66 in C++11 and C++14.
It found three psclang bugs, now fixed: unconstructed temporaries destroyed
by the landing pad of the call that constructs them, aggregate members
built by a constructor call asserting in `WN_CreateIstore`, and
`return f (...);` in a void function skipping all cleanups. The full check
passes 1950/1950 (C++11) and 2007/2007 (C++14) at -O0/-O2; the probes,
compiler-rt and ABI checks are unchanged. The full check now passes 1881/1881 (C++11) and 1938/1938 (C++14) at
-O0/-O2; the probes, compiler-rt and ABI checks are unchanged.

### Allocation replacement and regex state limits

The existing allocation and deallocation fallbacks in ELF libstl builds
use weak definitions so a program can replace them in a static link. The
scalar nothrow overload in libcxxrt and the stdcxx nothrow fallbacks call
their corresponding throwing overloads. On Linux x86-64, all 22 applicable
C++14 allocation reference tests pass at O0 and O2 with
`-fpsclang -fsized-deallocation`. The array-bound regression passes with
psclang. Host Clang links it and still lowers invalid bounds differently.

The psclang driver forwards both sized-deallocation options through
preprocessing and compilation. Array deallocation recovers the original
allocation pointer and byte count from the Itanium ABI cookie. The count
tracks innermost elements and the prefix preserves their alignment.
Scalar and virtual deleting-destructor paths use the size type selected
for the target. [Itanium C++ ABI](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#array-cookies)

The regex matcher allocates one position per guarded repetition.
The saved-state cap counts those positions
and captures. ECMAScript parsing also rejects decimal digits immediately
following `\0`. The C++14 regex reference sweep passed 150 of 151
applicable tests at both O0 and O2. All 15 locale-gated cases passed in a
separate run.

### Regex input traversal and random draw counts

Regex iteration and replacement index random-access ranges directly.
Bidirectional ranges use a table of iterator positions to support
backtracking. Basic and grep backreferences require a participating
subexpression and accept a participating empty capture.

`generate_canonical` computes its draw count from the actual generator
range, including ranges between powers of two. Direct tests verify the
returned value and the number of generator calls.

On Linux x86-64, the C++14 reference runs passed 477 of 493 random tests
and 150 of 151 applicable regex tests at O0 and O2. The random failures
are the same fixed-seed moment assertions. The regex failure checks exact
diagnostic wording. All 15 locale-gated regex tests passed directly.

### Small-degree ratio sampling and regex traits

Fisher F and Student t reuse the gamma sampler's retained factors to
recover their ratios when a gamma intermediate rounds to zero or infinity.
Both preserve the order and count of engine draws. The regression covers
finite ratios even when the individual factors underflow, including
subnormal degrees of freedom for Fisher F.

The regex parser uses the supplied traits object's `value` function for
decimal bounds and backreferences and for octal and hexadecimal escapes.
The traits regression checks which radices the parser requests.

The Linux x86-64 in-tree suites pass all 94 C++11 and 95 C++14 tests
at O0 and O2. The C++14 random and regex reference sweeps retain all
prior per-file results at both optimization levels. The 15 locale-gated
regex cases pass directly.

### Nullable regex repetition and scaled Weibull samples

After an ECMAScript repetition reaches its minimum count, any further
iteration must consume input. A failed empty attempt leaves the previous
captures available. Skipping a bounded iteration resumes the rest of the
expression immediately.

The direct locale run passes 14 of 15 libc++ 8 files. The remaining test
expects a capture to participate when the enclosing quantifier runs zero
times. The C++11 match puts both iterators of the unmatched group at the
end of the input. [C++11 regex_search postconditions](https://timsong-cpp.github.io/cppwp/n3337/re.alg.search)

The Weibull sampler combines the scale and exponent in logarithms if an
intermediate power rounds outside the normal range and scaling can recover
the result. The original draw still supplies the sample.

The Linux x86-64 in-tree suites pass all 94 C++11 and 95 C++14 tests at
O0 and O2. The regular C++14 random and regex reference runs retain the
same per-file results at both optimization levels.

### Random tail quantiles and ECMAScript escape syntax

Cauchy sampling computes the tail quantiles using the distance to the
uniform endpoint. This preserves tiny offsets near the tangent poles.
The sampler retries an exact zero draw. Extreme-value sampling uses
fused multiply-add when the scaled quantile risks overflow and the
location can cancel it. Fixed engine draws cover both tails and check
draw counts for float, double and long double.

ECMAScript shorthand and control escapes use the spelling defined by the
grammar. The default regex traits recognize standard bracket class names
regardless of the locale facet's case mapping. Case-insensitive matching
still uses the supplied traits to compare input characters.
[C++11 regex grammar](https://timsong-cpp.github.io/cppwp/n3337/re.grammar)

On Linux x86-64, all 94 C++11 and 95 C++14 in-tree tests pass at
`-O0` and `-O2`. A C++98 include and link probe passes with the legacy
front end. At both optimization levels the C++14 libc++ 8 reference
results match the previous per-file results, with 477 of 493 random
tests and 150 of 151 applicable regex tests passing. Direct execution
passes 14 of 15 locale-gated regex tests at both levels.

### String-literal array bounds

psclang checks the full length of a braced string initializer before
allocating an array, including the terminating NUL. It copies the
literal and zero-fills any excess elements on successful allocations.
The C++11/C++14 regression covers throwing and nonthrowing allocation,
narrow and wide strings, and exact and padded bounds at both optimization
levels. [C++14 new-expression rules](https://timsong-cpp.github.io/cppwp/n4140/expr.new)

A standalone C++14 probe with a class-specific allocator reproduces
host Clang 21.1.8's `SIZE_MAX` request at `-O0` and `-O2` with the
system runtime. The allocator throws `bad_alloc`. psclang throws
`bad_array_new_length` before the allocator runs.

### Linux x86-64 C++14 verification

The November 29 sweep used psclang with the approved libc++ 8.0.1
reference. The regular checkpoint passed all 1,990 applicable reference
files at `-O2`, with 280 excluded by the runner. All 95 in-tree tests
passed at both `-O0` and `-O2`.

| Extended `-O2` reference selection | Pass / applicable | Excluded | XFAIL |
| --- | ---: | ---: | ---: |
| Language support, limits and utilities | 589 / 614 | 51 | 1 |
| Containers | 921 / 930 | 68 | 0 |
| Algorithms, iterators, numeric operations, C headers, strings and Unicode conversions | 409 / 409 | 39 | 2 |
| Streams and stream buffers | 100 / 100 | 12 | 0 |
| Atomics, threading, scoped allocators, ratio, chrono and type indexing | 392 / 392 | 201 | 0 |
| Random and regex | 627 / 644 | 16 | 0 |
| Dynamic allocation with sized deallocation enabled | 22 / 22 | 14 | 0 |
| Total | 3,060 / 3,111 | 401 | 3 |

The 27 compile failures include missing `DECIMAL_DIG` in `<cfloat>`,
23 feature-test files that check macros or expect later-standard headers,
and the three previously recorded vector reference incompatibilities.
The 24 runtime failures are the tuple-extension check, six list
allocation tests, 16 fixed-seed random moment assertions and one regex
diagnostic string check.

The stream run used the two data files required by the input-stream
tests. The deque range-insertion test timed out at the default 30-second
limit during the parallel run and passed on an isolated retry with a
90-second limit. That retry is included above. The allocation reference
selection also passed 22 of 22 applicable files at `-O0`.

Per-file results for this build are in
`build-x86-audit/libstdcxx/cxx14-verification/reference-O2.json`. The same
directory has the regular-checkpoint results, in-tree results and raw
logs, including the initial timeout and retry.

### Floating-point header and scalar array initialization fixes

The staged compiler's floating-point header can omit `DECIMAL_DIG` in
strict C++ mode. In C++11 and later, both `<cfloat>` and `<float.h>`
use the compiler's target value when the underlying header omits the
macro. The original numeric-limits regression checks the precision
needed to round-trip a `long double`. The approved `<cfloat>` reference
passes in C++11 and C++14 at `-O0` and `-O2`.

psclang now value-initializes the unlisted elements of a dynamically
sized scalar array with a braced initializer. The regression starts
with nonzero storage and checks empty integer lists, partial floating
lists and null pointer tails for successful nonthrowing allocation.

All 94 C++11 and 95 C++14 in-tree checks pass at both optimization
levels on Linux x86-64. The C++14 allocation reference selection also
passes all 22 applicable tests at both levels with sized deallocation.
The class-array probe at this checkpoint reproduced skipped default
construction for elements omitted from a braced initializer.

### Braced class-array initialization

psclang initializes the explicit elements first and uses the semantic
array filler for the remaining elements. It tracks the end of the
completed prefix across rows of multidimensional arrays. If initialization
throws, the landing pad destroys the completed elements in reverse order
and calls the matching deallocator with the original allocation pointer.
Sized deallocation recovers the request from the array cookie. Placement
deallocation reuses the saved allocation arguments.

The runtime's `__cxa_vec_cleanup` calls `std::terminate` if an element
destructor throws during unwind. The original regression covers explicit
and omitted elements, default-argument lifetimes, partial rows,
nonthrowing allocation that returns null, and the terminate path.
[C++14 constructor unwinding](https://timsong-cpp.github.io/cppwp/n4140/except.ctor)
[Itanium C++ ABI array cleanup](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#array-ctor)

On Linux x86-64, all 95 C++11 and 96 C++14 in-tree tests pass at both
`-O0` and `-O2`. All 22 applicable C++14 allocation reference tests
pass with sized deallocation enabled at both levels. The class-array
regression also passes when linked with the static C++ ABI runtime.

### Unbraced class-array construction and cleanup

The `new T[n]` and `new T[n]()` paths now share the class-array loop
and unwind logic used for braced initializers. The constructor's arguments
are evaluated for each element, and their temporaries are destroyed before
the next element is constructed. A constructor or argument failure releases
the completed prefix and calls the matching deallocator. The regression
exercises flat and multidimensional allocations and verifies that placement
arguments are evaluated once. [C++14 constructor unwinding](https://timsong-cpp.github.io/cppwp/n4140/except.ctor)

On Linux x86-64, all 95 C++11 and 96 C++14 in-tree tests and all 22
applicable C++14 allocation references pass at `-O0` and `-O2`. A
C++98 probe exercises the unbraced paths at both levels. The expanded
regression also passes with the static C++ ABI runtime.

### Zero-initialization in new-expressions

psclang clears the storage before calling a constructor when the AST
requires zero-initialization. It then sets the ABI null representation
for pointers to data members. This includes nested arrays, the first
named member of a union, and members of direct and virtual bases.
Trivial default constructors of base subobjects preserve the
initialization performed for the complete object.
[C++14 initialization](https://timsong-cpp.github.io/cppwp/n4140/dcl.init)
[Itanium C++ ABI data member pointers](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#data-member-pointers)

The regression uses storage filled with nonzero bytes and checks scalar,
placement, and array new-expressions. It also covers braced arrays,
trivial classes, direct and virtual inheritance, and standalone
pointers to data members.

On Linux x86-64, all 96 C++11 and 97 C++14 in-tree tests and all 22
applicable C++14 allocation references pass at `-O0` and `-O2`. The
new regression also passes with host Clang and in a psclang build
with exceptions disabled.

### Deallocation after initialization and destruction throw

Scalar `new` registers cleanup after allocation succeeds. If an
initializer or constructor argument throws, the landing pad calls the
matching deallocator with the original pointer and any size or placement
arguments. The same lowering supplies the deallocation call for arrays.
[C++14 new-expression rules](https://timsong-cpp.github.io/cppwp/n4140/expr.new)

For potentially throwing array destructors, psclang uses the Itanium ABI
`__cxa_vec_delete2` and `__cxa_vec_delete3` entry points. The runtime
finishes destruction in reverse order and calls the selected unsized or
sized deallocator before propagating the first exception. If another
element destructor throws during that cleanup, the runtime terminates.
[Itanium C++ ABI array cleanup](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#array-ctor)

On Linux x86-64, all 97 C++11 tests, 98 C++14 tests, and 22 applicable
C++14 allocation references pass at `-O0` and `-O2`. The unwind
regression also passes with host Clang and with the static ABI runtime.


### November 30 verification

On Linux x86-64, the regular psclang checkpoint against libc++ 8.0.1
passed all applicable cases at both `-O0` and `-O2`.

| Standard | In-tree passes | Reference passes | Reference exclusions | Reference XFAIL |
| --- | ---: | ---: | ---: | ---: |
| C++11 | 97 | 1,934 | 326 | 10 |
| C++14 | 98 | 1,990 | 280 | 0 |

The extended C++14 `-O2` sweep used the same 3,515 files as November 29.
It passed 3,061 of 3,111 applicable files, with 26 compile failures, 24
runtime failures, 401 exclusions and three XFAILs. Per-file comparison
found one status change, a pass for `support.limits/c.limits/cfloat.pass.cpp`.
All 22 applicable sized-deallocation references also passed at `-O0`.
Fourteen of the 15 locale-gated regex references passed at both levels.
The remaining case checks the start position of a zero-iteration capture
in ECMAScript search.

NetBSD 11.1 reports the active locale categories as slash-separated names.
stdcxx now uses that separator when its configuration probes leave it
unspecified. The stdcxx build also avoids identifiers reserved as
`__used` and `__weak` macros by NetBSD system headers.

A native GCC 12.5 host build of stdcxx passed a C++14 smoke test at
`-O0` and `-O2`. The probe used a test-only adapter for Clang's
`__is_convertible_to` intrinsic. The same test passed with native psclang
at both optimization levels using the GCC-built stdcxx and NetBSD's
C++ ABI runtime. It exercised name round-tripping, environment selection,
Czech ISO-8859-2 wide character classification, and narrow and wide regex
ranges and equivalence classes. On this installation, the Czech locale has
C collation and no system definition of the multicharacter collating
element `ch`.
