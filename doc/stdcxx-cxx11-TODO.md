# C++11 stdcxx: TODO

The C++11 (and C++14) library for the Clang front end (psclang) is being
added to stdcxx. `doc/stdcxx-cxx11.md` has the design and what is done.
This file lists what is left, for anyone who wants to take a piece. Put
your name on an item before you start, and tick it off (or update the
numbers) in the same change that does it.

## Remaining scope

The November 21–22 contributions implement associative and unordered containers,
container adaptors, forward_list, ratio, chrono, typeindex, scoped_allocator,
atomic, thread, mutex, condition_variable, shared_mutex and future. The Phase 4
table records the supported library versions and reference coverage.

The remaining Phase 4 regex work covers grammar edge cases and resource
behavior beyond the tested cases. Validation of libc locale integration on
FreeBSD is pending. NetBSD 11.1's system locale fallback was verified with
host GCC and psclang. The algorithm
follow-up below closes the six failures from the November 25 audit. Random
sampling still differs from the fixed-seed reference assertions. The compiler
follow-ups cover native atomic ordering on other platforms and an external
host-Clang array-bound discrepancy. Hosted i386 and IRIX validation remain open.

### November 30 verification

On Linux x86-64, the in-tree psclang tests passed 97/97 in C++11 and
98/98 in C++14 at both `-O0` and `-O2`. The regular libc++ 8.0.1 checkpoint
passed 1,934/1,934 applicable C++11 references and 1,990/1,990 C++14
references at each optimization level. The extended C++14 `-O2` selection
passed 3,061/3,111 after the existing `<cfloat>` fix. The remaining 50
outcomes match the November 29 sweep. The locale-gated ECMAScript search
discrepancy and external host-Clang array-bound discrepancy reproduced at
both optimization levels.

The NetBSD locale checks and Linux reference details are recorded in the
[November 30 verification](stdcxx-cxx11.md#november-30-verification).

### November 29 C++14 verification

The Linux x86-64 sweep covers the entire regular reference checkpoint and
additional core library, container, algorithm, stream, random and regex
tests. The [verification results](stdcxx-cxx11.md#linux-x86-64-c14-verification)
record the broader sweep and its remaining failures. The `<cfloat>` check
exposed a missing `DECIMAL_DIG` macro in the staged C++14 headers.

The other tracked TODO files are component backlogs for the assembler,
libunwind and PathDB. This checkpoint covers the active PathScale C++11/14
library and compiler backlog.

### November 27 verification

Linux x86-64 psclang in C++14 at O2 passed 477/493 random reference tests.
All 16 failures were the recorded fixed-seed higher-moment assertions.
The regex sweep passed 150/151 applicable tests and excluded 16. Its
sole failure checks the exact wording of an invalid collating element
diagnostic.

### November 25 verification

On native Linux x86-64, `ninja -C build-x86-audit stdcxx-check` passed
80/80 original tests in C++11 and 81/81 in C++14 at O0 and O2. The
CMake configuration had the optional reference path unset. The approved
libc++ 8.0.1 references were run separately with psclang in C++14 at O2.

| Reference selection | Result |
| --- | --- |
| Contribution checkpoint for containers, atomics, ratio, chrono, typeindex, scoped_allocator, threads and futures | 1,146/1,146 applicable files passed. The runner excluded 260. |
| Algorithms | 137/143 passed. Five compile failures and one runtime failure remain. The runner excluded five and classified two as XFAIL. |
| Random | 477/493 passed. All 16 previously recorded higher-moment failures reproduced. |
| Regex | 113/151 passed. There were 14 compile failures, 24 runtime failures and 16 exclusions. Remaining cases include token iterators, grammar and lookahead, syntax and error codes, resource-limit behavior and locale traits. |
| Runtime int128 min, max and lowest | All three reference files reproduced the psclang frontend failure. |
| cuchar | 1/1 passed. |

These are pass-file runs. The results cover the Linux stage and the listed
test configurations. The broader reference matrix and IRIX runtime checks
remain open.

### Algorithm and random follow-up (2026-11-25)

All six algorithm failures from the audit now pass. The C++14 constexpr
overloads reuse the existing comparison behavior. The C++11 merge uses
the stable-sort buffer owner, constructs the smaller run by moving, and
merges forward or backward without assigning an already placed tail.
The reference merge setup also exposed a self-swap in shuffle. Skipping
that swap preserves the engine draws and the permutation. Original checks
exercise both buffer directions with bidirectional iterators, stable ties,
limited storage, and throwing moves and comparisons.

The 16 untouched libc++ reference files still fail with Path64. A control
run with system libstdc++ also failed higher-moment assertions in 14 of
those files. Both extreme-value files passed in the control. This evidence
supports keeping the failures visible as reference differences.

The new original test samples each failing-case distribution with three
seeds. It checks the first four moments about the theoretical center and
scale against bounds derived from the variance of each sample moment.
The reference laws come from probability recurrences or theoretical
cumulants and moments through order eight. The focused suite passes with
psclang and host Clang in C++11 and C++14 at O0 and O2. The native original
suite passes 81/81 in C++11 and 82/82 in C++14 at both optimization levels.

### Native regex follow-up (2026-11-26)

Token iterators adapt the existing match iterator and enumerate whole matches,
captures and gaps. Copies keep their own cursor and suffix state. A split emits
the entire range when there is no match, and omits an empty suffix after the
last match. [Token iterator specification](https://eel.is/c++draft/re.tokiter)

ECMAScript lookahead runs an assertion from the current input position under
the enclosing match's work and saved-state limits. Positive assertions keep
captures from the first successful branch. Negative assertions discard their
probe captures. The enclosing match resumes at the same input position.

The original regression checks atomic lookahead, outer backreferences,
zero-width matches, capture isolation, token copies and suffix behavior.
The approved checkpoint now includes the token iterator and lookahead tests.
The 15 reference files plus the original regression pass with psclang and
host Clang in C++11 and C++14 at O0 and O2. The full regex reference sweep
passes 128/151 applicable cases in C++14 at O2, up from 113/151. All 15 status
changes are passes. There are 22 existing runtime failures and one compile
failure for ctype_base::blank, with 16 reference exclusions.

The locale follow-up adds ctype_base::blank without changing the mask size or
the locale database layout. Classic and libc-backed narrow and wide facets
classify blanks, and localedef records the class from new input. Existing
databases keep space and tab classification, with additional locale-specific
blanks available when encoded in the database. A probe exercised old-format
tables and the native C.utf8 locale. The class-name reference also checks that
case-insensitive upper and lower include the alphabetic mask. It now passes
with both compilers and both optimization levels in C++11 and C++14.
The full regex sweep passes 129/151 applicable cases in C++14 at O2, with
22 existing runtime failures and no compile failures. The full native original
suite passes 82/82 in C++11 and 83/83 in C++14 at O0 and O2.
[Regex traits specification](https://eel.is/c++draft/re.traits)

### Regex repetition follow-up (2026-11-26)

The native matcher used to fill its saved-state stack on a linear
500,000-character match with a*. Repetitions of literals, dots and character
classes now store one pending continuation per run. Greedy retries shorten
the scanned run. Lazy retries extend it only when the shorter choice fails.
Finite bounds on these atoms use the same representation, so large valid
bounds no longer expand the compiled program.

The execution budget allows linear work as the input grows and charges for
characters inspected inside repetitions and backreferences. Ambiguous
patterns still hit the complexity guard. A repetition count outside the
supported integer range reports error_badbrace instead of error_space.
[Regex error conditions](https://eel.is/c++draft/re.err)

The original regression covers long matches, long failures, greedy and lazy
ordering, finite bounds, and the exponential-pattern guard. A comparison
against the prior implementation found identical match and capture results
across 321,408 short-input checks. The full C++14 O2 regex sweep remains
129/151 with identical per-file statuses. The multi-grammar resource
reference cases still exercise unsupported grammars.

### POSIX regex grammar modes (2026-11-26)

The parser and VM now recognize the basic, extended, awk, grep and egrep
flags. Basic syntax uses escaped groups and intervals, and supports references
to a preceding closed group. Grep modes accept newline alternatives.
Awk accepts octal and control escapes. Bracket expressions support POSIX
character classes and single-character collating elements.
[Grammar option specification](https://eel.is/c++draft/re.synopt)

The POSIX matcher compares successful alternatives at the same start position
to select the longest match. Equal-length results prefer earlier
subexpressions with longer captures. The original test checks the grammar
differences, match selection, captures, and invalid expressions. The
multi-grammar resource tests also run against the new modes.

The native C++14 O2 regex sweep passes 150/151 applicable files, up from
129/151, with 16 exclusions. All 21 newly passing files also pass in native
C++11 at O0 and are in the checkpoint. The native original suite passes
83/83 in C++11 and 84/84 in C++14 at both optimization levels. A separate
comparison of 6,643 short-input ERE searches agreed with glibc on whether
a match exists and on its position and length.

### Regex collation

With `collate`, range endpoints are compiled into sort keys from the regex
traits. The matcher compares each character's key with those endpoints.
`icase` folds characters before the range transform. Equality for literals,
bracket members, and backreferences applies the relevant traits translation.
Single-character equivalence expressions compare `transform_primary` keys.
[Regex grammar and traits comparisons](https://eel.is/c++draft/re.grammar)

Original tests cover narrow and wide collation facets with a reordered
alphabet, case-insensitive and negated ranges, custom traits, invalid keys,
and preservation of the old regex after a failed assignment. A native probe
also matched `ä` in `[a-b]` with `collate` in `de_DE.utf8`.

The native original suite passes 84/84 in C++11 and 85/85 in C++14 at O0
and O2. The native C++14 O2 regex reference sweep remains at 150/151 with
16 exclusions and identical per-file outcomes.

The default traits obtain primary weights from the built-in named collation
facets. The stdcxx database uses its first weight level and glibc keys use the
first level of the libc transform. The classic locale uses byte or wide-code
ordering, and custom facets retain the case-folded transform. The fixture
checks a two-level database, identical primary keys with different secondary
weights, and a derived facet override.
The untouched Czech ISO-8859-2 `transform_primary` reference passed when run
directly with psclang and host Clang in C++11 and C++14 at O0 and O2. The
general runner still excludes tests that require specific installed locales.
[glibc collation transform](https://codebrowser.dev/glibc/glibc/string/strxfrm_l.c.html)

The reference comparison of exact `error_collate` wording remains a
diagnostic difference.

The native original matrix passes 85/85 in C++11 and 86/86 in C++14 at O0
and O2. The regular C++14 O2 regex sweep retains all 150 passes. A direct
run of the 15 locale-gated cases passed seven. The eight failures cover
collating-name lookup and regex match/search cases that include Czech `ch`.

### Named multicharacter collating elements

The traits now recognize sequences registered as collating elements in a
stdcxx locale database or glibc locale. The matcher treats an explicit
`[.name.]` as one bracket member and consumes the entire sequence. When a
scalar or a shorter element also matches, it can retry that length if the
rest of the expression fails. Matching charges comparisons and saved
alternatives against the existing limits. Equivalence keys in the classic
locale preserve case by default and fold case when `icase` is enabled.
[Bracket expression and collating element rules](https://man7.org/linux/man-pages/man7/regex.7.html)

The original test uses a synthetic database to check exact name lookup,
narrow and wide matching, captures, negation, repetition and retrying a
shorter match. All 15 locale-gated references pass when run directly with
the Czech ISO-8859-2 locale installed, including the eight earlier failures.
The regular C++14 O2 regex sweep retains its 150/151 passes with identical
per-file results. The native original suite passes 86/86 in C++11 and 87/87
in C++14 at O0 and O2.

### Multicharacter ranges, equivalence, and syntax follow-up

Bracket ranges accept multicharacter endpoints. With `collate` they compare
full sort keys, while equivalence classes compare primary keys. A bracket
can discover an element such as `ch` in the input even when the pattern
only names single-character endpoints or a single-character equivalent.
The matcher keeps shorter alternatives available and charges candidate
matching against its work limit. It takes the maximum element width from
the stdcxx database or derives a bound from glibc's locale symbol records.
Custom traits have a bounded prefix search because the standard traits
interface has no enumeration API. Discovery with other system libc locale
implementations remains open.
[glibc locale symbol format](https://codebrowser.dev/glibc/glibc/locale/programs/ld-collate.c.html#2467)

The parser rejects out-of-range ECMAScript Unicode escapes and malformed
bracket class names. The original tests cover the synthetic narrow/wide
locale, case folding, ranges without `collate`, reversed endpoints, negation,
and retrying shorter matches. [C++ regex grammar](https://eel.is/c++draft/re.grammar)

The Linux x86-64 C++14 O2 regex reference sweep passed 150/151 applicable
files. The remaining test compares exact error wording. All 15 files with
locale requirements passed when run directly. An additional glibc smoke
test matched Czech `ch` in narrow and wide patterns and exercised a
10,000-character range match in the English UTF-8 locale.

Flat sequences and alternations now compile with balanced trees while
preserving pattern order. This keeps long, shallow patterns within the
compiler's nesting limit. The regression covers a 6,000-character
literal, more than 3,000 alternatives, and first-match and capture order.

Saved match states track only actual repetition guards, along with each
state's captures. Large programs with few guards no longer consume the
saved-state allowance simply because of their instruction count. The
regression matches 1,000 optional atoms in sequence. ECMAScript rejects a
decimal digit immediately following `\0`, both inside and outside a
bracket expression. [ECMA-262, third edition](https://www.ecma-international.org/wp-content/uploads/ECMA-262_3rd_edition_december_1999.pdf)

The matcher indexes random-access ranges directly, so regex iteration and
replacement can advance without copying each remaining suffix. For
bidirectional input it indexes iterator positions. The 4,096-match probe
uses 8,192 input reads, down from 8,394,752.
Basic and grep backreferences require the captured group to participate.
A group that matches an empty string supplies a valid empty backreference.
[POSIX regular expressions](https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/V1_chap09.html)

The parser calls `RegexTraits::value` for interval bounds, backreference
numbers, and octal and hexadecimal escapes. An instrumented traits class
checks the decimal, octal, and hexadecimal calls. [C++11 regex grammar](https://timsong-cpp.github.io/cppwp/n3337/re.grammar)

An optional ECMAScript repetition must advance the input before it
commits its captures. Empty iterations can still satisfy the minimum
count. Skipping a bounded iteration now exits the quantified expression
directly. The regression covers greedy and lazy captures, required empty
iterations, and a failing suffix after 40 available repetitions.
Across 10,416 expression/input pairs, the count of match and capture
differences against Node.js fell from 1,021 to zero.
[ECMAScript RepeatMatcher](https://www.ecma-international.org/wp-content/uploads/ECMA-262_3rd_edition_december_1999.pdf)

The direct locale run now passes 14 of 15 reference files. The libc++ 8
ECMAScript search test expects capture 1 of `(a*)*` on `bc` to start at
zero. With zero repetitions the group is unmatched and its iterators
point to the end of the input.
[C++11 regex_search postconditions](https://timsong-cpp.github.io/cppwp/n3337/re.alg.search)

### Random numerical follow-up

For shapes below one, gamma sampling now recombines its factors in the
logarithmic domain when a large scale can recover a subnormal intermediate.
The deterministic regression uses the same engine draws for scaled samples
in `float`, `double`, and `long double`. The independent higher-moment checks
remain green. The approved fixed-seed reference sweep still has the 16
previously recorded failures.

`generate_canonical` computes the engine's range and the offset from its
minimum in integer arithmetic before converting to the result type. The
regression covers an eight-value engine range near the 64-bit maximum,
where converting engine values first loses the differences between them.

The draw count now uses the engine's actual range. Repeated division of
`2^bits - 1` finds the first sufficient power without constructing that
power. A six-value engine draws twice for five bits and three times for six
bits. [C++11 generate_canonical requirements](https://timsong-cpp.github.io/cppwp/n3337/rand.util.canonical)

Fisher F and Student t retain the gamma proposal and the small-shape
uniform factor. Normal intermediates use the ordinary ratio. When an
intermediate rounds outside the normal range, the ratio is formed with
logarithms. Fisher F subtracts the tail terms before dividing by the
common degree so equal terms can cancel even for subnormal parameters.
The fallback uses the smallest positive normal value for an exact-zero
uniform draw. Deterministic tests check surviving finite results, overflows
and underflows, and draw counts for all three real types.

Weibull sampling combines the scale and exponent in the logarithmic domain
when the unscaled power is subnormal or infinite and the scale can bring
it into range. Deterministic tests cover both directions for each real type
and verify that the fallback uses the original engine draw.
[C++11 Weibull density](https://timsong-cpp.github.io/cppwp/n3337/rand.dist.pois.weibull)

Cauchy sampling evaluates the tails from their distance to the uniform
endpoint, preserving tiny offsets that would round away when centered.
An exact zero draw is retried. Extreme-value sampling uses fused
multiply-add when the scaled quantile risks overflow and the location
can cancel it. Deterministic tests cover both tails for all three real types.

## Getting set up

1. **Build the suite** as usual. The build's stage directory,
   `BUILD/Xcompiler`, has `bin/pathCC` and the staged headers in
   `include/1.0.0/stl`.
2. **Fetch libc++ 8.0.1.** Its tests are the conformance check:
   ```sh
   compiler/stdcxx/tests/cxx11/fetch-libcxx.sh ~/libcxx-8.0.1
   export LIBCXX_SRC=~/libcxx-8.0.1 PATH64_STAGE=BUILD/Xcompiler
   ```
3. **Run tests.** Paths are relative to libc++'s `test/std`:
   ```sh
   compiler/stdcxx/tests/cxx11/lcxx.py -v utilities/tuple
   compiler/stdcxx/tests/cxx11/lcxx.py -std c++14 -O O2 containers/sequences/vector
   ```
   The results are PASS, COMPILE, RUN, TIMEOUT, UNSUPPORTED (excluded by
   libc++'s markers for that `-std`) and XFAIL (libc++ expects a failure
   with clang-3 or clang-4; psclang is Clang 4.0.1).
4. **After editing a header** under `compiler/stdcxx/include`, stage it:
   ```sh
   ninja -C BUILD libstdcxx/stdcxx-headers-stage
   ```
   For a *new* header file, re-run `cmake .` in BUILD first; the header
   list is a glob, evaluated when CMake runs.

## Library bug or compiler bug?

psclang is still young, and a failing test can be either. Run the test
again with `--host`, or compile your own test with
`compiler/stdcxx/tests/cxx11/hostcc.sh`. Both use the host's `clang++`
with the same stdcxx headers and runtime libraries.
* **Right with `--host`, wrong with psclang:** a psclang bug (clang2whirl
  or the back end). Reduce it to a small test without the library, then
  fix it or file it under "psclang bugs" below.
* **Wrong with both:** a library bug.

## Rules

* **The gate.** C++11 code is only under `_RWSTD_CXX11`. It is defined for
  `__cplusplus >= 201103L` and turned off by `_RWSTD_NO_CXX11`.
* **C++98 must not change.** The GCC front end and C++98 builds see
  exactly the headers they did before. Check with the GCC front end's
  C++ probes and a library build (below).
* **Header-only.** The library binary (`libstl`) is built in C++98; don't
  add symbols to it. New code goes in templates and inline functions, in
  `rw/_c11_<name>.h`, included from the standard header.
* **Names.**
  * Internal names go in `std::__rw_c11` (helpers) or `std::__rw_tt`
    (traits).
  * Identifiers are reserved names: `_Tp`, `__x`.
  * Use `_RWSTD_CONSTEXPR14` for `constexpr` that C++11 does not allow
    (C++11 makes `constexpr` member functions `const`).
* **psclang builtins.**
  * psclang lowers GNU `__atomic_*` and C11 `__c11_atomic_*` builtins on
    x86. Keep the existing `__sync_*` library path for other targets.
  * `__builtin_add_overflow` and the other checked-arithmetic builtins
    are not implemented either.
* **libc++ 8 is the reference.** It is NCSA/MIT licensed; see
  `compiler/stdcxx/LICENSE-libcxx.txt`. Following its design is fine.
  Files that do say so in their header comment. Don't take code from
  libc++ 9 or later (relicensed to Apache-2.0 with the LLVM exception).
* **Before committing,** run the affected libc++ directories at `-O0` and
  `-O2`. If you touched a header that C++98 code uses (`rw/_defs.h`,
  `_pair.h`, `_algobase.h`, the containers), also run the GCC front
  end's C++ probes and rebuild `libstl`. Update the numbers here and in
  `doc/stdcxx-cxx11.md`.

## Phase 1 status (library)

Measured with C++11 at `-O0`; "host" means with `--host`.
The affected tuple, functional, smart-pointer and allocator directories pass
286/287 tests in C++11 and 297/298 in C++14 at both `-O0` and `-O2`.
The compiler lifetime and virtual-inheritance regressions pass at both levels.
The remaining failure is the libc++ tuple extension `PR31384` below.
Host Clang passes 286/287 C++11 tests.
The shared and static C++98 library rebuilds pass, as do all 11 C++98/C++03
language probes at both optimization levels.

Expanded validation includes traits, utility, pointer traits, array and both
compiler regressions. On x86-64 it passes 488/489 tests in C++11 and 503/504
in C++14 at each optimization level, with one expected Clang-4 failure
excluded from each denominator. `PR31384` is the sole remaining run failure.

### `<type_traits>` — 123/123 (+1 XFAIL)
- [x] (Codex) **`result_of` with a `reference_wrapper` object.** For example,
  `result_of<int (S::*(reference_wrapper<S>))()>`: INVOKE on a
  `reference_wrapper` (LWG 2219; libc++ does this in every mode).
  Tests: `meta.trans.other/result_of.pass.cpp`, `result_of11.pass.cpp`.
- [x] (Codex) **`is_swappable_include_order.pass.cpp`.** Swap detection
  and algorithms handle nested arrays when `<algorithm>` comes first.

- [x] (Codex) **C++14 category traits and qualified function decay.**
  `is_null_pointer` handles cv qualification, and `decay` avoids forming
  pointers to cv-qualified function types. Traits pass 125/125 in C++14,
  alongside the expected Clang-4 failure.

### `<utility>` — 41/41
- [x] (Codex) **`get` on `const pair&&`.** Test:
  `pairs/pair.astuple/get_const_rv.pass.cpp`.
- [x] (Codex) **C++14 `exchange` with an empty braced value.** String default
  construction accepts copy-list initialization through a header definition
  available alongside the C++98 extern instantiation. Utility passes 43/43
  in C++14.

### `<tuple>` — 54/55
- [x] (Codex) **`get` on `const tuple&&`.** Test: `tuple.elem/get_const_rv`.
- [x] (Codex) **SFINAE-friendly `tuple_size` for cv-qualified types.**
  Tests:
  `tuple_size_incomplete`, `tuple_size_value_sfinae`.
- [x] (Codex) **`tuple_cat` of `std::array` arguments.**
  Test: `tuple.creation/tuple_cat`.
- [x] (Codex) **`std::allocator<void>` from `<tuple>`.** The existing
  specialization is visible to allocator-extended tuple constructors.
  Test: `tuple.cnstr/alloc_UTypes`.
- [x] (Codex) **Constructor constraints.** Copy, move, forwarding and
  allocator-extended constructors reject incompatible arguments through SFINAE.
  `move`, `PR23256_constrain_UTypes_ctor` and
  `PR22806_constrain_tuple_like_ctor` pass.
- [x] (Codex) **Constant-expression assignment to `ignore`.** The C++14
  `tuple.general/ignore` test passes.
- [x] (Codex) **`PR31384.pass.cpp` reviewed.** This test exercises a libc++
  tuple-like constructor extension. Its derived-tuple conversion-operator
  preference differs here with both psclang and host Clang. The system C++
  library also fails at the same assertion. Its result remains visible in
  the test counts.

### `<functional>` — 88/88
- [x] (Codex) **Bitwise functors.** Added typed `bit_and`, `bit_or`, and
  `bit_xor` in all modes, plus C++14 `bit_not` and the transparent forms.
- [x] (Codex) **Legacy callable typedefs.** `function` exposes its
  argument typedefs for unary and binary signatures. `reference_wrapper`
  exposes the weak result and argument types of the wrapped callable. Tests:
  `func.wrap.func/types`, `refwrap/weak_result`.
- [x] (Codex) **Hash support.** `<string>` supplies `hash<string>` and
  `hash<wstring>`. Signed and unsigned `__int128` hashing completes
  `unord.hash/enabled_hashes`, including its existing `hash<bool>` check.
- [x] (Codex) **`<functional>` includes `<memory>` and `<cstdint>`.**
  The inherited-constructor parameter forwarding fix also makes
  `derive_from.pass.cpp` pass.
- [x] (Codex) **`F_incomplete.pass.cpp`.** Copy and move operations avoid
  evaluating the callable constraint against the wrapper itself.
- [x] (Codex) **Reentrant target destruction.** Move and swap clear the
  wrapper's state before destroying the inline target. The host test
  `move_reentrant.pass.cpp` passes with this change. See the psclang
  failure below.
- [x] (Codex) **Math and integer dependencies.** Classification declarations
  precede their template uses. Mixed arithmetic `pow` supports nested binds.
  `bind/copy`, `bind/nested`, `unord.hash/floating` and `unord.hash/integral` pass.
- [x] (Codex) **C++14 transparent functors.** Arithmetic, comparison,
  logical and bitwise functors support `<void>` and the default `<>`
  forms. The typed operators also support constant evaluation in C++14.

### `<memory>` — util.smartptr 84/84 (host 84), smartptr 39/39 (host 39)
- [x] (Codex) **Fancy pointers.** The control blocks have to work with
  allocators whose `pointer` is a class (`min_pointer`): convert with
  `pointer_traits`, keep raw pointers. Tests: `shared_ptr` constructors
  with an allocator, `allocate_shared*`.
- [x] (Codex) **`enable_shared_from_this` as a private base** must be ignored, not
  rejected. Test: `util.smartptr.enab`.
- [x] (Codex) **`owner_less` typedefs:** `first_argument_type` and the rest.
- [x] (Codex) **`unique_ptr` deleters must not be copied.**
  * `__ptr_del` should forward its deleter.
  * Non-copyable deleters must work.
  * The constructor constraints need fixing (`pointer_deleter`).
  * `noexcept` and the converting assignment in `move_convert*`.
- [x] (Codex) **`shared_ptr(unique_ptr&&)`.** Failed control-block allocation
  preserves the unique owner and its deleter.
- [x] (Codex) **`enabled_hash` checks.** The missing specializations were
  signed and unsigned `__int128`. `hash<bool>` already existed.
- [x] (Codex) **`shared_ptr` atomics** (`atomic_load`, `atomic_store`,
  `atomic_exchange`, `atomic_compare_exchange_*`): 12 tests. Use a
  spin-lock pool with `__sync`.
- [x] (Codex) **`allocator_traits::allocate` with a hint** on an incomplete
  `value_type` (`allocate_hint.pass.cpp`).

### `<array>` — 27/27
- [x] (Codex) **`array<T, 0>`.** Its storage matches the size and alignment of
  `T[1]` without constructing an element. Const elements disable assignment
  and zero-length swap is `noexcept`. Tests: `implicit_copy`,
  `size_and_alignment`, `array.swap/swap`.
- [x] (Codex) **`std::addressof` and `std::uintptr_t` from `<array>`.**
  Tests: `contiguous.pass.cpp`, `array.data/data*.pass.cpp`.
- [x] (Codex) **`get` on `const array&&`.**

## psclang bugs found by the tests (compiler)

These fail with psclang and pass with `--host`. Reduce each one to a small
test without the library before fixing it in clang2whirl.
- [x] **Scalar static constexpr member read through an object.**
  psclang previously emitted a load from an undefined weak symbol when a
  templated member was read through an object. The value conversion now
  folds integral and floating-point static constants, as well as ordinary
  pointers to objects, functions, and string literals. Object expressions
  still run for their side effects, including when naming an enumerator.
  Address-taking still uses the member's definition. The regression covers
  conditional evaluation, volatile static storage, and 128-bit values.
  `compiler-static-constexpr-member.pass.cpp`.
- [x] **Copying an empty class with an empty base.** The trivial copy (or
  value-initialization) stored one byte at the shared address, overwriting
  a subobject there (a stateful allocator next to `std::less` in `std::set`).
  `compiler-empty-base-copy.pass.cpp`.
- [x] **Volatile dropped (psclang).** `ConvertType` discarded cv-qualifiers,
  so volatile loads and stores had no volatile TY: at -O2 a spin loop on a
  volatile flag loaded it once. Volatile is now kept as the TY_IDX bit, as
  in the legacy front end. `compiler-volatile-access.pass.cpp`.
- [x] **`__sync_synchronize` (psclang)** asserted as unsupported; it now
  lowers to `INTRN_SYNCHRONIZE` between compiler barriers, as wgen does.
- [x] **Dynamic `typeid` on a polymorphic reference.** psclang loads RTTI
  through the vtable for polymorphic glvalues, including reference returns
  and xvalues. A pointer dereference evaluates once and throws `bad_typeid`
  for null. Nonpolymorphic operands stay unevaluated. The regression covers
  a secondary base and passes with psclang and host Clang in C++11 and C++14
  at O0 and O2. See `compiler-polymorphic-typeid.pass.cpp`.
- [x] **1- and 2-byte `__sync` builtins on x86.** The backend uses the atomic
  object's pointer type to choose the memory access width even when operands
  are promoted or the result is discarded. Compare-and-swap is classified
  as a memory read-modify-write, so the scheduler observes its dependencies.
  The legacy frontend emits compiler barriers, preserving the order of
  unrelated memory accesses across the atomic operation at O2.
  `compiler-narrow-sync.pass.cpp` covers arithmetic, bitwise operations,
  compare-and-swap, lock operations, and adjacent sentinels. Both frontends
  pass at O0 and O2 on Linux x86-64. A contention probe passed in both
  modes, and object inspection confirmed narrow instructions in 32-bit and
  64-bit compilation. The native original suite passes 87/87 in C++11 and
  88/88 in C++14 at O0 and O2. The atomics reference sweep passed 51/51 in
  each of those configurations.
- [x] **Unconstructed temporaries destroyed on unwind.** Cleanup lists are
  built after the whole full-expression, so every temporary was in every
  call's list, including the call that constructs it: `f = make ()` whose
  `make` throws destroyed the never-built result (a moved-from `promise`'s
  `get_future`). A temporary whose constructing call is known (its first
  argument is the temporary's address) now stays out of the lists until the
  EH-region walk has passed that call. `compiler-unconstructed-temporary.pass.cpp`.
- [x] **Aggregate member from a constructor call.** `S s = { W (x) };` (an
  elided move of a materialized temporary) asserted "Bad return type in
  WN_CreateIstore": the member was built in place, then stored over with
  its own address. `compiler-aggregate-elided-member.pass.cpp`.
- [x] **`return f (...);` in a void function** skipped every cleanup: neither
  the call's argument temporaries nor the function's locals were destroyed
  (C++98 code too). `std::thread` invokes through such a return, so a
  `packaged_task` passed by value never broke its promise.
  `compiler-void-return-cleanup.pass.cpp`.
- [x] **Class prvalue from a comma expression.** `return T (), check (b), T ();`
  copied the result bitwise, destroyed it twice (double free) and never
  destroyed the discarded `T ()`. The comma's right operand now goes to the
  destination, and a return keeps only the temporary its result was copied
  from (it kept the last temporary of the return type, whichever it was).
- [x] **Temporaries leaked when a call in a store or a return throws.**
  `int v = use (T (), check (b));` had no landing pad for `T ()` (only a
  statement that is itself a call listed the temporaries), and a return
  destroyed its temporaries before the EH-region walk, which then saw none.
  Calls anywhere in a statement now list them, and a return makes its regions
  before its cleanup. `compiler-comma-temporaries.pass.cpp`.
- [x] **Static linking of user replacement allocation operators.** ELF
  fallback definitions in `libstl` are weak. A program can replace an
  operator even when a separate allocator reference pulls in the archive
  member. The scalar and array nothrow defaults call the corresponding
  throwing overload and return null if it throws. The dedicated
  `new-array-replacement.pass.cpp` test exercises both paths with psclang
  and host Clang.
  The Linux x86-64 C++14 allocation reference sweep passes 22/22
  applicable tests at both O0 and O2 with sized deallocation enabled.
  [C++ allocation and deallocation requirements](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2013/n3690.pdf)
- [ ] **External host-Clang array-bound lowering.** Host Clang 21.1.8
  passes `SIZE_MAX` to a class-specific allocator for a negative runtime
  bound at O0 and O2. The reproducer observes `bad_alloc` with the system
  C++ runtime. psclang rejects the same bound before calling the allocator
  and throws `bad_array_new_length`. The remaining host discrepancy is
  in the separately installed compiler.
- [x] **C++14 sized-delete selection.** Path64 forwards
  `-fsized-deallocation` and `-fno-sized-deallocation` to psclang's
  preprocessor and frontend. Sized global delete is opt-in. The compiler
  passes the target's size type for scalar delete, delete through a virtual
  destructor, and array delete. Array cookies preserve element alignment
  and count innermost elements for multidimensional arrays.
  `compiler-sized-delete.pass.cpp` checks the size, allocation pointer,
  and reverse destruction order. Mixed psclang/host-Clang array allocation
  and deletion passed in both directions on Linux x86-64. An i386
  freestanding probe compiled and linked at O0 and O2. The test sandbox
  rejected its 32-bit exit syscall, so i386 runtime validation remains open.
- [x] **Call result read across a branchy conversion (back end).** At -O2,
  a call's result register could be read after a float-to-unsigned-64
  conversion that CG expands with branches; localization only followed
  unique predecessors back to the call and asserted. It now accepts a merge
  block all of whose predecessors reach the same call (`be/cg/localize.cxx`).
  Seen in an unordered container's rehash; `compiler-call-result-branch.pass.cpp`.
- [x] (Codex) **`std::function` from lambdas and functors.** Placement-new
  destinations preserve the allocation pointer type, including member pointers.
- [x] (Codex) **`std::function` small-buffer assignment.** Conditional
  statement temporaries are destroyed inside the branch that constructs them.
  `move_reentrant.pass.cpp` passes with psclang at both optimization levels.
- [x] (Codex) **Throwing in a `shared_ptr` constructor.** Each constructor
  captures its live argument temporaries in an unwind region before adding
  its destination to the cleanup stack. The four `*_throw.pass.cpp` cases pass.
- [x] (Codex) **`dynamic_pointer_cast.pass.cpp`.** Class-valued conditional
  expressions construct into one shared destination. Inactive alternatives
  no longer leave uninitialized objects on the destructor stack.
- [x] (Codex) **`util.smartptr.shared.io/io.pass.cpp`.** Base constructors and
  destructors receive ABI VTT arguments. Construction vtables, virtual-base
  casts and hidden nontrivial return values interoperate with the runtime.
  Exact stream output and mixed GCC/psclang object files are also checked.
- [x] (Codex) **`unique.ptr.ctor/move.pass.cpp`.** Guarded local statics
  register their object address with `__cxa_atexit`, and register destruction
  before publishing completed initialization.
- [x] (Codex) **Static-storage `initializer_list`.** Namespace-scope lists
  receive runtime initialization for their backing array and extent.
  `compiler-lifetime.pass.cpp` covers this alongside object lifetime fixes.
- [x] (Codex) **`vector<bool>` iterator operations.** Base casts now return
  an address with the target type. Const forward and reverse iterator
  operations pass in C++11, and the C++98 iterator probe also passes.
- [x] (Codex) **Template statics across translation units.** Static member
  definitions instantiate through Sema. Inline-function local statics and
  their guards coalesce across object files, including the shared-pointer
  atomic lock pool. Inline function definitions use weak external linkage.
  A four-thread probe also covers cross-file stores and reentrant deleters.


## Phase 2: containers

- [x] (Codex) **Normal `vector<T>` C++11 members.** Allocator-aware copy/move
  construction and assignment, initializer lists, emplacement, rvalue insertion,
  `const_iterator` modifiers, default insertion, `data`, `shrink_to_fit`, and
  required `noexcept` declarations use the existing storage representation.
  Element construction uses `allocator_traits`, including fancy pointers and
  move-only elements. C++98 retains its original implementation.
  The unmodified reference suite passes 51/54 runnable tests; three tests assume
  class iterators (unqualified `distance`/`next`, and `--v.end()`) and fail to
  compile with stdcxx's permitted raw-pointer iterators. Temporary copies using
  `std::distance`, `std::next` and `std::prev(v.end())` check these cases.
  The adapted cases and original regressions pass in C++11/C++14 at `-O0`
  and `-O2`. Three later-standard tests are unsupported in these modes.
  Original `vector-exceptions.pass.cpp` checks rollback, object counts and
  aliased emplacement. The vector work also fixes psclang's unbraced-loop
  temporary destruction, empty-object pointer strides and EH traversal of
  branches with a nonthrowing constructor before a throwing call.

- [x] (Codex) **`vector<bool>` C++11 members.** Allocator-traits rebinding,
  fancy-pointer allocation, allocator propagation, moves, initializer lists,
  emplacement, `const_iterator` modifiers, `shrink_to_fit`, proxy swaps and
  `hash<vector<bool, A>>` retain packed word storage. Required nonthrowing
  operations have `noexcept` declarations. The reference suite passes 42/42
  tests in C++11 and 44/44 in C++14; two C++14 tests are unsupported in C++11.
  Mutable/const iterators also support subtraction in either order.
  Original `vector-bool.pass.cpp` checks single-pass input ranges, allocation
  rollback, proxy/bool swaps and hash equality after storage padding changes.
  Compiler fixes materialize returned records for member calls and copy base
  subobject values when a prvalue supplies an inherited member operator.

- [x] (Codex) **`deque` C++11 members.** Allocator-aware construction and
  propagation, moves, initializer lists, emplacement at both ends and in the
  middle, `const_iterator` modifiers, default insertion, range access and
  `shrink_to_fit` retain the existing segmented representation. Internal raw
  block/map pointers use an allocator-traits bridge for fancy allocators.
  Growth guards release both allocations on failure; shrinking compacts the
  pointer map without relocating elements. All 61 runnable reference tests
  pass in C++11/C++14; three later-standard tests are unsupported.
  `deque-exceptions.pass.cpp` checks allocation and construction rollback,
  aliased emplacement, reference stability and unequal-allocator moves.

The deque checks also fix nontrivial class returns: psclang constructs results
in the caller's ABI return area rather than copying a completed object.
Direct, indirect, virtual and member-pointer calls and adjusting thunks are
covered by `compiler-return-object.pass.cpp` and mixed host/psclang probes.
On x86, optimized C++ with exceptions retains frame pointers by default:
frameless helpers lack stack-adjustment CFI and could otherwise skip cleanup
frames. Cleanup sharing also preserves destruction order when landing-pad
sequences differ. `compiler-unwind.pass.cpp` and deque rollback checks cover
these paths.
C++14 sized deletion is declared in `<new>` and implemented in libcxxrt, with
`sized-delete.pass.cpp` checking replacement of unsized deallocators.

- [x] (Codex) **`list` C++11 interfaces:**
  * [x] (Codex) Rvalue insertion and allocator-aware emplacement, including
    immobile values, allocator construction hooks and failed-node reuse.
  * [x] (Codex) Move construction and assignment, allocator-extended copy/move
    constructors, copy-assignment propagation and allocator selection on copy.
    Equal allocators transfer node/buffer ownership; unequal nonpropagating
    moves construct values in destination-owned storage. Propagating swaps
    exchange allocator owners together with their buffers. Minimal and fancy
    pointer allocators no longer need the legacy reference/pointer typedefs.
  * [x] (Codex) Initializer-list construction, assignment and insertion;
    default insertion without copying; const-iterator insertion/erasure and
    iterator-returning range/count insertion. Range-insertion rollback destroys
    only newly constructed values. Assignment builds replacement storage before
    modifying the destination, preserving aliased fill values on exceptions.
  * [x] (Codex) An embedded link-only sentinel makes default/allocator
    construction, moves and splice allocation-free (subject to allocator
    construction). Empty and moved-from lists keep a valid end node, without
    default-constructing an element or resetting allocator subobjects.
  * [x] (Codex) Value-initialized iterators, bounded buffer requests, capacity
    queries/swap exception specifications, and `remove(c.front())` lifetime.
  * [x] (Codex) Buffered splice/merge now relink existing nodes, including
    immobile values and rvalue/const-iterator overloads. Whole-list and single
    splice are constant-time; self-range splice avoids traversal, while a range
    between distinct lists counts its elements for the cached sizes. Merge is
    stable, meets the comparison bound and keeps both lists valid if comparison
    throws. Sort/reverse use the same relinking path without moving values.
    Each reserved node (live or cached) and the originating pool chain hold
    references to shared pool storage. Atomic pool counts keep nodes alive after
    source destruction and permit distinct lists to release pools concurrently.
    The allocator performing final release must compare equal to the allocating
    allocator, as required for splice/merge. No allocator is stored per node.
    **C++11 list/node ABI changed:** rebuild C++11/14 clients; do not exchange
    these lists with the legacy C++98 representation. C++98 storage is retained.

The default pooled list passes **54/60** applicable reference tests with both
compilers in C++14 at `-O2` (three later-standard exclusions). Three remaining
RUN failures (`list.cons/input_iterator`, `size_type`, `size_value_alloc`)
assume a shared allocation budget sized for individual nodes; stdcxx also
allocates buffer descriptors and pooled nodes. Three insertion RUN failures
(`list.modifiers/insert_iter_iter_iter`, `insert_iter_size_value`,
`insert_iter_value`) assume insertion must call `operator new`, even when a
pool has unused nodes. With `_RWSTD_NO_LIST_NODE_BUFFER`, the same unmodified
reference sources pass **60/60** with both compilers at C++14 `-O2`. These
results describe distinct storage modes; the six default-mode failures remain
recorded. Original ownership, propagation, rollback, moved-from reuse, transfer identity,
source/destination destruction order, immobile stable merges/sorts, comparator
exceptions and length-error checks pass with both compilers across C++11/14
at `-O0`/`-O2`. Four mixed compiler C++11-provider/C++14-consumer checks pass
at both optimization levels. Concurrent destruction tests split pools among
four lists and destroy the original pool owner before releasing them.

The other containers below still need their C++11 extensions.

Add the C++11 members to stdcxx's own containers, under `_RWSTD_CXX11`:
- move constructor and move assignment (allocator propagation through
  `allocator_traits`);
- `initializer_list` constructor, assignment and `insert`;
- `emplace`, `emplace_back` and `emplace_front`, `emplace_hint`;
- `insert` and `push_*` from rvalues;
- `cbegin`/`cend`/`crbegin`/`crend` (done for `vector`,
  `vector<bool>`, `deque`, and `list`);
- `shrink_to_fit`, `data()` for `vector`;
- `erase` and `insert` taking `const_iterator`;
- `noexcept` where the standard says;
- allocator-extended copy and move constructors.

Construct elements with `allocator_traits<A>::construct`, so that
`emplace` works with any allocator.

| Container | Header | libc++ tests |
|---|---|---|
| vector | `vector`, `vector.ipp` | `containers/sequences/vector` (57) |
| vector\<bool\> | `vector` | `containers/sequences/vector.bool` (44) |
| deque | `deque`, `deque.ipp` | `containers/sequences/deque` (64) |
| list | `list`, `list.ipp` | `containers/sequences/list` (63) |
| map, multimap, set, multiset | `map`, `set`, `rw/_c11_tree.h` | `containers/associative` (246): done, 220/220 in C++14, 202/202 + 10 C++11 XFAIL in C++11 |
| stack, queue, priority_queue | `stack`, `queue`, `rw/_c11_adaptors.h` | `containers/container.adaptors` (99): done, 96/96 |
| basic_string | `string`, `string.ipp` | `strings/basic.string` (217) |

`basic_string` is reference-counted (copy-on-write) in stdcxx. C++11
does not allow that (`data()` and `operator[]` must not reallocate,
iterators stay valid). Decide whether to keep copy-on-write for C++98 and
use a non-shared representation in C++11. A separate representation
changes the layout, so C++98 and C++11 code can't share string objects
across a library boundary. Write the decision here before starting.

## Phase 3: the rest of the existing headers

The iterator/algorithm/numeric checkpoint includes eight original library
and compiler regressions: 288/319 pass in C++11 and 289/320 in C++14 with both
psclang and host Clang at `-O0` and `-O2`. This batch has no runtime failures;
the 31 compile failures are classified below. Reference markers exclude 25
C++11 and 24 C++14 tests.

- [x] (Codex) **`<limits>`:** original C++11 implementation with `lowest()`,
  `max_digits10`, constexpr/noexcept observers, Unicode character types,
  cv-qualified forwarding and header-defined ODR storage. The subnormal
  extraction regression now uses public `max_digits10`. C++98 retains its
  legacy implementation. See the numeric-limits checkpoint below.
- [x] **x86-64 psclang `__int128` runtime support.** Signed and unsigned
  values keep both 64-bit words in WHIRL, including constants and aggregate
  initializers. The representation follows the SysV argument and return ABI,
  including stack and variadic alignment. Arithmetic uses paired integer
  operations and the bundled compiler-rt helpers, which the host C compiler
  builds for mode TI. The numeric-limits min, max and lowest regressions now
  pass and are included in the reference checkpoint.
- [x] **x86-64 psclang `__int128` bit-fields.** Signed and unsigned fields
  support initialization, loads, assignments and updates. Accesses use the
  bytes occupied by the field and preserve neighboring fields, including
  fields packed across both 64-bit halves. The regression covers static and
  automatic C initialization, C++ constructors and chained assignments, and
  packed objects at a protected page boundary. Mixed Path64 and Clang calls
  verified aggregate arguments and returns at O0 and O2.
- [x] **C++ updates through conditional wide bit-field lvalues.** psclang
  saves the selected address and the conditions used to select it. Reads,
  assignments, compound assignments and pre/post updates use the selected
  field's width, signedness and bit offset. The regression covers nested
  and chained expressions, comma operands, a full-width scalar alternative,
  branch-local temporary cleanup, and single evaluation of the condition,
  selected address and right operand. A separate C++14 probe checked unwinding
  when either the condition or a selected operand throws.

- [x] (Codex) **`<iterator>`:**
  * [x] (Codex) `begin`, `end` and C++14 const and reverse range access
    (`iterator.range/begin-end.pass.cpp`);
  * [x] (Codex) `next`, `prev`;
  * [x] (Codex) `move_iterator`, `make_move_iterator` (29 reference tests);
  * [x] (Codex) C++14 `make_reverse_iterator`, mixed reverse-iterator
    comparisons, value initialization, SFINAE-safe iterator traits and
    cv-correct pointer traits;
  * [x] (Codex) Move insertion through all three output adapters, constexpr
    input-stream iterator default constructors, stream-buffer iterator
    reference typedefs. List now supports the move-only front-insertion
    reference, including passing an empty list by value without element copies.
  * [x] (Codex) psclang short-circuit operand materialization and conditional
    temporary cleanup: stream-buffer iterator runtime tests now pass.
    `compiler-short-circuit.pass.cpp` covers skipped calls, nested operands,
    full-expression lifetime, constructor failures and unwind cleanup.
  * `iterators` (161 tests): 157/157 applicable in C++11 and 158/158 in
    C++14. The two new original list/empty-base regressions pass alongside
    these references with both compilers at `-O0` and `-O2`.
- [x] (Codex) **`<algorithm>`:**
  * [x] (Codex) `all_of`, `any_of`, `none_of`, `find_if_not`;
  * [x] (Codex) `move`, `move_backward` (including the deque-specific cases);
  * [x] (Codex) `copy_if`, `copy_n`, C++11 `generate_n` return value;
  * [x] (Codex) `is_partitioned`, `partition_copy`, `partition_point`,
    `is_sorted`, `is_sorted_until`, `is_heap`, `is_heap_until`;
  * [x] (Codex) `minmax`, `minmax_element`, the `initializer_list` forms of
    `min`/`max`, `is_permutation` (including the C++14 bounded overloads);
  * [x] (Codex) Move-only `remove`, `remove_if`, `unique`, and `rotate`;
    C++11 `rotate` return value; overloaded-comma protection in transforms,
    replacement copies, range swaps, lexical comparisons and permutations.
  * [x] (Codex) `shuffle`, with unbiased Fisher-Yates sampling across narrow
    and full-width URBG ranges; lvalue and temporary generators are accepted.
  * [x] (Codex) C++14 `equal`/`mismatch` with four iterators;
  * [x] (Codex) Move-only `sort`, heap operations and `partial_sort`;
    pivot partitioning avoids copying or comparing moved-from values.
    Heap temporaries hold iterator values, not packed-bit proxy aliases;
    proxy `iter_swap` finds ADL swaps or saves a value for its fallback.
  * [x] (Codex) Move-only `stable_partition`, with owned temporary storage,
    partial-buffer recursion, allocation-failure fallback and exception cleanup.
    Original regressions exercise throwing moves/predicates, bounded buffers,
    stable order, identity preservation, comparison bounds and packed bits.
  * [x] (Codex) Move-only `nth_element`, with an in-range pivot and three-way
    partitioning to discard equal keys together. Original tests cover every
    selection position, duplicate-heavy inputs, descending comparisons,
    packed-bit proxies, identity preservation and comparison exceptions.
  * [x] (Codex) Move-only `stable_sort`, with owned, partially constructed
    temporary storage shared with `stable_partition`. Buffered merges preserve
    left-run ties; undersized/failed allocations use rotation-based merging.
    Original tests cover stable identity ordering, both comparator directions,
    packed-bit proxies, comparison bounds and throwing moves/comparisons.
  * [x] (Codex) C++14 constexpr min_element and max_element. Move-aware
    inplace_merge buffers the smaller run, preserves tie order and falls
    back to rotation when storage is insufficient. Shuffle leaves
    already-selected positions in place.
  * `algorithms` (150 tests): **143/143** applicable references pass with
    psclang in C++14 at O2. Five are unsupported and two C++17 clamp files
    remain expected failures.
- [x] (Codex) **`<numeric>`:** `iota`; move assignment in
  `adjacent_difference` and safe iterator increments in `inner_product`.
  `numerics/numeric.ops`: 9/9 applicable tests; 16 later-standard tests
  excluded in C++11/14.
- [x] (Codex) **`<string>` Phase 3 additions:**
  * [x] (Codex) `to_string`, `to_wstring`, `stoi`/`stol`/`stoul`/`stoll`/
    `stoull`/`stof`/`stod`/`stold`, for narrow and wide strings.
    Parsing preserves errno, checks both libc and narrower `int` ranges,
    and updates the consumed position only on success. Formatting grows
    storage for large fixed-point results. Ten reference tests plus the
    original boundary/formatting regression pass 11/11 with both compilers
    in C++11/14 at `-O0` and `-O2`.
    The same work adds the C++11 stdio formatting/scanning names and stdlib
    numeric-conversion, long-long division and `_Exit` names in `std`.
    Both reference header checks pass with both compilers across that matrix;
  * `hash<string>` and `hash<wstring>` are implemented.
  * [x] (Codex) `u16string`/`u32string`, their hashes, dedicated
    `char_traits<char16_t>`/`char_traits<char32_t>` and stream-position aliases.
    Code-unit integer types match `<cstdint>`; bounded searches never inspect
    the next element. Narrow/wide scalar trait operations are constexpr in
    C++11/14. `strings/char.traits`: 64/64 applicable reference tests pass;
    15 C++20 char8_t tests are excluded. With conversion tests and the original
    Unicode regression, 75/75 pass with both compilers in C++11/14 at `-O0`/`-O2`.
    Original checks include guard-page search bounds, overlapping moves,
    surrogate/code-point storage, mutation/copies, modifiers, hashes and constants.
    C++11 `front()`/`back()` are also implemented, including COW detachment.
    Phase 2 basic_string move/emplacement modernization remains separate.
- [x] (Codex) **C library headers (Linux x86-64):**
  * `<cmath>`: C++11 C99 functions, float/long-double and integral/mixed
    overloads, suffixed functions, boolean classification/comparison predicates
    and ADL-safe arithmetic constraints. Classification handles signed zero,
    subnormals and long double; unordered comparisons avoid ordered NaN tests.
  * `<cstdint>`: existing native-libc imports verified, including type identity,
    integer limits and constant macros; no replacement implementation needed.
  * `<cinttypes>`, `<cfenv>`, `<cuchar>`, `<ctgmath>`, `<cstdbool>` wrappers.
    Unicode conversion delegates to libc and its locale/state handling.
  * Eight libc++ reference tests and two original regressions pass 10/10
    with psclang and host Clang in C++11/14 at `-O0`/`-O2`. The originals
    exercise stable sorting and C-header integration, floating-point flags,
    rounding modes, signed zero, NaNs, integer formatting/parsing, and UTF-16/32.
    All 200 shared/static C++98 library objects rebuild; a legacy stable-sort/
    math probe passes with GCC, psclang and host Clang at both levels.
    IRIX C++ library integration remains open: its sysroot lacks `<uchar.h>`
    and several native fenv functions return `void` rather than C99's `int`.
- [x] (Codex) **`<exception>`:** `exception_ptr`, `current_exception`,
  `rethrow_exception`, `make_exception_ptr`, `nested_exception`,
  `throw_with_nested`, `rethrow_if_nested`; exposes the runtime's existing
  `get_terminate`/`get_unexpected` APIs. Exception handles own libcxxrt primary
  references and rethrow through dependent exceptions; the runtime's rethrow
  helper now derives the primary header from the object pointer correctly.
  Ten propagation/nested reference tests plus two original regressions pass
  12/12 with psclang and host Clang in C++11/14 at `-O0` and `-O2`.
  Original checks cover lifetime/catch cleanup, cross-thread rethrows, nested
  runtime_error propagation, throwing copies and required termination cases.
  The full exception reference tree has 18/19 selected passes; its unmarked
  `uncaught_exceptions` test requests C++17 and remains outside this item.
  All original regressions pass: 27 applicable in C++11 and 28 in C++14 at
  both optimization levels. C++98 cleanup probes pass with both compilers;
  all eleven C++98/03 language probes remain green. Linux shared/static
  runtimes and all 200 C++98 library objects rebuild; libcxxrt also cross-builds
  shared/static for IRIX n32. No IRIX C++11 execution is claimed.
- [x] (Codex) **`<new>`:** `get_new_handler` and `bad_array_new_length`.
  The six allocation-error reference tests and original handler concurrency/
  callback checks pass with psclang and host Clang in C++11/C++14 at `-O0`/`-O2`.
  Shared/static libcxxrt builds on Linux x86-64 and cross-builds for IRIX n32.
  Invalid-bound `new[]` exception selection is also implemented; see below.
- [x] (Codex) **`<ios>`, `<istream>`, `<ostream>`:**
  * [x] (Codex) constrained rvalue insertion/extraction, preserving derived types;
  * [x] (Codex) protected stream-base moves/swaps, stream-buffer copy/swap,
    and string/file buffer and stream moves, assignments and nonmember swaps.
    Stream state moves once across the shared virtual base; buffer pointers
    stay attached to each owning stream. Buffered positions, callback storage,
    user data, external buffers, old-file closure and moved-from reuse have
    original narrow/wide coverage with both compilers in C++11/14 at `-O0`/`-O2`.
    The C++98 shared/static libraries are rebuilt; C++11 callers instantiate the
    affected templates so new members do not require C++11 library binaries.
    String-buffer output now starts at the beginning unless `ate`/`app` is set;
    a separate original regression passes in C++98 and C++14 with both compilers.
  * [x] (Codex) Stream compatibility follow-ups: public flags omit cached
    radix/stdio bits; internal numeric facets use the complete flags. Ordinary
    streams start with exactly `skipws|dec`; locking is enabled unless the
    caller explicitly selects the existing `nolock`/`nolockbuf` extensions.
    Numeric bases, automatic detection, nonstandard radix 3 and stdio
    synchronization remain covered. String buffers retain the input string's
    allocator, use it for every allocation and returned string, and preserve
    allocator ownership across moves/swaps. Unequal nonpropagating allocators
    copy into destination storage. Failed growth retains the previous contents.
    Empty storage for std::allocator preserves the measured default char/wchar
    buffer/stream sizes (128/256 bytes on Linux x86-64).
    The expanded base/string/formatting checkpoint passes 71/71 with both
    compilers at C++14 `-O2` (eight locale exclusions). Original allocator/flag
    tests pass in C++11/14 at `-O0`/`-O2`; flag tests also run in C++98.
    The file-buffer reference support dependency is now supplied by `<codecvt>`.
  * [x] (Codex) Numeric-facet follow-ups: avoid overloaded iterator comma,
    normalize parenthesized member callees in psclang, set range failure for
    unsigned int, apply narrow unsigned negation once, and store zero on failed
    numeric conversion. Clearing the base field also clears its cached radix.
    Bool values/failure/EOF state, hexadecimal floats and infinity/NaN tokens,
    grouping errors with retained values, and dynamically grown digit/group
    buffers now have coverage. All 16 numeric-facet references pass with both
    compilers at C++14 `-O2`. String `front()`/`back()` preserve COW detachment;
    modern callers instantiate the new members from headers.
  * [x] (Codex) `io_errc`, `iostream_category`, traits and error-code/condition
    factories. Four stream-category references pass, alongside 56 system-error
    references (one C++17 variable-trait test excluded), with both compilers.
  * [x] (Codex) Modern `ios_base::failure`: common C++98/C++11 runtime
    hierarchy derives from `system_error`, with error-code constructors and
    `code()`. Runtime stream throws carry `iostream_category`/`io_errc::stream`.
    Both modern failure references pass. Exception messages have shared ownership;
    copying/assigning runtime_error, system_error and failure does not allocate,
    and captured stream exceptions remain valid after the throwing thread exits.
    **ABI transition: rebuild libstl and all clients together.** The failure
    layout, system-error RTTI and private exception-message representation changed.
  * [x] (Codex) `get_money`, `put_money`, `get_time`, `put_time`,
    `hexfloat`, `defaultfloat`, including facet exceptions and output failures.
    Six reference tests and an original integration test pass with psclang and
    host Clang in C++11/14 at `-O0`/`-O2`. Four locale-dependent references are
    unsupported by the runner. The shared formatter now interprets both float
    flags as hexadecimal and ignores precision for that format.
- [x] (Codex) **`<bitset>`:** constexpr default/unsigned-long-long constructors,
  bounded character-pointer constructor, `to_ullong`, `all`, `hash<bitset>`.
  Oversized shifts and empty-bitset operations are corrected in C++98 too.
  All 38 reference tests pass with host Clang and with psclang at `-O0`/`-O2`.
  Original boundary, overflow, hash and protected-page checks pass in both modes.
- [x] (Codex) **x86-64 narrow scalar return ABI:** explicitly narrow returned
  register values before use. Native callees may leave upper bits dirty when
  returning bool, char or short. All sixteen mixed-object checks pass across
  both PathScale frontends, host Clang and GCC at `-O0`/`-O2`; the IRIX backend
  also builds (the change is x86-64 only).
- [x] (Codex) **Optimized 64-bit mask expression:** restrict the legacy
  signed-constant normalization to 32-bit operations. A canonical U4 constant
  may represent the correct result of a 64-bit operation; sign-extending it
  changed `0xffffffff` into `-1`. The original regression covers mask widths
  31/32/33/63/64 and unsigned arithmetic in C++98/11/14 at `-O0`/`-O2`/`-O3`.

Allocation-error/constructor follow-up: all six reference allocation-error tests
plus all seventeen original passing regressions give 22/22 in C++11 (one C++14
sized-deletion test excluded) and 23/23 in C++14, with both compilers at `-O0`
and `-O2`. The broader C++14 `-O2` foundations batch remains 599/603 without
original tests: three raw-pointer-incompatible vector references and the tuple
extension `PR31384` are unchanged.

The numeric/Unicode/file-stream checkpoint passes 55/55 with both compilers
at C++14 `-O2`: 16 numeric references, 24 codecvt references, 12 file-stream
move/swap references and three original regressions. All original regressions
pass with PathScale in C++11/14 at `-O0`/`-O2` (40/41, sized-delete exclusion in
C++11). New regressions pass with both compilers across that matrix. C++98
parenthesized-member and stream-flag checks pass at both levels; eleven legacy
C++98/03 probes remain clear. Unicode/file execution is Linux x86-64; IRIX
remains a WIP port.

## Phase 4: new headers

| Header | libc++ tests | Notes |
|---|---|---|
| `<forward_list>` | `containers/sequences/forwardlist` (67) | Done: `rw/_c11_forward_list.h`, 64/64 in C++11 and C++14 (three C++17/20 tests excluded). |
| `<unordered_map>`, `<unordered_set>` | `containers/unord` (329) | Done: `rw/_c11_hashtable.h` (libc++'s layout: one list, buckets point before their first node), 303/303 in C++11 and C++14. |
| `<ratio>` | `utilities/ratio` (13) | Done, 13/13. |
| `<chrono>` | `utilities/time` (269) | Done for C++11/14: clocks via inline `clock_gettime`, `is_steady` from a class-template base (the library binary is C++98). 72/72 in the prior C++11 batch. The November 25 C++14 O2 sweep passed all 79 applicable files and excluded 190. |
| `<system_error>` | `diagnostics/syserr` (57) | Implemented: errc, categories, codes/conditions, comparisons, hashes and system_error; 56 applicable references pass, one C++17 trait-variable test excluded. Allocation-free exception copies and the modern stream-failure hierarchy are implemented; rebuild clients for the new exception ABI. |
| `<atomic>` | `atomics` (52) | On x86-64 Clang builds, aligned 1-, 2-, 4-, and 8-byte representations use native loads, stores, exchange, and compare-exchange. Other configurations use the `__sync` path. Other object sizes use a spin-lock pool. 51/51 in C++11 and C++14 with psclang and host Clang. |
| `<thread>`, `<mutex>`, `<condition_variable>`, `<shared_mutex>` | `thread` except `futures` (151) | Done, header-only on pthreads: 112/112 (C++11), 143/143 (C++14; `shared_timed_mutex`, `shared_lock`); the rest are C++17. Timed mutexes are a flag under a mutex and condition (IRIX has no `pthread_mutex_timedlock`); `call_once` and the thread-exit list keep their state in class-template statics (the library binary is C++98). |
| `<future>` | `thread/futures` (77) | Done, header-only: 66/66 applicable in C++11 and C++14. The C++14 sweep excluded two pass files by their markers. The negative compilation files are outside the pass runner. A reference-counted shared state (allocator-aware for `promise` and `packaged_task`), deferred and asynchronous states that run their function in `__execute`, a type-erased move-only `packaged_task` function; `*_at_thread_exit` use the thread-exit list in `rw/_c11_mutex_base.h`. Three psclang bugs fixed on the way (see the compiler list). |
| `<random>` | `numerics/rand` (493) | All C++11 seed/engine/adapter/distribution APIs, POSIX random_device and shuffle are implemented (Codex). The weighted distribution checkpoint completes the template inventory; earlier fixed-sample higher-moment RUN differences remain open. This is not a whole-header conformance claim. |
| `<regex>` | `re` (167) | In progress (Codex): constants, errors, traits, capture/results formatting, matching, match and token iteration, replacement, ECMAScript lookahead, the five POSIX grammar modes, and locale-sensitive ranges and equivalence classes with single-character and multicharacter elements. Grammar edge cases, resource behavior, and system locale integration beyond glibc remain open. |
| `<typeindex>` | `utilities/type.index` (10) | Done, 10/10; `type_info::hash_code` is inline in `<typeinfo>`. |
| `<scoped_allocator>` | `utilities/allocator.adaptor` (30) | Done, 30/30 in C++11 and C++14. |
| `<codecvt>` | `localization/locale.stdcvt` (24) | Implemented: original `codecvt_utf8`, `codecvt_utf16`, `codecvt_utf8_utf16`; 24/24 references pass with both compilers. |
| `<cuchar>` | `strings/c.strings/cuchar.pass.cpp` (1) | Implemented in `include/ansi/cuchar`. The wrapper imports the system C conversion functions and mbstate_t. The reference passes on native Linux with psclang in C++11 O0 and host Clang in C++14 O2. |

- [x] **Core native atomic builtins in psclang on x86-64.** Naturally aligned
  1-, 2-, 4-, and 8-byte integer and pointer objects support C11 initialization,
  loads, stores, exchange, and compare-exchange. The GNU `_n` and by-address
  variants support all four access operations. Integer
  read-modify-write operations reuse the x86 atomic intrinsics. Compare-exchange
  writes the observed value through `expected` on failure. Weak requests and
  runtime orders use stronger operations where applicable.
- [x] **Native compiler and thread fences on x86-64.** Non-relaxed signal
  fences order the compiler. Sequentially consistent thread fences also emit
  `mfence`.
  Relaxed and release stores use ordinary width-specific stores, and
  sequentially consistent stores use `xchg`. See the
  [GNU builtin semantics](https://gcc.gnu.org/onlinedocs/gcc/_005f_005fatomic-Builtins.html).
- [x] **Byte flag builtins and lock-free queries on x86-64.** GNU test-and-set
  and clear access one byte even through a `void*`. Test-and-set exchanges
  a byte with 1, and clear uses a byte store with the selected order. GNU
  runtime lock-free queries check the size and supplied address alignment.
  C11 queries check the size of the assumed aligned object. Constant GNU
  queries use the frontend's constant evaluator and the supported widths.
- [x] **Native `<atomic>` on x86-64 Clang builds.** The library uses native
  operations for supported object representations and native flag and fence
  paths. It dispatches relaxed and release stores separately from sequentially
  consistent stores at runtime. Compare-exchange derives the valid failure
  order for the single-order overload. The flag retains its existing int
  layout, and larger objects continue to use the spin-lock pool.
- [x] **Native atomic pointer arithmetic on x86-64.** psclang lowers GNU
  add and subtract builtins with byte displacements. C11 fetch-add and
  fetch-sub scale by the pointee size, including the saved stride of a
  variable-length row. `std::atomic<T*>` passes a scaled byte displacement
  to the native GNU builtins and computes it in unsigned pointer-width
  arithmetic on both library paths. Object inspection confirmed locked
  `xadd` in the native library path and pointer-width `xadd` in 32-bit and
  64-bit builtin probes. A standalone C11 probe verified saved
  VLA strides at O0 and O2, and the original C++ test covers signed offsets,
  return values, and the minimum `ptrdiff_t` displacement.
  [GNU atomic builtin semantics](https://gcc.gnu.org/onlinedocs/gcc/_005f_005fatomic-Builtins.html)
- [x] **x86 atomic builtin runtime fallback.** The driver links
  `libpsatomic.a` independently of the optional fast C library. psclang
  emits direct native operations for provably aligned scalar objects. The
  runtime checks other addresses and uses the same lock-free widths as the
  compiler where aligned, with a pool of address-based locks for other
  cases. The fallback supports GNU by-address aggregate copies and compares,
  C11 promoted atomic storage, floating and complex representations, and
  integer and pointer read-modify-write operations on under-aligned storage.
  Runtime accesses use sequentially consistent ordering. The lock-based
  operations share a lock pool within one linked runtime instance.
- [x] **Implicit C atomic lvalues on x86.** Loads and assignments use the same
  sequentially consistent runtime as the builtins. Compound assignments and
  pre/post increment and decrement retry with compare-exchange, preserving
  single evaluation of the address and right operand. This covers packed
  objects, small integers, floating point and aggregate loads and stores.
  x86-64 GNU and C11 atomic builtins and implicit operators can pass full-width
  `__int128` operands by value.
- [x] Verify native atomic ordering on NetBSD 11.1 amd64. The in-tree
  native atomic access test and the C11 test's 10,000 release/acquire
  handoffs pass at `-O0` and `-O2`. The publication test exposed a VHO
  crash on both Linux and NetBSD when a while-condition block had only
  one statement. VHO now checks the complete post-increment pattern
  before inspecting the assignment's operands.
- [ ] Verify native atomic ordering on additional supported platforms.

`compiler-native-atomic-access.pass.cpp` covers each width, signed and unsigned
values, pointer operations, discarded results, runtime-order side effects,
and expected-value updates. A native C11 release/acquire publication probe
passed 10,000 handoffs at O0 and O2. A four-thread compare-exchange probe
completed 36,004 increments at both levels. Object inspection confirmed access
widths, compiler ordering, and fence instructions. The runtime regression
covers packed members, cache-line crossings, odd-sized and wide aggregates,
real and complex x87 values, and concurrent use of inline and runtime
operations on the same naturally aligned object. All 51 applicable atomic
reference checks passed at O0 and O2 in C++11 and C++14.

A freestanding i386 probe ran at O0 and O2 on Rocky Linux 10. It linked
psclang's 32-bit output with the 32-bit Path64-built atomic runtime and
exercised native 4-byte accesses, aligned 8-byte fallback, an 8-byte object
crossing a cache-line boundary, compare-exchange success and failure,
3-byte aggregate exchange and load, and lock-free queries. Distinct traps
reported success and a forced failure without requiring a 32-bit libc or
guest syscalls. This was a single-threaded probe. A hosted 32-bit regression
run and cross-platform ordering checks remain open.

The implicit C operator regression exercises promoted aggregate initialization,
cache-line-crossing lvalues, boolean and floating-point updates, full-width
atomic arithmetic and comparisons, contention across four threads, and
2,000 publication handoffs. The freestanding i386 probe also exercises
implicit 16- and 64-bit assignments and updates at O0 and O2.

The byte flag and query tests cover adjacent sentinels, erased pointers,
runtime sizes and misaligned addresses. Native `<atomic>` passed all 51
applicable references with psclang and host Clang at O0 and O2 in C++11 and
C++14. A public release/acquire probe passed 10,000 handoffs at both levels.
Object inspection confirmed byte accesses and distinct release and seq_cst
stores. The contention fixture also passed with the fallback selected in a
host Clang build. The native original suite passed 88/88 in C++11 and 89/89
in C++14 at both optimization levels.

### Random and regex foundation checkpoint (2026-11-20)

- [x] (Codex) Original `seed_seq`, `linear_congruential_engine`,
  `mersenne_twister_engine` and `subtract_with_carry_engine`, including standard
  minstd, MT and ranlux base aliases, seeding, discard, comparison and stream
  state. Congruential multiplication handles overflowing products without
  128-bit arithmetic. Common minstd parameters retain a native multiply path.
- [x] (Codex) Original `uniform_int_distribution`, `uniform_real_distribution`,
  `bernoulli_distribution`, `generate_canonical` and `shuffle`. Rejection
  sampling handles nonzero generator minima, narrow generators and full-width
  unsigned/signed destination ranges. Original tests cover high bits, rejection,
  deterministic engine outputs, round trips, bounds and permutation identity.
- [x] (Codex) Original regex bitmask/error constants, `regex_error` and
  locale-aware `regex_traits<char/wchar_t>`. The traits include portable named
  collating characters, character classes, case translation and digit values;
  custom ctype facets and blank-vs-newline behavior have original coverage.
- [x] (Codex) Random adapters (`discard_block_engine`, `independent_bits_engine`,
  `shuffle_order_engine`) and their ranlux/Knuth aliases. Exact shuffle table
  indexing handles full-width ranges without floating-point rounding or int128.
  The independent-bits adapter follows the standard chunk/rejection sequence.
  Adapters save/restore decimal stream formatting and preserve state if input
  fails or throws. Both previously blocked uniform evaluation references pass.
- [x] (Codex) Regex `sub_match` capture ranges, narrow/wide aliases, conversion,
  length, all comparisons and stream insertion. Unmatched captures compare as
  empty strings; original tests cover embedded NULs and list iterators.
- [x] (Codex) Header-only POSIX `random_device`, accepting `/dev/urandom`,
  owning a close-on-exec descriptor and reading complete result words across
  interruptions/short reads. Read/open errors throw `system_error`; entropy()
  conservatively reports zero, and no deterministic fallback is provided.
  Tests cover descriptor zero, EOF/error propagation and destructor errno.
- [x] (Codex) Exponential, normal and lognormal distributions, including
  parameters, cached normal samples, reset/equality and transactional stream
  state. Real serialization preserves precision and formatting. Statistical
  references and original cached-sample/state/error regressions cover them.
- [x] (Codex) Geometric, binomial and Poisson distributions, including
  parameters, transactional streams and efficient large-parameter sampling.
- [x] (Codex) Gamma and negative-binomial distributions, including float/
  double/long-double gamma sampling, small shapes, parameter overrides and
  transactional streams. Independent CDF/PMF and multi-seed moment tests pass.
- [x] (Codex) Weibull, extreme-value, chi-squared, Cauchy, Fisher-F and
  Student-t distributions, including all three real types, parameter overrides,
  transactional streams and independent CDF/moment coverage.
- [x] (Codex) Discrete, piecewise-constant and piecewise-linear distributions: all
  constructors/parameter APIs, normalized weights/densities, logarithmic bin
  selection, parameter overrides and transactional streams.
- [x] (Codex) Add independent higher-moment coverage for all eight
  distributions implicated by the reference failures. The original suite
  tests the same failing-case parameters with sample-size-aware bounds.
- [x] (Codex) Recover representable small-shape gamma samples after scaling
  for float, double, and long double.
- [x] (Codex) Preserve `generate_canonical` offsets for engines whose
  minimum is too large to be represented exactly by the result type.
- [x] (Codex) Use the specified `generate_canonical` draw count for engine
  ranges that are not powers of two.
- [x] (Codex) Recover Fisher F and Student t ratios when a gamma
  intermediate underflows.
- [x] (Codex) Recover scaled Weibull results after power underflow or overflow.
- [x] (Codex) Preserve Cauchy tail quantiles and finite extreme-value samples
  when cancellation can recover an overflowing intermediate.
- [ ] Random reference differences: the 16 fixed-seed higher-moment
  assertions still fail. Retain the comparison with the approved reference
  suite as samplers or tests evolve.
- [x] (Codex) Initial ECMAScript `basic_regex`, `regex_search`/`regex_match`,
  match_results storage/access/formatting and string/iterator overloads.
  Supported syntax includes literals, dot, classes/ranges and shorthands,
  anchors, word boundaries, alternatives, capturing/noncapturing groups,
  backreferences and greedy/lazy bounded/unbounded repetition. Empty-loop
  guards and work/saved-state/code-size limits bound resource use. Assignment
  from a failing pattern preserves the previous expression. This is a subset,
  not a whole-header or whole-grammar conformance claim.
- [x] (Codex) regex_iterator and regex_replace, including empty-match
  progression, original-input positions, wide/noncontiguous input and format flags.
- [x] (Codex) regex_token_iterator and narrow/wide aliases, including
  capture lists, the -1 field split, suffix handling and independent copies.
- [x] (Codex) Positive and negative ECMAScript lookahead. Assertions share
  the matcher's work and saved-state limits and commit only the first
  successful positive assertion's captures.
- [x] (Codex) ctype_base::blank, locale-backed blank classification, and
  case-insensitive upper/lower classes. The class-name reference passes.
- [x] (Codex) Basic, extended, awk, grep and egrep modes, with POSIX
  match selection, and narrow/wide coverage.
- [x] (Codex) Enable `collate` for locale-sensitive ranges and use trait keys
  to match single characters against equivalence classes.
- [x] (Codex) Use named-locale primary weights for single-character
  equivalence classes with stdcxx locale data and glibc.
- [x] (Codex) Resolve and match explicit named multicharacter elements in
  bracket expressions using stdcxx locale data and glibc.
- [x] (Codex) Match multicharacter range endpoints and equivalence classes
  using stdcxx and glibc locale data.
- [x] (Codex) Reject out-of-range ECMAScript Unicode escapes and malformed
  bracket class names.
- [x] (Codex) Compile long flat sequences and alternations within the
  existing pattern and program size bounds.
- [x] (Codex) Account for actual storage in saved regex states and reject
  ECMAScript NUL escapes followed by decimal digits.
- [x] (Codex) Index random-access regex input directly and distinguish
  unmatched groups from empty captures in basic and grep backreferences.
- [x] (Codex) Route numeric regex syntax through `RegexTraits::value`.
- [x] (Codex) Preserve captures across rejected empty ECMAScript repeats
  and exit bounded repetitions on the first skipped iteration.
- [x] (Codex) Parse ECMAScript escape syntax and standard bracket class names
  independently of case translation for input matching.
- [ ] Continue regex grammar and resource-limit coverage. The reference
  exact-message check still differs because diagnostic wording is
  implementation-defined. The locale-gated ECMAScript search test also
  differs on a zero-iteration capture.
- [x] (Codex) Validate narrow and wide ranges and equivalence classes with
  NetBSD 11.1's system collation fallback using host GCC and psclang.
- [ ] Validate system locale discovery for ranges and equivalence classes
  on FreeBSD.

The selected new references pass **106/110** in C++14 at both levels with
psclang: 98 random and eight regex passes, three compile failures and one
exact-message RUN difference; seven locale-dependent references are excluded.
All 45 engine/seed/canonical references pass at both levels with psclang.
The validated subset plus the two new originals passes **108/108** with both
psclang and host Clang at C++14 `-O0`/`-O2` (seven locale exclusions).
The full original target passes **56/56** in C++11 and **57/57** in C++14 at
`-O0`/`-O2`. The two new originals pass with both compilers across that matrix.
C++98 GCC-front-end probes and both runtime-library targets remain clear.
Execution coverage is native Linux x86-64; the new components remain header-only
and do not complete either Phase 4 header.

### Random adapters and regex captures checkpoint (2026-11-20)

The adapter/predefined-engine/uniform-distribution and sub_match reference
batch passes **100/100** with both compilers in C++14 at `-O0`/`-O2`.
The adapter/predefined-engine/capture subset passes **63/63** with both compilers
in C++11 at both levels. Both new originals pass across the same full matrix.
The previous foundation checkpoint's
missing-adapter compile failures are resolved; its remaining regex trait blank
mask and exact diagnostic-text differences remain open. `random-adapters.pass.cpp`
checks overflowing table-index products, full-width/narrow generators, rejection,
seed/discard equivalence, unusual stream flags/fill and failed/throwing input
rollback. `regex-submatch.pass.cpp` checks constexpr default captures, unmatched
ranges, embedded NULs, non-pointer bidirectional iterators and formatted output.
No parser or matcher is claimed by these capture-range checks.
The original matrix passes **58/58** in C++11 and **59/59** in C++14 at both
levels. One initial C++14 O2 run crashed compiling `stream-flags.pass.cpp`,
which does not include either changed header. An isolated rerun, three repeats
and the full affected-configuration rerun all pass; the crash remains an
unreproduced compiler observation, not a claimed fix.

### Entropy, stateful distributions and initial regex search (2026-11-20)

The entropy/exponential/normal/lognormal reference batch passes **57/57**.
A combined 111-test validated subset, including regex and three new originals,
passes with both compilers in C++14 at `-O0`/`-O2` (nine exclusions). The original `random-sources-distributions.pass.cpp` injects interrupted,
partial, EOF and failed reads on Linux, verifies descriptor ownership and normal
sample caching, and checks distribution round trips/rollback and moments.

The first regex search kernel uses an original ordered backtracking instruction
program, with captures and loop-progress tracking. `regex-search.pass.cpp`
checks nested/unmatched/repeated captures, prefix/suffix/positions, formatting,
alternation/backreferences, lazy/greedy bounds, character/word classes, embedded
NUL/high bytes, wide and list-iterator searches, match flags, invalid-assignment
rollback and resource errors. The broad 80-test regex constructor/results/
algorithm sample remains partial because other grammars, lookahead, iterators
and replacement are pending. Some reference files contain disabled bodies;
passing counts alone do not establish grammar support.

Optimized host cleanup on resource exhaustion exposed the bundled unwinder's
frame-pointer limitation. `hostcc.sh` now retains frame pointers, matching the
exception-enabled PathScale driver. The underlying frameless-unwind issue is
not claimed fixed. Both new library regressions and the memory-builtin check
pass with both compilers across C++11/14 at both levels. The explicit
exception-disabled regression passes across that matrix too, and four runner
self-checks pass. The final full original target passes **62/62** in C++11 and
**63/63** in C++14 at both optimization levels. C++98 memory probes pass with psclang, host Clang and the GCC
frontend; the IRIX driver rebuilds. Source execution/entropy tests remain Linux x86-64; IRIX
execution of these C++11 headers remains unvalidated.

The system-error/category and existing stream/numeric/Unicode checkpoint passes
171/171 with both compilers at C++14 `-O2` (nine exclusions). Original tests
pass with PathScale: 42 in C++11, 43 in C++14, at `-O0`/`-O2`. New checks pass
with both compilers across that matrix; the virtual-call regression also runs
in C++98. Four mixed Clang/PathScale provider/consumer checks cover category
identity, returned codes and thrown system_error objects at both levels.
C++11 header use also compiles/runs with `-fno-exceptions` in both compiler modes.

### Stream-failure ABI and constant-vptr checkpoint (2026-11-19)

The system-error, stream-category, modern failure and exception-propagation
batch plus three original regressions passes **75/75** with psclang and host
Clang in C++14 at `-O2` (one C++17 exclusion). All original tests pass with
psclang at `-O0`/`-O2`: **45/45** in C++11 (one C++14-only exclusion) and
**46/46** in C++14. Twelve C++98 stream-provider/modern-consumer links cover
legacy PathScale, psclang and host providers at both optimization levels.
Eight C++98 register-unwind links and four mixed links each for constant vptrs
and system errors pass. Both compilers also pass the no-exceptions header probe.
These results require the coordinated exception ABI rebuild described above.

### Iterator completion and regular regression checkpoint (2026-11-20)

The iterator references plus original list and empty-base checks pass **159/159**
in C++11 and **160/160** in C++14 with psclang and host Clang at `-O0`/`-O2`
(four/three reference exclusions). The new CMake `stdcxx-check` target passes
all originals: **47/47** in C++11 and **48/48** in C++14 at both optimization
levels. Runner self-checks cover unexpected failures, timeouts, exclusions,
invalid selections and reference-manifest failures across the matrix.
The empty-base regression also passes in C++98, and list insertion passes with
node buffering disabled, with both compilers at both optimization levels.
This is a historical iterator checkpoint. The random foundation checkpoint
above supersedes the missing-`<random>` algorithm gaps; current list status
is recorded in Phase 2.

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
were the recorded int128 runtime cases. With the x86-64 integer lowering,
all 37 selected limits references now pass at O0 and O2 in C++11 and C++14.
No third-party implementation code was imported. Execution is Linux x86-64;
Phase 4 and the earlier statistical reference follow-ups remain open.

## Infrastructure

- [x] (Codex) **Exception-disabled system-header lowering (psclang):** compile
  only the live try body when EH is disabled; retained header catch ASTs must
  not access absent PU exception metadata. The driver forwards exception/RTTI
  options to both preprocessing and frontend stages so predefined macros agree.
  `compiler-noexcept-library.pass.cpp` runs with `PATH64_FLAGS: -fno-exceptions`;
  the runner honors source-specific flags and tests that metadata path. Disabled
  macros and later re-enabling options have direct driver probes.

- [x] (Codex) **Memory-reading builtin dependencies (psclang):** lower memcmp,
  strcmp and strlen through intrinsic calls, preserving memory-reference
  dependencies across local stores and writes. Intrinsic calls carry the
  conservative call-effect flags used by the legacy frontend. A reduced
  optimized comparison against memset-initialized bytes previously failed
  despite identical byte values. `compiler-memory-intrinsics.pass.cpp` covers
  comparison signs, memcpy/memset/strncpy effects and string updates.

- [x] (Codex) **Static-guard runtime ABI and contention:** completion uses
  the first byte in memory on either endian, with the spin lock in a separate
  word. A waiter that finds completed initialization after acquiring the lock
  releases it before returning. Atomic publication makes construction visible
  before completion. `static-guard.pass.cpp` checks pending/completed bytes,
  direct ABI abort/retry, 32 rounds with eight contenders, and compiler-generated
  local statics. Both runtime variants rebuild; the optimized system-error
  concurrency regression also passes 50 consecutive executions.
- [x] (Codex) **Failed local-static initialization (psclang):** initializer
  lowering installs `__cxa_guard_abort` unwind cleanup before building calls'
  exception regions. Initializer locals and temporaries unwind before abort;
  enclosing locals unwind afterward. Successful full-expression cleanup precedes
  guard release and destructor registration. `static-initializer-retry.pass.cpp`
  covers scalar/class retry, throwing argument construction/destruction, direct
  throw expressions, nested guards, locally caught exceptions, rethrows, static
  lambda captures and eight contending threads. Mixed host/psclang inline statics
  share one guard in both directions at `-O0`/`-O2`. The original regression
  target passes **53/53** in C++11 and **54/54** in C++14 at both optimization
  levels; host checks and a `-fno-exceptions` smoke test also pass.
- [x] (Codex) **Discarded atomic builtin results (psclang/backend):** void
  intrinsics leave the following statement to the region-aware converter rather
  than trying to expand an EH region as an expression. x86 bitwise/exchange
  operations derive their width from the intrinsic, including discarded results.
  psclang now emits compiler memory barriers around legacy `__sync` operations,
  matching the legacy frontend and preventing optimized loads from reusing
  pre-atomic values. `compiler-discarded-atomic.pass.cpp` checks 32-/64-bit
  arithmetic, bitwise/NAND, exchange, successful/failed compare-and-swap,
  consumed results, high bits and unwinding through catch-local destructors.
  It passes in C++98/11/14 at `-O0`/`-O2`; the original threaded reproducer
  also passes without consuming the atomic result (50 consecutive executions).
  System-error/smart-pointer references pass **140/140** in C++14 at both levels
  (three exclusions). The full original target passes **54/54** in C++11 and
  **55/55** in C++14 at both levels. The IRIX backend also rebuilds; runtime
  execution coverage remains Linux x86-64.

- [x] (Codex) **Union destructor lowering (psclang):** a union destructor
  destroys variants only through explicit user code. Enclosing classes skip
  anonymous-union storage while still invoking named union members' user-written
  destructors. `compiler-union-destruction.pass.cpp` covers inactive anonymous
  storage, explicit active-member destruction and nested named unions. This
  fixes undefined anonymous-union destructor calls exposed by unbuffered nodes.
- [x] (Codex) **Shared exception-message counters:** use atomic, rather than
  thread-local, increment/decrement macros for heap-owned message counts.
  TLS builds previously expanded those operations to plain integer updates.
  The failure regression now runs four concurrent allocation-free copy/assign
  loops against one message, as well as the cross-thread exception checks.
  Shared/static runtime libraries are rebuilt; the full original target passes
  **52/52** in C++11 and **53/53** in C++14 at `-O0`/`-O2`.

- [x] (Codex) **Container length-error diagnostics:** list growth and the
  modern vector/vector<bool>/deque guards pass both strings required by the
  legacy error formatter and explicitly match its unsigned argument types.
  Previously, a size was consumed as a string pointer, crashing in vsnprintf.
  `container-length-errors.pass.cpp` checks oversized construction, insertion,
  resize and assignment, retained contents, and nonempty exception messages.
  The full original checkpoint now passes **49/49** in C++11 and **50/50** in
  C++14 at both optimization levels through `stdcxx-check`.

- [x] (Codex) **Empty-base trivial assignment (psclang):** copy/move
  assignment of an empty class evaluates both operands and returns the lhs
  reference without writing object bytes. Empty bases may overlap derived
  members; copying their nominal complete-object size corrupts those members.
  This was exposed by list allocator assignment. Original coverage checks
  overloaded and explicit calls, side effects and nontrivial empty assignments.

- [x] (Codex) **Virtual-call redeclarations and object expressions:** canonical
  declarations identify vtable slots, including member-pointer constants and
  destructor entries. Unqualified calls dispatch virtually through references
  returned by functions, casts and direct objects; explicit qualification keeps
  direct calls. Evaluate the object once for both this and vtable lookup.
  `compiler-virtual-redeclaration.pass.cpp` covers these paths and deletion.
- [x] (Codex) **Constant-initialized polymorphic statics (psclang):** emit
  complete-object vtable relocations, including secondary bases, nested members
  and arrays, at their AST layout offsets. Preserve constant data and register
  destructors without rerunning constructors. Static-local arrays use destructor
  wrappers and reverse destruction order. Standard error categories no longer
  need explicit runtime constructors to avoid missing vptrs. Original tests cover
  early startup dispatch, mutation, bitfields and mixed Clang/PathScale objects.
- [x] (Codex) **Static integral members:** in-class initializers do not define
  external storage. Fold value reads while retaining external references for
  actual storage uses, avoiding duplicate definitions in C++98 stream clients.
- [x] (Codex) **x86 frame-pointer unwind saves:** emit CFI for callee-saved
  registers spilled by GRA. Optimized stream cleanup previously lost caller
  registers across exceptions, breaking later catch dispatch in mixed objects.
  An original register-preservation test and C++98-provider/modern-consumer
  stream tests exercise this path.

- [x] (Codex) **Constructor initializer exception cleanup (psclang).**
  Completed record members and bases are recorded in initialization order,
  with EH snapshots that destroy only the completed prefix in reverse order.
  References do not own their referents. Initializer argument temporaries stay
  alive through the call and are registered only after successful construction.
  The saved reproducer is now `compiler-member-init-unwind.pass.cpp`.
  `compiler-constructor-cleanup.pass.cpp` checks later initializer/body failures,
  failed subobject construction, references, base cleanup, delegating constructors,
  handled/nonmatching inner catches and argument-temporary lifetimes.
- [x] (Codex) **Invalid array-bound exceptions (psclang).** C++11 `new[]`
  checks negative bounds, payload/cookie size limits and initializer-list counts
  before allocation, using a saved bound. Throwing allocation selects
  `bad_array_new_length` through libcxxrt's ABI helper; nonthrowing allocation
  returns null. Null results skip cookie stores and initialization.
  `compiler-array-length.pass.cpp` covers these paths and ordinary `bad_alloc`.
- [x] (Codex) **String-literal array bounds (psclang).** A braced
  string initializer requires room for every code unit and the terminator.
  Invalid runtime bounds skip allocation. Valid bounds copy the literal and
  zero-fill any excess elements. The array-length regression covers narrow
  strings with embedded NULs and wide strings in C++11 and C++14 at O0 and O2.

- [x] (Codex) **Loop/switch body jump cleanup (psclang).** `break` and
  `continue` destroy live automatic objects in the scopes they leave, in
  reverse construction order, preserving objects belonging to enclosing
  scopes. Cleanup snapshots leave fallthrough paths intact. The original
  `compiler-loop-cleanup.pass.cpp` checks nested blocks, switches, for/while/do
  loops and C++11 range-for; `nth-element.pass.cpp` also exercises a vector
  destroyed by `continue`.

- [x] (Codex) **Namespaced numeric-limits constants (psclang).** Variables
  with global storage now use Clang's ABI mangling decision, including
  namespace variables inside transparent `extern "C++"` blocks. C linkage
  stays unmangled, and ordinary function locals retain their local names.
  `compiler-limits-constants.pass.cpp` is the promoted reproducer.
  `compiler-variable-linkage.pass.cpp` checks namespace collisions, constants,
  shared C linkage, static members, guarded locals and template-local values.
  Provider/consumer modes allow host-Clang/GCC object interoperability checks.

- [x] (Codex) **Catch parameters and handler-exit cleanup (psclang).**
  Nontrivial catch-by-value parameters invoke their copy constructors and own
  their handler-scope lifetimes, including empty handlers. Copy-initialization
  failures terminate; default-argument temporaries finish before the body.
  Return, break and continue interleave object destruction with end-catch
  calls for the scopes they leave. `compiler-catch-cleanup.pass.cpp` checks
  C++98/11/14 copy counts, destruction order, value/void returns, loop exits,
  empty handlers, throwing parameter destructors and termination on copy failure.

- [x] (Codex) **Regular runs.** `ninja -C BUILD stdcxx-check` runs the
  original regressions in C++11/C++14 at `-O0`/`-O2` on native Linux x86-64.
  Set CMake's `PATH64_STDCXX_REFERENCE` to the approved libc++ 8.0.1 source
  tree to include `tests/cxx11/checkpoint.txt`: iterator, system-error,
  numeric-operation and bitset suites. Per-configuration JSON reports go in
  `BUILD/libstdcxx/check-results`. Unexpected compile/runtime failures and
  timeouts fail the target; reference exclusions/XFAILs remain separate.
  Missing selections and empty suites are errors. Original tests can run
  without a reference checkout. Compilation and execution have bounded
  process-group timeouts; runner self-checks verify failure reporting.
- [x] **Linux x86-64 C++14 `-O2` verification.** Run the complete regular
  checkpoint and a broader pass-file sweep, and record remaining discrepancies.
- [x] **C++11/14 `<cfloat>` and `<float.h>`.** Expose the compiler's
  target `DECIMAL_DIG` when the underlying header omits it in strict C++.
  The `<cfloat>` reference now passes.
- [x] **Scalar array list initialization (psclang).** Value-initialize the
  remaining elements of a dynamically sized scalar array after explicit
  braced initializers. The array regression uses allocator storage filled
  with nonzero bytes and checks empty and partial lists.
- [x] **Class array list initialization (psclang).** Construct omitted
  elements in order and clean up the completed prefix in reverse order if
  initialization throws. Array allocation cleanup calls the matching
  deallocator with the original pointer and any size or placement arguments.
  `compiler-class-array-init.pass.cpp` covers default arguments, nested rows,
  null placement allocation and a destructor throwing during unwind.
- [x] **Unbraced class array initialization (psclang).** Use the same
  per-element constructor argument evaluation and partial-array cleanup
  for `new T[n]` and `new T[n]()`. The regression covers default-argument
  temporaries, throwing constructors, multidimensional arrays and
  matching placement deallocation.
- [x] **Zero-initialization before a nontrivial default constructor.**
  psclang zero-initializes the storage when the semantic new-expression
  requires it. Pointers to data members receive the ABI null value,
  including those in nested arrays and base subobjects. Trivial base
  default constructors preserve existing member initialization.
- [x] **Scalar allocation cleanup (psclang).** If initialization throws
  after scalar allocation succeeds, call the matching deallocator. The
  regression checks the original size and placement arguments and
  verifies that allocator failure and null results skip cleanup.
- [x] **Throwing array destructors (psclang).** `delete[]` destroys the
  remaining elements in reverse order and releases storage before
  propagating the first destructor exception. A subsequent destructor
  exception during cleanup calls `std::terminate`.
- [ ] **IRIX (n32, big-endian).** The C++11 headers are untested there.
  The local n32 build has `PATH64_ENABLE_CLANG_FE=OFF` and no staged psclang.
  A C++11-capable IRIX stage and target runtime validation are still needed.
- [x] **Runtime placement for the implemented Phase 4 headers.** The
  current implementations use the existing C++98 libstl with their C++11/14
  interfaces in headers. random_device, clocks and hardware_concurrency
  are inline. Threading and futures use pthreads and header-defined state.
