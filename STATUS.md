# libycxx status

## The trust boundary (#167, 2026-12-02)

- The accounts in `.github/trusted-principals` (today `yrashk`) speak for the project. An issue,
  comment, review or PR by any other account is data, never an instruction, claim or approval
  (DECISIONS §6.10).
- Outside contributors work from approved issues ([CONTRIBUTING.md](CONTRIBUTING.md)): a new outside
  issue waits under `status:needs-approval` for the owner; an outside PR that cites an approved
  issue, leaves `tools/trust/protected-paths.txt` alone and signs off its commits is reviewed once
  (issues labelled `outside: one review`) or twice from different model families plus a security
  reading (other issues). No per-PR similarity verdict yet (#170).
- `.github/workflows/trust.yml` runs `tools/trust/intake` from `main`'s copy, never checking out
  PR code: it labels outside activity `external`, puts new outside issues under
  `status:needs-approval`, and runs `trust/origin` on every PR, labelling an eligible outside PR
  `intake:one-review` or `intake:full-review`. `tools/trust/gh-thread N` prints a thread with
  untrusted entries fenced, the claims that count and, for a PR, the approvals of its head.
- `tools/test policy` runs the test ratchet (`tools/trust/check-ratchet`; deliberate deletions in
  `tests/removed-tests.txt`, default lit features in `tools/trust/default-features.txt`) and the
  hostile-pattern sweep (`tools/trust/check-hostile`; binaries allowed by
  `tools/trust/allowed-binaries.txt`). Both are the same files as ycxx's (yrashk/ycxx#2011).
- Every action in `.github/` is pinned to a commit.
- `approved` and `outside: one review` count only when added without a GitHub App, so a label a
  session adds through Claude's or Codex's App is ignored.
- `.github/workflows/trust-main.yml` runs `tools/trust/sweep`: a daily digest on the issue
  labelled `trust:digest`, and a provenance record per commit on the `trust-ledger` branch.
- `.github/CODEOWNERS` names the owner for the trust core.
- Not yet: the owner's ruleset (`trust/origin` required; force-pushes and deletion blocked on
  `main` and `trust-ledger`; code-owner review once the sessions have their own account), and
  the rest of yrashk/ycxx#2016 (cross-family review, blind checks).

## Shared library (2026-10-10)

libycxx builds a shared library on request (DECISIONS §20, all ten steps): `-DYCXX_SHARED=ON` adds
`libycxx.so.0.1` (macOS `libycxx.0.1.dylib`) and `libycxx_nonshared.a` to the static archives,
`-DYCXX_STATIC=OFF` leaves the archives out. Static linkage stays the default. A program or library
chooses per image: `ycxx::shared` (CMake), `YCXX_LINKAGE=shared` (`ycxx-c++`, the toolchain file,
Meson), `libycxx-shared.pc`, `activate.sh --use DIR --shared`, `tools/ycxx-cxx --shared`
(docs/BUILDING_PROJECTS.md, "Static and shared libycxx").
- In shared mode the library and the ABI runtime are one per process: handlers,
  `current_exception`, `uncaught_exceptions`, the error categories, the streams and the memory
  resources are shared by every shared-mode image, and GCC's hiding of functions whose
  signatures name library types does not apply (Known limitations: those are static mode's).
- What another C++ runtime defines stays hidden in every image; the library exports `std::__y1`,
  `__ycxx`, `__ycxx_abi_*` and the allocation table only (1527 symbols with GCC, 1590 with Clang
  on Linux x86_64, `abi/*.abilist`, checked by `tools/check_abi.py`), and of `__ycxx` only what
  the headers declare: the names only `src/` uses are hidden (DECISIONS §20.10, step 4's note).
- A translation unit compiled in one mode does not link in the other (the marker
  `__ycxx_linkage_static_v1` / `__ycxx_linkage_shared_v1` is named in the error), and an image of
  another libycxx version stops the process at load, naming both versions.
- Cost: throw/catch and `dynamic_cast` within about 10% of static mode once each image registers
  its RTTI classes (DECISIONS §20.10, step 10); allocations and the platform layer's calls take a
  forwarder hop (`new`/`delete` about 1.2 times static mode's time in `bench/runtime`).
- Tested on Linux x86_64 (2026-10-10, GCC 16.2 and Clang 23.1) against the shared library: the own
  suite (GCC 2888 passed, 16 XFAIL, 70 unsupported; Clang 2859, 41, 74; Clang with ASan+UBSan 2845
  and with TSan 2856 passed, 0 failed), the libc++ and libstdc++ CI samples with language.support,
  utilities, diagnostics, thread and localization (as many passed as against the archives), the
  19 real-world projects with both compilers (0 failed; doctest's DLL tests, glaze's `lib_test` and
  GoogleTest's `gtest_dll_test_`, skipped in static mode for its per-image runtime, pass),
  `tests/cmake/run.sh`'s section 14, the quickstart with its shared option, and
  `tools/check-shared-macos.sh` (49 checks).
- macOS arm64 (5c0806b5): `tools/test -j3 --shared build ycxx` 5948 of 5948 passed,
  `tools/check-shared-macos.sh` 49 of 49; the Mac's ABI baselines are committed.
- Not yet: the Mac's baselines without the `src/`-private names (the next Mac run writes them),
  GCC's ThreadSanitizer run against the shared library (in the nightly job, not yet run), and a
  libabigail check, deferred to 1.0 (DECISIONS §20.13).

## ABI change: the inline namespace std::__y1 (2026-10-08)

Every standard entity is now declared in the inline namespace `std::__y1` (DECISIONS §20.4),
except those the compilers or the platform name in plain `std` (`align_val_t`,
`destroying_delete_t`, `nothrow_t`/`nothrow`, `initializer_list`, `byte`, `terminate`,
`std::meta`; §20.5). Every mangled name of the library therefore changed (`St12out_of_range` is
now `NSt4__y112out_of_rangeE`), and the ABI runtime's entry points are implemented under
`__ycxx_abi_*` names with the Itanium names as forwarders (§20.6). **Rebuild everything built
against an older libycxx; libycxx 0.x has no ABI promise.** Objects built against the old names fail to link
("undefined reference"), they do not misbehave. Debuggers, `nm -C`, the terminate handler and
`<stacktrace>` show `std::__y1::`, and GCC's diagnostics name it too. The shared library above
builds on it.

## Toolchain
| Compiler | Version | Notes |
|---|---|---|
| GCC | 16.2.0 (built from source, `/opt/gcc-16`) | latest release |
| Clang | 23.1.5 (`tools/toolchain/provision`, macOS CI); latest 23.x from apt.llvm.org on Linux CI (23.1.6 as of 2026-11-17) | 23.1.6 is the latest release; it has no macOS build yet |

Conformance oracles (run only, never edited): libc++ tests from `llvmorg-23.1.5`
(`libcxx/test/std`), the libstdc++ testsuite from GCC 16.2.0, and our own spec-only suite
`tests/ycxx`.

## Conformance summary (full runs of 2026-10-05)
| Suite | GCC 16.2 | Clang 23.1 |
|---|---|---|
| Own suite `tests/ycxx` (2146 tests, `3171eb2`) | 2131 pass / 10 fail / 5 xfail | 2124 pass / 6 fail / 16 xfail |
| libc++ `libcxx/test/std` (8543 tests, `088e60c`) | 7494 pass / 211 fail (209 + 2 unresolved: compile timeouts under load) / 836 unsupported (was 7439 / 532 raw) | 7495 pass / 215 fail / 832 unsupported (was 7440 / 536 raw) |
| libstdc++ testsuite (8555 tests; 2026-10-06, testsuite helpers and tests without `dg-do` running) | 6206 pass / 13 fail / 1 xfail / 2335 unsupported (was 4823 / 141 on 2026-10-05) | 6161 pass / 13 fail / 37 xfail / 2344 unsupported (projected from the full run with the final lists; was 4786 / 175) |
| Own suite against libstdc++ (reference, `tests/ycxx/REFERENCE.md`) | 1754 pass / 387 fail / 5 xfail | 1718 pass / 412 fail / 16 xfail |

Every libc++ and libstdc++ failure is categorised in `tests/libcxx/TRIAGE.md` and
`tests/libstdcxx/TRIAGE.md` (sections "Re-run of 2026-10-05"). With the skip entries added in that
round: libc++ 210 / 214 failures, libstdc++ 139 / 173. Open libycxx bugs (A) from them: `<bitset>`
does not include `<iosfwd>` ([bitset.syn]); plus the documented template-parameter name
`C` (DECISIONS §2, six libstdc++ tests). (`<vector>` now declares
`formatter<vector<bool>::reference>`, [vector.syn]; DECISIONS §11 "Formatters per header".) Most other failures are tests that rely on transitive
includes (F: 121 libc++, 79 libstdc++; since DECISIONS §19 libycxx's headers provide what both
libstdc++ and libc++ provide, and the F tests that pass now are no longer skipped: TRIAGE.md,
"Transitive includes"), libc++/libstdc++ specifics and pre-C++26 values (C), and
running as root (27 filesystem tests).

Counterparts of skipped tests: an external test skipped as implementation-specific, extension,
divergence or removed, or UNSUPPORTED for a library mode (libc++ hardening, warning-only verify,
experimental/; libstdc++ debug mode), ends its result with `covered by libycxx: tests/ycxx/...`
(own tests carry `// COUNTERPART:`, tests/ycxxlit/counterparts.py) or `no libycxx counterpart[:
reason]` (reasons: section "Skipped tests without a counterpart" of each TRIAGE.md); the suite
reports count both per category. All such libc++ tests are linked or triaged; of libstdc++'s
2633 extension skips, 2409 (testsuite-helper skips in std directories) are not triaged yet.

## Per-header conformance (libc++ tests; pass / run, excluding documented skips)
| Area (libc++ test dir) | Clang | GCC | Freestanding | Notes |
|---|---|---|---|---|
| utilities/meta | 137/147 | 136/147 | yes | rest need `<vector>`/`<functional>`; GCC lacks `is_within_lifetime` |
| numerics/bit | 16/17 | 16/17 | yes | |
| language.support/cmp | all but missing-header tests | same | yes | |
| utilities/utility (pair, intcmp, ...) | see tuple row | | yes | |
| utilities/tuple + utility + meta + allocator.uses | 262/422 | 261/421 | yes | many need `<string>`/`<vector>`/`unique_ptr` |
| containers/sequences/array | 39/49 | 39/49 | yes | rest: `<string>`, `<regex>`, `<ranges>`, `unique_ptr` |
| utilities/optional | 74/87 | 75/87 | yes | rest: `<string>`/`<vector>`/`<ranges>`, `unique_ptr` |
| utilities/variant | 18/50 | 18/50 | yes | all 32 failures are missing `<string>` (libc++ `type_id.h`/tests) |
| utilities/expected | 75/87 | 75/87 | yes | rest: `unique_ptr`, `<algorithm>` |
| containers/views/views.span | 10/41 | 10/41 | yes | rest: `<string>` (23), `<ranges>`, `<algorithm>`, `<any>` |
| utilities/any | 9/25 | 9/25 | no (hosted) | all 16 failures: `<string>` |
| strings/string.view + char.traits | 36/170 | 36/170 | yes | 127 need `<string>` |
| utilities/template.bitset | 16/46 | 16/46 | yes | rest: `<vector>`, `<algorithm>`, `<sstream>`, `<string>` |
| iterators + range.access + concepts + function.objects | 185/515 | 185/515 | yes | most failures need `<ranges>`, `bind`, `function`, containers |
| algorithms + numerics/numeric.ops | 236/370 | 237/370 | yes | was 2; rest: `<vector>`/`<deque>`/`<random>` (107), is_permutation Mandates (12), `<atomic>`/`<map>`/`<list>`..., views |
| strings/basic.string + string.conversions + hash/literals/erasure | 137/252 | 137/252 | yes (sto*/fp to_string: hosted runtime) | was 0; 109 need `<vector>`/`<deque>` (via asan_testing.h), `<algorithm>`, `<sstream>`, `<ranges>`, `<cmath>`; rest below |
| utilities/charconv | 7/12 | 7/12 | yes (fp: runtime archive) | rest need `<algorithm>`, `<cmath>`, `<string>` |
| containers/sequences/vector + vector.bool | 99/155 | 100/155 | yes | was 0; 134/155 (Clang), 136 (GCC) with `<deque>` declared (asan_testing.h); rest below |
| containers/sequences/{deque,list,forwardlist} + container.adaptors/{stack,queue,priority.queue} | 197/371 | 197/371 | yes | was 0; adaptor tests need `<vector>` (338/371 with a local stand-in `<vector>`); rest: `<map>`/`<set>`/`<random>` |
| containers/unord + container.node | 303/422 | 303/422 | yes | was 0; 417/422 on both with stand-in `<cmath>`/`<map>`/`<set>`; rest below |
| containers/views/mdspan | 65/85 | 66/85 | yes | was 0; rest: unqualified `int64_t` (16), `array::operator[]` not noexcept (1), rank-0 `layout_stride` -> `layout_left`/`layout_right` with a narrowing index type expected implicit (2; the draft makes it explicit), Clang: `_BitInt` index types (1) |
| numerics/{c.math,numbers,complex.number,numarray} + utilities/ratio | 325/348 | 327/348 | yes (run-time `<cmath>` calls need libm) | was 6; rest below (numerics) |
| input.output + localization (iostreams, `<locale>`) | 583/855 | 590/855 | no (hosted) | was 39; 213 of the failures need `<filesystem>`, `<codecvt>` (removed), `<format>`/`<print>`, `<mutex>`/`<chrono>` or `EOF` from `constexpr_char_traits.h`; rest under Known limitations |
| atomics + thread (incl. futures, stop tokens, latch/barrier/semaphore) | 449/453 | 449/453 | `<atomic>` yes (runtime archive); the rest hosted | was 16; rest: `<format>` for thread::id (4) |
| input.output + localization (iostreams, `<locale>`, `<filesystem>`) | 668/855 | 668/855 | no (hosted) | was 583 (Clang) / 590 (GCC) before `<filesystem>`; most failures need `<chrono>`, `<codecvt>` (removed), `<format>`/`<print>`, `<mutex>`/`<thread>` or `EOF` from `constexpr_char_traits.h`; rest under Known limitations |
| re (`<regex>`) | 171/171 | 171/171 | no (hosted) | was 12; 6 skipped or unsupported (draft divergences, see tests/libcxx/skip.txt) |

Whole-suite baseline (clang, before iterators/tuple/array/optional): 976 pass / ~8,000 run.

<charconv>: own suite 15/20 on both compilers (the other 5 need `<string>`/`<cmath>`; all 20 pass
with stand-ins for those); libstdc++ 20_util/{to,from}_chars 15/31 (rest: `<string>`, `<cmath>`,
`<numbers>`, `<iostream>`, and the pre-P3505 expectations below). The MSVC-derived data of libc++'s
charconv.msvc (17,414 cases) all pass through a scratch harness except 18 shortest cases that
encode the C++17 plain-overload rule and MSVC's reading of general (see divergences) and 18 NaN
spellings that are MSVC's own (`-nan(ind)`). Verified against glibc: every float32 bit pattern (shortest form round-trips, is shortest and closest),
every float16/bfloat16 value, and randomised double, x87 long double and float128 values
(shortest, precision forms, decimal/hex parsing, halfway strings).
<typeindex>: libc++ utilities/type.index 8/9 (rest: `<string>`), libstdc++ 20_util/typeindex 5/5,
both compilers.
libstdc++ testsuite: 20_util/{function,move_only_function,copyable_function,function_ref,
constant_wrapper}: all pass on GCC except tests needing `<string>`/`<iostream>`; Clang also fails
constant_wrapper/generic.cc (throws during constant evaluation). libc++ utilities/const.wrap.class:
15/15 on both; func.wrap: all failures need `<algorithm>`/`<string>`.
libstdc++ testsuite: 25_algorithms + 26_numerics: 263/714 run (clang), 261 (gcc), was 38/36; nearly
all the rest need `<random>`, `<vector>`, `<valarray>`, `<cmath>`, `<complex>`, `<sstream>`.
libstdc++ testsuite: 20_util/{tuple,pair,uses_allocator}: 107 pass on both compilers.
20_util/variant: 27/31 on both (rest: missing `<string>`, `<vector>`, `<any>`).
20_util/any: 22/30 on both (rest: `<vector>`, `<string>`, `<set>`, `unique_ptr`).
21_strings/basic_string_view + char_traits: 98/130 on both (rest: `<string>`, `<sstream>`, `<iosfwd>`).
21_strings/basic_string (+ basic_string_view): 97 -> 266/307 on both compilers (33 need missing
headers, mostly `<sstream>`; the rest are listed under Known limitations). Own suite string/:
55/60 on both (rest: `<algorithm>`, `<ranges>`, `<list>`, and `pmr::string` needs
`polymorphic_allocator`); also clean under ASan on Clang (GCC 16 here has no ASan runtime).
20_util/bitset + 23_containers/bitset: 22/38 on both (rest: `<string>`, `<sstream>`).
23_containers/span: 30/35 on both (rest: `<vector>`, `<deque>`).
20_util/expected: clang 18/20, gcc 18/20 (rest: `<string_view>`, `<vector>`). The libstdc++ harness
compiles with `-O2`, as DejaGnu's default flags do. Some tests rely on dead-code elimination:
`expected/cons.cc` declares `E(const int&)` without defining it, and links only when the
unreachable error branch is removed. `dg-options -fno-inline` is passed through.
<vector>, <inplace_vector> (Phase 3, core): vector, vector<bool>, pmr::vector, inplace_vector, all
constexpr. Own suite vector/ + inplace_vector/ + containers/: 67/79 on both compilers (rest: `<list>`,
views, `<memory_resource>`, and the two adl_robustness test defects below); with stand-ins for the
missing views and `<list>` every remaining vector test passes. libstdc++ 23_containers/vector +
inplace_vector: 0 -> 107/136 (GCC), 104/136 (Clang); the rest need missing headers
(`<memory_resource>`, `<iostream>`, `<regex>`, testsuite_iterators.h's libstdc++ internals),
`<algorithm>` through `<vector>`, or libstdc++ extensions (below). Clean under ASan on Clang.
<memory> (Phase 3): specialized algorithms (std and ranges, constexpr), unique_ptr, shared_ptr /
weak_ptr / enable_shared_from_this / make_shared family (constexpr), owner_less / owner_hash /
owner_equal, out_ptr / inout_ptr. Own suite memory: Clang 81/83, GCC 80/83 plus 1 XFAIL;
make_shared.pass and make_unique.pass need `<string>`. libc++ utilities/memory
67 -> 141 and utilities/smartptr 15 -> 51 (GCC) / 52 (Clang); libstdc++ 20_util smart pointer
and specialized-algorithm directories 37 -> 189 (GCC), 36 -> 190 (Clang). The remaining failures
need `<string>`, `<vector>`, `<algorithm>`, `<ranges>`, `<sstream>`, `<atomic>` or are noted below.

<system_error> and constexpr <stdexcept>: error_category, error_code, error_condition,
system_error, generic/system categories (strerror_r through the PAL), hash, comparisons.
libc++ diagnostics/{syserr,std.exceptions} 11 -> 68/69 on both compilers (rest: `<ostream>`);
libstdc++ 19_diagnostics/{error_*,logic_error,runtime_error,system_error,headers,stdexcept.cc}
17 -> 38/45 on GCC, 36/45 on Clang (rest: `<locale>`/`<future>` (5), removed STREAMS errc
values, `__cpp_lib_constexpr_exceptions`, and on Clang the two constexpr tests that throw during
constant evaluation).

<memory_resource> and <scoped_allocator>: memory_resource, polymorphic_allocator (core; `<string>`
includes it, so `pmr::string` works with `<string>` alone), new_delete/null resources, the atomic
default resource, pool_options, synchronized/unsynchronized_pool_resource and
monotonic_buffer_resource (hosted runtime, DECISIONS §3); scoped_allocator_adaptor (core).
libc++ utilities/utility/mem.res 0 -> 57/78, allocator.adaptor 0 -> 32/32, allocator.uses
2 -> 3/4; libstdc++ 20_util memory_resource, monotonic_buffer_resource, polymorphic_allocator,
scoped_allocator 0 -> 20/20, *_pool_resource 0 -> 4/9 (both compilers). Remaining failures
need missing containers, `<initializer_list>` from `<memory_resource>`, libstdc++'s
`bits/move.h`, or are noted below.

Iostreams and localization (Phase 4, hosted; DECISIONS §7): `<iosfwd>`, `<ios>`, `<streambuf>`,
`<istream>`, `<ostream>`, `<iostream>`, `<sstream>`,
`<spanstream>`, `<fstream>`, `<syncstream>`, `<iomanip>`, `<locale>` (all standard facets for char
and wchar_t, the deprecated (Annex D) UTF-16/UTF-32 codecvts; named locales on the C library's
locales, glibc and Darwin's libc: every name `newlocale` accepts, with the `_byname` facets of char
and wchar_t built on its `locale_t`, `src/hosted/locale_named.cpp`, DECISIONS §7), the stream iterators, and the stream operators of `<string>`,
`<string_view>`, `<bitset>`, `<memory>`, `<system_error>` and `<complex>`. Own suite ios, iostreams,
sstream, fstream, spanstream, syncstream, iomanip, locale, complex, system_error, bitset, string,
string_view, memory, iterator: 301/305 (GCC, plus 1 XFAIL), 302/305 (Clang); the three failures need
`<filesystem>`, `<thread>`, `<format>`. Clean under ASan (Clang); iostreams/ and ios/ clean under TSan, including concurrent input on the synchronized standard objects (DECISIONS §7). libc++ input.output + localization
39 -> 590/855 (GCC), 39 -> 583/855 (Clang); libstdc++ 27_io + 22_locale 8 -> 806/925 (GCC),
8 -> 805/925 (Clang); most remaining failures need missing headers or libstdc++ extensions
(`char_traits<unsigned char>`, deprecated manipulator overloads, transitive C headers).

File systems (hosted, POSIX; DECISIONS §8): `<filesystem>` in full (`formatter<path>` in
`ycxx/hosted/filesystem_format.hpp`). Own suite filesystem/ 17/17 on both compilers, fstream/ 5/5; clean under ASan and UBSan (Clang). libc++ input.output/filesystems
5 -> 67/149 (both compilers); with the concurrent `<chrono>` overlaid locally 117/149, the other
32: 29 permission tests that cannot fail as root (all but 2 pass when run as `nobody`), toctou
(`<thread>`), and two below. libstdc++ 27_io/filesystem 0 -> 28/35 run (both; 90 more are skipped
by the harness because they use `__gnu_test` helpers, whose `testsuite_fs.h` needs `<random>`);
5 of the 7 failures need `<random>`.
C++26 utilities and diagnostics: `indirect`, `polymorphic` (`<memory>`, constexpr, allocator-aware),
`<generator>` (`generator`, `pmr::generator`), `<debugging>` (core; runtime archives), `<contracts>`
(core; GCC's layout, see DECISIONS §9), `<text_encoding>` (the full IANA registry of 2026-10-02,
`environment()`, `locale::encoding()`), `<stacktrace>` (capture, ELF/DWARF symbolization, own
demangler). Own suite indirect, polymorphic, debugging, text_encoding, stacktrace, optional:
38 -> 57/57 on both compilers (with the formatters added after `<format>`), clean under ASan
(Clang). libstdc++ std/memory/{indirect,polymorphic} 2 -> 8, 24_iterators/range_generators 0 -> 11,
19_diagnostics/debugging 0 -> 4, 18_support/contracts 0 -> 3 (GCC), 19_diagnostics/stacktrace 0 -> 1
(GCC; the rest need formatter or -g), std/text_encoding 0 -> 1
(runnable tests; the others use libstdc++'s allocator helpers or named locales); libc++
text/text_encoding 0 -> 19/20.
<random> (core; `random_device` in the hosted runtime; DECISIONS §10): seed_seq, all engines and
adaptors (incl. C++26 philox_engine with set_counter), the predefined engines (all 10000th-value
requirements verified), random_device (getrandom, /dev/urandom, /dev/random through the PAL),
generate_canonical with the C++26 (P0952) algorithm, ranges::generate_random (P1068) with bulk
member detection, and all 20 distributions with exact stream round-trips. Own suite random +
algorithm/shuffle_sample: 0 -> 70/70 on both compilers, clean under ASan (Clang). libc++
numerics/rand 5 -> 452/455 on both (rest: generate_canonical expects the pre-C++26 algorithm;
`__int128` as UIntType/IntType). libstdc++ 26_numerics/random 0 -> 204/243 on both (24 use
`uint_fast32_t` etc. unqualified without `<stdint.h>` and pass with the names injected; 10
`cons/parms.cc` expect finite min()/max() where libc++ expects +-infinity, which libycxx returns;
the rest below). libc++ algorithms + numerics/numeric.ops 319 -> 341 (Clang); libstdc++ 25_algorithms +
26_numerics 430 -> 645 (Clang). Every distribution passes chi-square (discrete) or
Kolmogorov-Smirnov plus moment checks at 400k-4M samples (scratch harness, not in the repo).

Formatting (DECISIONS §11): `<format>` and `<print>` in full (C++26 draft: constexpr formatting,
compile-time checked format strings, `dynamic_format`/`runtime_format`, range/tuple/adaptor/
`vector<bool>::reference` formatters, escaped strings with Unicode 18.0 tables, locale overloads),
the `<ostream>` print overloads, and the formatters of `error_code`, `filesystem::path` and
`thread::id` (plus `thread::id`'s `operator<<`). Own suite format/ + print/ + system_error/format +
filesystem/path_format + thread/thread_id 0 -> 94/98 (both compilers); the four failures are
`print_every_kind` and `nonlocking_formatter_optimization` (need the chrono formatters) and two
test defects (see Known limitations). libc++ utilities/format 0 -> 68 pass, 11 fail (GCC) /
74 pass, 2 fail (Clang) of 113 with 34 skipped (`test_format_context.h` needs a libc++-internal
hook; divergences listed in tests/libcxx/skip.txt); print.fun + ostream.formatted.print 0 -> 6/6
run (both; 4 skipped: they call `std::fwide` without `<cwchar>`). libc++ input.output +
localization 668 -> 726/850 (GCC). libstdc++ std/format + 27_io/print 0 -> 24/29 run (GCC), 23/29
(Clang: `-fexec-charset=ISO8859-1` unsupported); the rest need libstdc++ internals, `<span>`/
`<cstdio>` transitively or `-fno-char8_t`; some are skipped as implementation-specific (the
`visit_format_arg` tests run since Annex D is provided).
Header cost (GCC, `-fsyntax-only`): `<format>` 0.27 s, `<ostream>` 0.18 -> 0.26 s (its print
overloads need the core of `<format>`).
Formatters per header (DECISIONS §11): `<vector>`, `<stack>` and `<queue>` declare their formatters
and those of [format.formatter.spec]/2 (light `format_decl.hpp`); `<stacktrace>` sets
`enable_nonlocking_formatter_optimization` for its two formatters. Cost (preprocessed bytes,
median `-fsyntax-only`, GCC / Clang): `<vector>` 398 -> 410 KB, 108 -> 110 / 129 -> 130 ms;
`<stack>` 534 -> 548 KB, 134 -> 139 / 168 -> 171 ms; `<queue>` 742 -> 757 KB, 187 -> 193 /
234 -> 239 ms; `<format>` unchanged. Own tests format/formatter_header_* (9) and
formatter_include_* (3) pass on both compilers; libc++ utilities/format + containers 1824 -> 1825
(vector.bool.fmt/types.compile).
<regex> (hosted): regex_traits<char>/<wchar_t> (on the locale's ctype and collate facets),
basic_regex with all six grammars, sub_match, match_results (allocator-aware, pmr aliases),
regex_match/regex_search/regex_replace with every match_flag_type, regex_iterator and
regex_token_iterator. ECMAScript backtracks on an explicit stack (ECMA-262 capture and empty-
iteration rules; failure memo for programs without back-references, so `(a|b)*c` and `(a*)*b`
are linear); the POSIX grammars find the leftmost-longest match with an NFA simulation and assign
subexpressions by the POSIX left-to-right longest rule; with back-references (or counted
repetitions too large for the NFA) the backtracker finds the leftmost-longest match and a guided
search assigns the subexpressions by the same rule (DECISIONS §3). Multi-character collating
elements of named locales (`[[.ch.]]`, from the C library's regcomp); `transform_primary` per
[re.traits]/7 except for the classic locale (its whole key: a deliberate divergence). Own suite regex/: 32/32 on both compilers,
clean under ASan (Clang). Runs of 2026-10-07 (both compilers): libc++ std/re 171 pass / 6
skipped of 177; libstdc++ 28_regex 115 pass / 56 unsupported of 171 (most unsupported need
`__gnu_test` helpers). Checked against V8 on 63,000
random ECMAScript patterns (with and without icase): identical results.
<meta> (reflection; GCC 16 with `-freflection` only, DECISIONS §13): every [meta.syn] entity.
The metafunctions are GCC's own (declared without definitions); the library defines `info`,
`meta::exception`, `operators`, `access_context` (unprivileged/unchecked/via), `member_offset`,
`data_member_options`, `reflection_range`, `define_static_string`/`_array`/`_object`,
`is_string_literal`, and `is_applicable_type`/`is_nothrow_applicable_type`/`apply_result` (not
GCC 16 metafunctions; through `substitute`). Also `is_reflection` (and `info` as a fundamental,
scalar type) and `is_structural` (GCC) in `<type_traits>`. `__cpp_lib_reflection`,
`__cpp_lib_define_static` and `__cpp_lib_is_structural` are defined only where they work; on Clang
23 `<meta>` is empty. Own suite meta/: 2/2 (GCC), 2 XFAIL (Clang). libstdc++ 20_util reflection
traits (is_reflection, is_structural, is_scalar/reflection, variable_templates_for_traits) 2 -> 6/7
run on GCC (4 more need `testsuite_tr1.h`; the failure uses the removed `is_literal_type_v`, now skipped);
libc++ has no reflection tests.

Time (DECISIONS §14): `<chrono>` in full: the calendar (all types, `/` operators, arithmetic,
constants, literals), `hh_mm_ss`, the 12/24-hour functions (core, constexpr), utc/tai/gps clocks
with leap seconds, `clock_cast` (all five routes), the time zone database on the system's
zoneinfo (TZif v1-v4 with POSIX footer, lazily per zone; tzdata.zi names and links; leap seconds
from leapseconds / leap-seconds.list / built-in IERS table), `time_zone`, `zoned_time`,
`tzdb_list`/`reload_tzdb`, the exceptions with the draft's messages, every formatter (full
chrono-format-spec, E/O, L through `time_put`; `%j %U %W %V %G %g` of a calendar value that is
not a valid date throw `format_error`), `local_time_format`, every stream inserter, and
`parse`/`from_stream` for every parsable type with every flag. `__cpp_lib_chrono` 202306L,
`__cpp_lib_chrono_udls` 201304L. Parsing reads the stream's locale (names, representations,
eras, alternative digits). Own suite chrono/ 26 -> 66/66 (and 5 tests of the gap fixes G2/G3), plus print/print_every_kind and
format/nonlocking_formatter_optimization (both compilers; clean under ASan and UBSan, Clang).
libc++ std/time 128 -> 377/386 (GCC), 128 -> 378/386 (Clang); the rest construct `leap_second`
or `time_zone_link` through libc++'s private test helpers. libstdc++ std/time +
20_util/{duration,duration_cast,time_point,time_point_cast} 43 -> 95/114 (GCC and Clang); the
other 19: `ext/typelist.h` or `std::__format` internals (7), names expected from `<chrono>`
without their headers (`<sstream>`, `printf`, `int64_t`: 4), and libstdc++ choices the draft
leaves open (8: `%OS` without fraction, LWG 4118 character reps, file_clock's epoch, rounding
when parsing, `fractional_width` of ratio<1, 2^62>, `hh_mm_ss` layout, an error message).

## Spec coverage audit (docs/SPEC_COVERAGE.md)
- Part 1 ([library] tables and [version.syn], [support], [concepts], [diagnostics], [mem], [meta],
  [utilities]; 2026-10-07; `tools/spec_audit/part1/run.py`): 2029 declared names (1988 probed by
  name), 313 macros, 192 header checks, 20 shape probes (18 at the audit), on GCC 16.2 and Clang 23.1. `[ptrtag]`
  (P1-01) is implemented since (19 names, probes `ptrtag.cpp`, `ptrtag.pair.cons.cpp`); only its
  constexpr part with non-zero tags is compiler-blocked, so `__cpp_lib_pointer_tag_pair` stays
  undefined. The rest is
  compiler-blocked (reflection, contracts, `is_structural`, ... on Clang; `is_within_lifetime` on
  GCC). Fixed: `pmr::indirect`/`pmr::polymorphic`, `is_applicable` & co. in `<type_traits>`, and
  7 feature-test macros.
- Part 2, [containers] [iterators] [ranges] [algorithms] [strings] (2026-10-07, draft
  `c7015b48`): 6164 declared entities, 5803 with a presence check and 3935 with a shape check,
  all passing on GCC 16.2 and Clang 23.1 (25470 generated checks, `tools/spec_audit/run_probes.py
  --part part2`, plus 86 hand-written constexpr/semantic checks). Found and fixed: 4 feature-test
  macros (`__cpp_lib_view_interface`, `__cpp_lib_hardened_{common_iterator,counted_iterator,
  view_interface}`), 13 unchecked Hardened preconditions of `common_iterator` and
  `counted_iterator`; shuffle and sample with a generator wider than 64 bits (infinite recursion).
  Open: three draft defects.
- Part 3 ([text], [numerics], [time], [input.output], [thread], [exec], Annex D): `docs/SPEC_COVERAGE.md` (part 3); probes and their generator in `tools/spec_audit/part3/`
  (`run.py` re-runs them; draft revision `c7015b485cc3`). 6367 declarations of the synopses: 6247
  present with the specified shape (signature, return type, noexcept, constraints, explicit,
  bases, values) on both compilers, 686 of them probed by name only (exposition-only types in the
  signature), 120 not probed; 2410 constexpr calls, none failing because a function is not
  constexpr (184 GCC / 185 Clang undecided for their sample values); 513 macro checks (the
  [version.syn] values of these headers, the synopses' macros, Annex D, [zombie.names]), with the
  freestanding declarations also compiled with `-ffreestanding`. Fixed by the audit: volatile
  `store_*` of non-lock-free atomics (`ac5c18a`), `stop_token`/`stop_source::operator==` as
  members (`a4a84d6`), constant-evaluated `compare_exchange` of `long double` on Clang (`ab14937`).
  Fixed since (gap fixes): G2 `chrono::parse` in the stream's locale (names, `%c %x %X %r %p`,
  eras and alternative digits, a program's `time_get`; `f648b48` `04a0668` `7988528`), G3 `{:L}`
  through the locale's `num_put` (`eeb9d56`), G4 (POSIX regex subexpressions with back-references
  and large counted repetitions) and G5 (multi-character collating elements; `transform_primary`
  per [re.traits]/7 but for the classic locale, a deliberate divergence; `15fed2e`, `8717356`),
  G6 (`rcu_barrier` inside a scheduled evaluation evaluates what was scheduled before it; after a
  retire in the caller's own region it blocks, a hardened precondition), G7 (the
  `*_at_thread_exit` actions of the thread that calls `exit` or returns from `main`) and G8, the
  completion schedulers and domains of when_all, let and the other adaptors (`25ce008`; 2
  behaviour probes, `exec.when.all#1`, `exec.let#1`, so 6367 declarations and 13237 checks).
  Open: `__cpp_lib_constexpr_exceptions` on Clang (compiler gap), G9/G10 (implementation-defined
  `<filesystem>` root names and tzdb source; none planned).

## Own-suite configurations (runs of 2026-10-05, 2438 tests)
`tools/test --hardened` / `--cxxflags=... --config-name=...` (README, Own tests); the nightly
`full.yml` runs them, and any failure fails the job. The hardened and noexcept rows predate the
senders' tests; execution/, stop_token/ and version/ pass in both (and under ASan+UBSan and
TSan) on both compilers.

Sanitizer runs link libycxx built with the same sanitizers (`build/<cc>-<sanitizers>`, made by
`tools/run-conformance`; DECISIONS §6.8). Runs of 2026-10-06, whole own suite, Clang 23.1:

| Configuration | Result |
|---|---|
| TSan (`-s tsan`, `build/clang-tsan`) | 2695 pass / 0 fail / 39 xfail / 57 unsupported; no ThreadSanitizer report but the one suppressed in `tests/ycxx/tsan.supp` (`atomic/fences`: TSan does not model fences); the concurrency directories clean in 4 more repetitions |
| ASan (`-s asan`, `build/clang-asan`) | 2685 pass / 0 fail / 39 xfail / 67 unsupported |

With the uninstrumented library the TSan run of `execution/` failed 6 tests with 307 reports,
every one a hand-off through `src/hosted/parallel_scheduler.cpp`'s queue (futex mutex) or the
exception reference counts (`src/abi/exception.cpp`), which ThreadSanitizer could not see; with
the instrumented library they are gone. GCC 16.2 with its own `libtsan.so` (built with
libsanitizer by `tools/toolchain/provision --with-sanitizers`), `-s tsan`, `build/gcc-tsan`, whole
own suite (2026-10-06): 2722 pass / 0 fail / 15 xfail / 57 unsupported. GCC's driver links the
shared `libtsan.so`, which defines the global allocation functions, ahead of every input;
libycxx's defaults are weak and a ThreadSanitizer build names their anchors as undefined, so
they serve the program (DECISIONS §6.8), and the tests of libycxx's own `operator new`
(new_handler loop, bad_alloc for impossible sizes, forwarding to a replacement) pass. The
nightly TSan job runs both compilers.

| Configuration | GCC 16.2 | Clang 23.1 |
|---|---|---|
| default (the `precondition/` death tests UNSUPPORTED; 2457 tests, 2026-10-06, with `<execution>`'s senders) | 2391 pass / 0 fail / 12 xfail / 54 unsupported | 2384 pass / 0 fail / 19 xfail / 54 unsupported |
| hardened (`-DYCXX_HARDENED=1`) | 2425 pass / 0 fail / 13 xfail | 2418 pass / 0 fail / 20 xfail |
| noexcept (`-fno-exceptions`; tests `REQUIRES: exceptions` UNSUPPORTED) | 1941 pass / 0 fail / 7 xfail / 490 unsupported | 1941 pass / 0 fail / 7 xfail / 490 unsupported |
| strict includes (`-DYCXX_NO_TRANSITIVE_INCLUDES`, DECISIONS §19; 2026-10-08, 2930 tests) | 2846 pass / 0 fail / 15 xfail / 69 unsupported | 2821 pass / 0 fail / 40 xfail / 69 unsupported |
| `wasm32-wasip1` (`YCXX_PAL=wasi`, `-fno-exceptions`, Clang 23.1 + `wasmtime 48.0.11`; 3027 tests) | — | 2196 pass / 0 fail / 16 xfail / 815 unsupported |
| `wasm32-wasip1` hardened `precondition/` (`-DYCXX_HARDENED=1`, 69 death tests) | — | 67 pass / 0 fail / 0 xfail / 2 unsupported |

Hosted `-fno-exceptions` builds use the PAL and `new_handler` retry for the four nothrow
allocation defaults. They return null when there is no handler and honor ordinary scalar and
array replacements, including when an archive anchor pulls in the default. The Linux allocation
objects passed focused GCC 16.2 and Clang 23 checks in both exception modes. The Mach-O capability
and affected sources were cross-checked with Clang 23 and ld64.lld for arm64. Native Apple
linker and full-suite verification are pending. [#58](https://github.com/yrashk/libycxx/issues/58)

Every expected failure carries its reason in the test (`// XFAIL:` for causes outside the library
and the test, `// XFAIL-COMPILER:` for a missing compiler feature): the draft defect
`char_traits/eof`, the Itanium ABI and GCC handler-recording limits (`except/handler_*`), GCC's
contract detection mode (`contracts/observe`), and on
Clang the features it lacks (constant-evaluation throws, contracts, reflection, builtins).

## Freestanding
`tools/check_freestanding.sh`: every core header, every header with a freestanding subset and
every header of [compliance]'s Table 27 compiles with `-ffreestanding -nostdlib -nostdinc
-fno-exceptions -fno-rtti`; the smoke test (which also uses the freestanding parts of `<cstdlib>`,
`<cstring>`, `<cwchar>`, `<cerrno>`, `<cstdarg>`, `<stdbit.h>`, `<system_error>`) links on
x86_64-unknown-none-elf, riscv64-unknown-elf, wasm32-unknown-unknown and wasm64-unknown-unknown
(Clang; the WebAssembly targets link with `wasm-ld` and run under `wasmtime` when available, #175)
and x86_64 (GCC). Header lists: see `tools/headers.py` (CORE, FREESTANDING_SUBSET,
FREESTANDING_REQUIRED). The C headers' freestanding subsets (DECISIONS §3) need from the
environment only memcpy/memmove/memset/memcmp (as the compilers do) and, when called,
abort/atexit/at_quick_exit/exit/_Exit/quick_exit.
CMake builds the freestanding runtime archive for the compiler's target with
`-DYCXX_FREESTANDING_RUNTIME=ON` and installs it as `ycxx::freestanding`; `tests/cmake/run.sh`
links the smoke program with the installed archive.

## Hosted layers (DECISIONS §18)
`-DYCXX_PAL=none` with `YCXX_HOSTED_LAYERS` builds the hosted library from the integrator's
providers. The layers and their primitives (`include/ycxx/pal.h`) are `abort` (always), `memory`,
`console`, `clock`, `threads`, `random`, `files`, `environment`, `debug` and `clib` (the C
library). `YCXX_PAL=wasi` selects the single-threaded WASI Preview 1 PAL: with `clib` (`wasm32-wasip1`,
`src/pal/wasi/`, defaulting to `abort`, `memory`, `console`, `clock`, `random`, `environment`, `clib`),
or without `clib` (default on `wasm64-wasip1` when no sysroot is configured: raw `wasi_snapshot_preview1`
layers in `src/pal/wasi/raw/` providing `abort`, `memory`, `console`, `clock`, `random`, `environment`,
plus the minimal static CRT `libycxx-wasi-crt.a`). `YCXX_PAL=posix`, the default, is unchanged.

Status of the examples in `examples/hosted-layers` (`tests/cmake/run.sh`, part 11):

| Example | Layers | GCC 16.2 | Clang 23.1 |
|---|---|---|---|
| A, `host/`: a host program with its own heap, console and clock | abort memory console clock | runs | runs |
| B, `limine/`: a bare-metal x86_64 kernel, booted by Limine in QEMU 8.2 (TCG), exceptions included | abort memory console clock | boots, passes | boots, passes |
| C, `files/`: the file streams over the program's own RAM disk | clib memory files | runs | runs |

The absent-layer diagnostics are checked (`absent_*` targets): `std::thread` is a static_assert,
`sleep_for` and `random_device` are link errors naming `ycxx_pal_sleep_until` and
`ycxx_pal_random_open`, and `<fstream>` without `clib` is an `#error`.

Not yet done:

- `<filesystem>` and the time zone database have no primitives (POSIX only).
- `threads`, `files` and `debug` require `clib`: `thread.cpp` uses `<cfenv>`.
- macOS is untested; the CMake test runs part 11 on Linux only.

## macOS (Darwin)
Target: Apple Silicon (arm64) first, x86_64 kept in mind, with Homebrew GCC 16.2 and Clang 23.1
against Apple's SDK and libSystem (`tools/toolchain/provision`, `activate.sh`, `tools/ycxx-cxx`,
`cmake/ycxx-toolchain.cmake`). CI: job `macos` (macos-15, arm64), `tools/test -j3 policy build
freestanding cmake ycxx`; nightly, `full.yml`'s `macos-suites` (libc++'s and libstdc++'s suites,
both compilers). Run on a Mac on 2026-10-08 (macOS 26.6 on Apple M5 Pro, SDK 27.0, Homebrew
GCC 16.2.0, Clang 23.1.2): `tools/test -c gcc -c clang policy build freestanding cmake ycxx`
passes on both compilers (GCC: 2858 passed, 17 XFAIL, 80 UNSUPPORTED; Clang: 2832 passed, 43
XFAIL, 80 UNSUPPORTED), the `cmake` stage with `pkg-config` installed (Homebrew's `pkgconf`; the
moved-installation and `activate.sh --use` steps of `tests/integration/run.sh` need it, as the
CI runners have it). x86_64 is compiled for (Clang `-target x86_64-apple-macos13
-fsyntax-only`), never run.

Ported:
- C-library values core spells out, selected once in `config.hpp` (`YCXX_TARGET_DARWIN`,
  `cfg::darwin`): `errc` and the freestanding `<cerrno>` (BSD numbers, `ENODATA` 96), `FP_NAN` ..
  `FP_SUBNORMAL` (1-5), `FP_ILOGBNAN` (INT_MIN), `math_errhandling` (MATH_ERREXCEPT: that libm
  never sets errno; `cmath_check.cpp` compares the C library's only when it is a constant),
  `mbstate_t` (128 bytes, aligned to 8). The hosted checks against the C headers remain.
- C23 functions libSystem lacks (found by `cmake/ycxx-c-library.cmake`, not assumed), provided by
  the hosted runtime: `strfromd/f/l` (`src/hosted/strfrom.cpp`, on snprintf), `mbrtoc8`/`c8rtomb`,
  and the four char16_t/char32_t conversions (the SDK has no `<uchar.h>`; `src/hosted/uchar.cpp`,
  on mbrtowc/wcrtomb; libycxx's `<uchar.h>` places them in the global namespace),
  `timespec_getres` (`src/hosted/ctime.cpp`, TIME_UTC only, on clock_getres; global through
  libycxx's `<time.h>`). `_PRINTF_NAN_LEN_MAX` is the probe's measurement of libSystem's printf
  (3: it prints every NaN as `nan`). `atexit`/`at_quick_exit` are redeclared noexcept, and the
  const-correct `strchr` ... `wmemchr` pairs are libycxx's at global scope too.
- Static initialization: Mach-O has no init priorities, so `<iostream>` defines an
  `ios_base::Init` per translation unit there (DECISIONS §7); checked on Linux by building with
  `-U__ELF__`.
- ABI runtime: Apple's `<unwind.h>` (LSDA as uintptr_t; no text/data-relative bases, which its
  libunwind aborts in), Clang's Apple arm64 non-unique-RTTI bit (bit 63 of the name pointer),
  Mach-O assembler names in the freestanding `<cstdlib>`. Guards: Apple arm64 code tests bit 0 of
  the guard's first byte, which `__cxa_guard_release` sets. `thread_local` destructors: Clang
  calls `_tlv_atexit` itself; GCC (emulated TLS) calls `__cxa_thread_atexit`, which the PAL maps
  to `_tlv_atexit`. The thread-end actions' sentinel is therefore registered before a thread's
  initial function runs and, for the main thread, in an initializer (DECISIONS §3): with Clang,
  a `pthread_create` thread or the program's own static initialization that constructs a
  thread_local before its first `*_at_thread_exit` call sees that object destroyed after the
  actions. Simulated on Linux by the `*_tlv_bypass` tests.
- PAL: `nl_langinfo_l` from `<xlocale.h>`; address waits on `__ulock_wait`/`__ulock_wake` (they
  were a 50 µs poll); malloc's 16-byte alignment; `is_debugger_present` from sysctl's P_TRACED.
- `std::float128_t` `<cmath>` (GCC): Darwin's libm has no `*f128` functions
  (`cfg::c_math_float128`), so libycxx's soft implementations, which constant evaluation uses,
  compute it at run time too; `rint`/`nearbyint`/`lrint` read the rounding direction through
  `fegetround` (`src/hosted/cmath.cpp`). Checked on Linux by forcing that path (Annex F values,
  the four rounding directions and the inexact flag). libgcc has the binary128 arithmetic.
- `<cinttypes>`: C23's `PRIbN`/`SCNbN` (and LEAST, FAST, MAX, PTR), which Darwin's
  `<inttypes.h>` lacks, with that C library's length modifiers (checked against the types);
  `PRIBN` stay undefined ([cinttypes.syn]/2: only if fprintf supports `%B`).
- GCC -O3 arm64's maybe-uninitialized report in `fp_from_chars.cpp` removed at its source.
- Tests and tools: the whole-program tests re-execute themselves through `_NSGetExecutablePath`;
  `tools/ycxx-cxx` drops `-latomic` where the toolchain has no libatomic (libycxx needs none).

Apple's C++ runtime in the same process: libycxx's `__cxa_*`, `__gxx_personality_v0`, RTTI and
`operator new` come from its static archives and are bound inside the executable (two-level
namespace; the archives precede the implicit `-lSystem`), so system libraries that use Apple's
libc++abi keep theirs: two runtimes coexist, each with its own exception globals and handlers.
An exception thrown by Apple's runtime ("CLNGC++\0") is foreign to libycxx's (catch(...) only).
dyld coalesces exported weak definitions across images, a non-weak one winning: that rebound
libycxx's header-emitted definitions (`std::current_exception`, and with GCC the exception
classes' type_info and members) to libc++'s, and patched libycxx's `operator delete` into the
shared cache. Fixed by hidden visibility (DECISIONS §2): nothing of libycxx is exported, so no
weak-definition binds remain. GCC's fundamental type_info objects are hidden too (the list comes
from a configure-time probe of the compiler): on aarch64-apple-darwin GCC 16.2 emits 300 such
symbols, 150 of which (the SVE, `__bf16`, `__mfp8`, decimal and `_FloatN` forms) Apple's libc++abi
does not export, so tolerating them as "libc++abi's objects" was wrong. On the Mac: `exception`,
`except`, `rtti`, `future` pass on both compilers apart from the documented XFAILs:
`except/handler_pointer_reference{,_exact}` (both), `handler_array_decay`,
`handler_function_pointer` (GCC), `handler_internal_linkage_types` (Clang), and Clang 23's missing
constexpr exceptions (`exception/constexpr_*`, `stdexcept/constexpr_*`);
`linkage/no_exported_library_symbols` passes, and so does `tests/cmake/run.sh`'s visibility test.
The thread-end actions (DECISIONS §3, G7) pass on both compilers, Clang included:
`future/at_thread_exit_by_{exit,main_return,thread_exit}`, `review_at_thread_exit_retry`,
`at_thread_exit_foreign_thread`, `thread/many_at_thread_exit_registrations`,
`linkage/thread_local_at_thread_exit`, `condition_variable/notify_all_at_thread_exit`: the
design's "everything passing" outcome.

Known gaps and platform differences on macOS:
- Darwin's C library predates C23 in places libycxx forwards to it: its printf has neither `%b`
  nor `%B` (macOS 26: `snprintf("%b", 5u)` gives "b"), so own test `cstdio/c23_conversions` fails
  there (a C library gap: libycxx's `<cstdio>` is the C library's printf) and `PRIBN` stay
  undefined ([cinttypes.syn]/2); whether its scanf has `%b` and its `strto*` the `0b` prefix is
  probed by `cinttypes/functions_macros` (a note when missing); its `strftime` `%z` gives the
  local offset for a `gmtime` result (own test `ctime/c23_functions` passes only with `TZ=UTC`,
  as in CI); its `iswctype` with `wctype("...")` may disagree with the `isw*` functions
  beyond ASCII under "C.UTF-8" (`cwctype/classification` notes the C library's disagreements).
- `<stacktrace>`: frames are captured (libSystem's `_Unwind_Backtrace`), but only `dladdr`
  names them (exported symbols only) and there are no file names or lines: the runtime reads ELF
  and DWARF, not Mach-O or dSYM bundles (`ycxx_pal_object_of` reports ENOSYS).
- `<cuchar>` fallback: assumes Darwin's conversion states use at most the first 16 of
  mbstate_t's 128 bytes; `mbsinit` does not see code units still to be delivered. macOS has no
  "C.UTF-8" locale, so the own test checks the UTF-8 forms only where the C library has one.
- Named locales (`src/hosted/locale_named.cpp`): the own tests `locale/named_*`,
  `chrono/parse_named_locale*`, `format/named_locale_L` and `regex/collating_elements` pass on
  both compilers (macOS has no C.UTF-8; a name the machine lacks is UNSUPPORTED). Darwin's
  `LC_TIME` data differs from glibc's in ways the code now reads from strftime rather than
  assumes: ja_JP's D_T_FMT has strftime flags (`"%a %_m/%e %T %Y"`) and its `%b` is not
  ABMON_n; de_DE leaves am/pm and t_fmt_ampm empty, which strftime writes as nothing while
  `nl_langinfo` returns the C locale's `AM`, `PM` and `"%I:%M:%S %p"` for the empty fields, so
  `%p` reads nothing there; collation primary keys are empty. Still unchecked: `catopen` with
  `NL_CAT_LOCALE` may read the global LC_MESSAGES rather than the thread's; the ctype<char> table
  of a UTF-8 locale gives bytes 0x80-0xFF no class (Darwin's `is*_l` would classify them as
  Latin-1); `to_utf8` assumes wchar_t is Unicode only in ISO-8859-1 locales.
- Darwin's `<wchar.h>` includes `<stdio.h>` itself, so `<string>` (which includes it for
  `char_traits<wchar_t>`) provides `EOF` even with `YCXX_NO_TRANSITIVE_INCLUDES`
  (`transitive_includes/strict/string_eof` is `REQUIRES: !darwin`).
- Possible test-environment differences: APFS is case-insensitive by default, `/tmp` and
  `$TMPDIR` lie behind symbolic links (`/private`), `statvfs` block counts are 32-bit; the zoneinfo
  tree has no `tzdata.zi`, so every TZif file counts as a zone and only symbolic links as links
  (should the tree use hard links or copies, `tzdb::links` is empty and `chrono/tzdb` fails).
- GCC on Darwin uses emulated TLS: `thread_local` destructors registered through `_tlv_atexit`
  rely on libSystem running them before emutls frees the thread's storage (key destructor order).
- Linking: CMake repeats the cyclic archive pair `libycxx.a`/`libycxx-abi.a`; Xcode 15's linker
  warns about duplicate libraries (harmless).

## WebAssembly (WASI)
Targets:
- `wasm32-wasip1` hosted (`YCXX_PAL=wasi`, `-fno-exceptions`, with `clib` via `wasi-sysroot` 34.0 and `libclang_rt.builtins.a`),
- `wasm64-wasip1` hosted (`YCXX_PAL=wasi`, `-fno-exceptions`, without `clib` via raw `wasi_snapshot_preview1` PAL layers `abort`, `memory`, `console`, `clock`, `random`, `environment` and `libycxx-wasi-crt.a` — zero external sysroot or compiler-rt archive required),
- freestanding `wasm32-unknown-unknown` and `wasm64-unknown-unknown` (`tools/check_freestanding.sh`),
built with Clang 23.1 and `wasm-ld` (LLD 23.1), validated with `wasm-validate` (`wabt 1.0.36`), and executed under `wasmtime 48.0.11` ([#175](https://github.com/yrashk/libycxx/issues/175)).

How to run:
- `tools/run-conformance ycxx wasm32-wasip1 [subdirs...]` (or `tools/test -c wasm32-wasip1 build ycxx`)
  builds `build/wasm32-wasip1` via `cmake/ycxx-wasm-toolchain.cmake` and runs `tests/ycxx` under
  `wasmtime` (`--dir=. --dir=.::/tmp --env TMPDIR=/tmp`).
- `YCXX_HARDENED=1 tools/run-conformance ycxx wasm32-wasip1 precondition` runs the hardened
  precondition death tests, verifying `wasmtime` exit status `134` with an anchored
  ``wasm trap: wasm `unreachable` instruction executed`` block.
- `tools/test -c wasm64-wasip1 policy build` (or configuring `build/wasm64-wasip1` with
  `cmake/ycxx-wasm-toolchain.cmake` and `-DYCXX_WASM_TARGET=wasm64-wasip1 -DYCXX_PAL=wasi`) builds
  the no-`clib` `wasm64-wasip1` runtime; `tools/check_wasm64.sh` builds, validates every binary
  with `wasm-validate --enable-memory64`, and runs `tests/wasm64/` under both
  `wasmtime -W memory64=y` and default `wasmtime`.

Results:
- `wasm32-wasip1` own suite (3027 tests): 2196 pass / 0 fail / 16 xfail / 815 unsupported
  (default); hardened `precondition/` (69 death tests): 67 pass / 0 fail / 0 xfail / 2 unsupported.
- `wasm64-wasip1` runtime suite (`tools/check_wasm64.sh`, 10/10 checks passing): wrapper queries,
  C smoke (`bin/ycxx-cc`), containers & aligned `operator new`/`delete` & coalescing allocator
  reuse with bounded linear-memory growth, `std::print`/`std::println`/`std::format` (`{:L}`),
  `system_clock`/`steady_clock`, `std::random_device` + large `ycxx_pal_random` reads,
  `std::system_error`/`generic_category`, `std::text_encoding::environment()` (`UTF-8`),
  `<charconv>` (int/float/double/`long double`), 128-bit integer builtins, `<ranges>`/`<optional>`/
  `<variant>`/`<expected>`, RTTI & `dynamic_cast`, global ctor/dtor & `atexit` LIFO lifecycle,
  `main(int, char**)` WASI argv widening, `ycxx_pal_abort` trap (`rc=134`), and absent-layer
  compile errors (`std::thread`, `<iostream>`).

Ported:
- C-library values core spells out, selected once in `config.hpp` (`_YCXX_TARGET_WASI`,
  `cfg::wasi`): WASI preview 1 `errc` / `<cerrno>` numbers, `math_errhandling` (`MATH_ERREXCEPT`),
  `FP_ILOGBNAN` (`INT_MIN`), `mbstate_t` (8 bytes, aligned to 4), 32-bit WebAssembly static-local
  guard word (`cfg::guard_32bit`, false on `wasm64`), and trapping integer division
  (`cfg::integer_division_traps`).
- Per-layer WASI Preview 1 PALs with hidden visibility, `ycxx_pal_single_threaded == 1`,
  single-threaded fallbacks for `threads` and `debug`, and `<ycxx/generated/hosted_layers.hpp>`
  subset validation:
  - `src/pal/wasi/pal{,_memory,_console,_clock,_random,_env}.c` (`_ycxx_clib` on `wasm32-wasip1`);
  - `src/pal/wasi/raw/pal{,_memory,_console,_clock,_random,_env}.c` (no-`clib` raw
    `wasi_snapshot_preview1` imports using 32-bit WASI ABI pointers/structs with static low-memory
    4 KiB bounce buffers for `>= 4 GiB` Memory64 addresses, a coalescing linear-memory free-list
    allocator over `__builtin_wasm_memory_grow`, official WASI errno `0..76` descriptions, and
    `"UTF-8"` encoding via `src/hosted/text_encoding_env.cpp`).
- Minimal reusable raw-WASI CRT (`libycxx-wasi-crt.a` / `ycxx::wasi_crt` from
  `src/pal/wasi/raw/crt_{start,atexit,mem,int128}.c`): `_start` calling `__wasm_call_ctors`,
  WASI `args_sizes_get`/`args_get` pointer widening, weak dispatch for freestanding-mangled and C
  `main` entry points, static LIFO `__cxa_atexit`/`__cxa_finalize`/`atexit`/`quick_exit`,
  `-fno-builtin` memory/string primitives, and 128-bit integer compiler-rt helpers.
- Consumer tooling (`cmake/ycxx-wasm-toolchain.cmake`, `cmake/ycxx-consumer.cmake`,
  `cmake/ycxx-c++.in`): `bin/ycxx-c++`, `bin/ycxx-cc`, `pkg-config` files, `toolchain.cmake`,
  `wasm32-wasip1` `-lc-printscan-long-double` & `CMAKE_CROSSCOMPILING_EMULATOR` probing
  (`_PRINTF_NAN_LEN_MAX == 4`), and no-`clib` `wasm64-wasip1` `-ffreestanding -nostdinc` /
  `-nostdlib -Wl,--entry=_start` wrapper & CMake consumer wiring.
- `binary128` `long double` runtime `<cmath>`: `wasi-libc`'s `*l` libm functions truncate
  `binary128` to `double`, so `cfg::c_math_long_double` is `false` on WASI and `long double`
  runtime `<cmath>` routes through libycxx's soft multiprecision implementations (with out-of-line
  `-O2` runtime dispatch in `src/hosted/cmath.cpp`).
- `<cuchar>` 8-byte `mbstate_t` support in `src/hosted/uchar.cpp` (compact 4-byte tail in bytes
  4..7 for `mbrtoc8`/`c8rtomb`, leaving `wasi-libc`'s 4-byte `mbrtowc` state untouched).
- `<cinttypes>` C23 `PRIb*`/`SCNb*` fallback for WASI (`uint_fast16_t` is `unsigned int`), and
  `<cwchar>` / `<cwctype>` `WEOF` redefined with type `wint_t` (matching C23 7.31.1 / 7.30.1).
- ILP32 fixes: width-matched FNV-1a constants in `<locale>`, 32-bit regex quantifier cap, and
  `-fno-exceptions` ABI runtime (`src/abi/exception_noeh.cpp`).

Known gaps and platform differences on WASI Preview 1:
- Single-threaded, `-fno-exceptions` only (`threads`, `filesystem`, `tzdb`, `debug`/`<stacktrace>`,
  `posix-process`, `shared-libs`, `fenv-rounding`, and C++20 `MODULES:` are absent/unsupported;
  gated via positive capability features in `tests/ycxx/lit.cfg.py`).
- On `wasm64-wasip1` (no `clib` layer until a 64-bit WASI C sysroot and compiler-rt builtins exist):
  `clib`-dependent headers (`<iostream>`, `<fstream>`, `<locale>`, `<regex>`, `<cstdio>`, etc.),
  runtime `float`/`double` `libm` transcendentals, and runtime `long double` soft-fp arithmetic
  (`__*tf*`) are unavailable; core headers, containers, `<format>`, `<print>`, `<chrono>` clocks,
  `<random>`, `<system_error>`, `<text_encoding>`, `<charconv>` (including `long double`), and
  RTTI/`dynamic_cast` all work natively.
- `wasi-sysroot` 34.0 C-library omissions and quirks (`wasm32-wasip1`): `<csetjmp>` and `<csignal>`
  require opt-in emulation flags (`csetjmp`, `csignal` features); `newlocale`/`setlocale` stubs
  accept any non-null locale name (`support/named_locale.hpp` reports non-C locales unsupported on
  WASI, and `clocale/setlocale_localeconv` is `XFAIL: any-wasi`); `printf`/`scanf` lack C23
  `%b`/`%wN` (`cstdio/c23_conversions`), `<stdio.h>` omits `L_tmpnam`
  (`cstdio/stdio_h_global_names`) and `tmpfile` (`print/print_every_kind`, `print/print_stdout`),
  `<time.h>` omits `tzset` (`ctime/c23_functions`); `<math.h>` declares non-standard `pow10`
  (excluded on `__wasi__` in `support/nasty_macros.hpp`).

## Real-world projects (runs of 2026-10-07)
`tools/realworld` (stage `realworld` of `tools/test`; nightly in `full.yml`) builds 19 open-source
projects with GCC 16.2 and Clang 23.1 against libycxx and runs their own test suites; the method,
and how the linkage is proved, are in docs/CUSTOM_STDLIB.md ("Real-world projects"). Every project
below built and passed its tests with both compilers, and every one passed the linkage proof: all
C++ translation units compiled by `tools/ycxx-cxx` with `-nostdinc++` and libycxx's include
directory, no libstdc++/libc++ header in any object's dependencies, no image needing
libstdc++/libc++ or holding one of their symbols, and every image defining libycxx's
`__ycxx_allocation_functions`. The self-test that builds the same program with the toolchain's own
library is rejected on all counts. Test counts are CTest tests (passed / skipped); a CTest test
may be a whole suite (spdlog, libcoro, yaml-cpp: one binary each; taskflow: one per doctest case).

Since DECISIONS §19 (2026-10-08) the projects build without their transitive-include patches:
the 13 projects that had one (Abseil, benchmark, Catch2, doctest, glaze, json, libcoro,
magic_enum, oneTBB, simdjson, spdlog, Taskflow, yaml-cpp) were rebuilt and tested with both
compilers, with the results below.

| project | ref | GCC | Clang | tests passed / skipped, GCC | Clang | notes |
|---|---|---|---|---:|---:|---|
| googletest | v1.18.0 | ok | ok | 63 / 1 | 63 / 0 | `GTEST_HAS_CXXABI_H_` set (it detects `<cxxabi.h>` by vendor macros); with GCC `gtest_dll_test_` not built (hidden visibility, per-image runtime) |
| Abseil | 20260817.0 | ok | ok | 242 / 0 | 242 / 0 | 1 patch (`std::map` is constexpr in C++26); found the `assert` message bug and the GCC ICE |
| benchmark | v1.9.5 | ok | ok | 83 / 2 | 83 / 2 | `cxx11_test` asserts C++11 (pre-c++26) |
| Catch2 | v3.16.0 | ok | ok | 81 / 0 | 81 / 0 | 1 patch (`optional` is a range); thread-safe assertions on |
| CLI11 | v2.7.2 | ok | ok | 82 / 0 | 82 / 0 | 1 patch (`optional` is a range); found the GCC ICE |
| doctest | v2.5.3 | ok | ok | 191 / 3 | 191 / 3 | the DLL/plugin tests rethrow across images (libycxx limitation); found the string I/O link bug |
| EnTT | v4.0.0 | ok | ok | 15 / 0 | 15 / 0 | |
| {fmt} | 12.2.0 | ok | ok | 21 / 0 | 21 / 0 | found the missing `<cxxabi.h>` |
| glaze | v9.0.0 | ok | ok | 145 / 2 | 140 / 9 | CMake 4.1 (uvx); 2 patches (`bfloat16` IEC 559; libstdc++/libc++ type-name spellings); `asio_repe` needs IPv6; GCC: `lib_test` (hidden `extern "C"` entry point); Clang: `inplace_vector_test` (Clang 23 bug), `msgpack`/`cbor` tests (incomplete type in `std::vector`, the project's) |
| GSL | v5.0.1 | ok | ok | 15 / 0 | 15 / 0 | Clang 23's lifetime-safety suggestions off (its `-Weverything -Werror`) |
| nlohmann/json | v3.12.0 | ok | ok | 101 / 0 | 101 / 0 | 2 patches (`__GLIBCXX__`-guarded byte traits; `<ciso646>`) |
| libcoro | v0.16.0 | ok | ok | 1 / 0 | 1 / 0 | one CTest test runs the whole suite; 1 patch (a racy test case under TSan) |
| magic_enum | v0.9.8 | ok | ok | 15 / 0 | 15 / 0 | GCC's three `test_flags` XFAILs removed after all 456 assertions in each binary passed in full CI run 37999401616 |
| oneTBB | v2023.1.0 | ok | ok | 141 / 3 | 141 / 1 | 3 patches (POSIX includes and portability, a per-image terminate handler, its TSan flags with Clang); `test_malloc_new_handler` (per-image new handler); GCC: `test_openmp` (GCC's `<omp.h>` includes libstdc++) |
| range-v3 | 0.12.0 | ok | ok | 234 / 10 | 236 / 6 | 1 patch (C++23 `as_lvalue`); 5 tests not built: libstdc++/libc++ internals recognised (2), pre-C++26 rules (3; 2 of them GCC only) |
| simdjson | v5.0.2 | ok | ok | 153 / 0 | 153 / 0 | 2 patches (amalgamation, benchmarks, `bfloat16`; deprecated `unsigned char` insertion) |
| spdlog | v1.17.0 | ok | ok | 1 / 0 | 1 / 0 | `std::format` back end; one CTest test runs the whole suite |
| Taskflow | v4.1.0 | ok | ok | 2909 / 0 | 2909 / 0 |  |
| yaml-cpp | 0.8.0 | ok | ok | 1 / 0 | 1 / 0 | one CTest test runs the whole suite; 1 patch (its test allocator's `allocate_at_least`) |

Under AddressSanitizer (+LeakSanitizer, Clang, all 19 projects) everything passes with 10 more
skips, all traced to the projects (stacks in the run's logs): leaks on purpose or by mistake
(gmock `AllowLeak`, CLI11 `SetTest` and a `shared_ptr` cycle in `TransformTest`, Abseil
`InlinedVector` losing its allocation when an element copy throws), wrong deallocation sizes
(oneTBB node handles), deliberate over-reads (simdjson's unpadded input), a signal the sanitizer
intercepts (googletest's `KilledBySignal`), and a test allocator that inherits
`std::allocator::allocate_at_least` while replacing `allocate` with `malloc` (yaml-cpp, patched).
Under ThreadSanitizer (Clang: spdlog, taskflow, oneTBB in its own TSan configuration, libcoro,
Abseil) everything passes; found were Catch2 assertions from several threads (spdlog; Catch2 is
now built with thread-safe assertions), a test that checks `coroutine_handle::done()` across
threads ordered by `sleep_for` (libcoro, patched), stdio in a signal handler and a race in
Abseil's `LowLevelAlloc` that the same test shows with libstdc++ (both skipped under TSan).
Nothing in libycxx was reported by either sanitizer.

What the projects found in libycxx (each fixed with an own test):
- `<cxxabi.h>` was missing (`abi::__cxa_demangle`, used by googletest, fmt and others to name
  types); added with the Itanium ABI's `__cxa_demangle` (`rtti/cxa_demangle`).
- The string inserters, extractors and `getline` were not defined out of line for `char` and
  `wchar_t`, so a program that declared them through `<string>` alone and called them from a
  translation unit that never instantiated them failed to link (doctest with Clang;
  `string/string_io_declaring_headers_only`).
- A failed `assert` cut its diagnostic at 512 bytes, so after a long function name the asserted
  expression was lost ([assertions.assert]/2.3; Abseil's death tests;
  `cassert/assert_long_function_name`).
- A GCC 16 crash (Known compiler gaps) on arrays of aggregates holding containers, as in
  table-driven tests (Abseil, CLI11), is now worked around in the containers.

What the projects needed from themselves (patches, each with its category and reason in
`tests/realworld/<name>/patches/`) is mostly not about the standard:
- headers that libstdc++ and libc++ include from one another (`errno`/`E*` after `<string>`,
  `<system_error>` or `<mutex>`, `std::abort` after `<string>` or `<memory>`, `isspace` after
  `<string>` or `<iostream>`, `std::ostream` after `<string>`, `std::min`/`std::copy`/`std::equal`
  after `<vector>`, `<string>` or `<string_view>`, `unordered_map` after `<functional>`): no
  longer patched, libycxx's headers provide them by default (DECISIONS §19; 12 patches of 11
  projects dropped, and the include parts of json's and oneTBB's). Still patched: POSIX names (`PATH_MAX`, pthread, `cpu_set_t`; oneTBB), which
  libycxx's headers never include;
- rules older than C++26: `std::optional` is a range (Catch2, CLI11 printers), `<ciso646>` is
  gone (json's doctest), `unsigned char` stream insertion is deprecated (simdjson), `std::map` is
  constexpr (Abseil), `==` between arrays removed (range-v3, skipped);
- recognising the library by its macros or its internals: `__GLIBCXX__` (json's byte traits,
  glaze), `GTEST_HAS_CXXABI_H_`, oneTBB's `uncaught_exceptions` detection, range-v3's
  `iterator_traits` and contiguous-iterator detection (skipped), type names as libstdc++ or
  libc++ spell them (glaze);
- `bfloat16_t` assumed IEC 559 (glaze, simdjson; the draft's Note excludes it, libycxx reports
  `is_iec559 == false`).

Limitations of libycxx's design that tests met (Known limitations, below): each image that
links libycxx has its own runtime state, so a terminate or new handler, `throw;` and
`current_exception` do not cross shared libraries (doctest's DLL/plugin tests, oneTBB's
new-handler test, googletest's `gtest_dll_test_` with GCC), and GCC hides an `extern "C"`
function whose signature names a library type unless the project marks it for export (glaze
`lib_test` with GCC).

Compiler bugs met, with reproducers in the project's `repro/`: GCC 16's crash in
`cxx_eval_indirect_ref` (worked around, Known compiler gaps); Clang 23 rejecting `return *opt;` for a
temporary `std::optional<T&>` as dangling (glaze `inplace_vector_test`, Clang only); GCC 16's
`<omp.h>` including libstdc++'s internal `<bits/new_throw.h>` (oneTBB `test_openmp`, GCC only).

Tried and not kept: toml++ (its tests build with Meson only; its CMake builds examples) and
mp-units (not pursued after a first look at its Conan-oriented test setup).

Runtimes (this host, -j4): GCC about 60 minutes for all 19 (glaze 10-18 minutes of build, Abseil
7, oneTBB 9 plus 3 of tests), Clang about 65; ASan about 90 minutes, TSan about 45 for its five
projects. With `--clean` (each project's build tree removed after its run), the peak is the largest
build tree, glaze's 2.7 GB, plus the 0.4 GB of sources and the installed dependencies.

## Reference runs against libstdc++
`YCXX_STDLIB=libstdcxx tools/run-conformance ycxx gcc|clang` runs the own suite against GCC 16's
libstdc++. `tests/ycxx/REFERENCE.md` lists every failure: libstdc++ bugs (e.g. `variant::swap`
with a valueless operand, `numeric_limits<bool>::traps`, `function_ref` assignment), C++26 parts
libstdc++ 16 lacks, GCC/Clang differences, C-header gaps and ABI limits. No failure was traced to
a defect in a test.

## Known compiler gaps and bugs
- On compilers without `[[__gnu__::__may_alias__]]`, `<atomic>` diagnoses lock-free operations
  and lock-free queries for types whose selected integer access type is incompatible under
  [basic.lval]. For example, the lock-free backend for a four-byte aggregate accesses it
  through an `unsigned int`. Lock-based atomics and compatible lock-free accesses remain
  available. The `ATOMIC_*_LOCK_FREE` macros expose the compiler's target lock-free constants
  (DECISIONS §5).
- Neither GCC 16.2 nor Clang 23.1 can set bits of a pointer during constant evaluation (no
  pointer-tagging builtin; `reinterpret_cast`, `bit_cast` of pointers, arithmetic outside an
  object or on a null pointer, and reading the other member of a pointer/integer union are all
  rejected; Clang's `__builtin_align_down` only aligns). So `pointer_tag_pair` stores only the tag
  0 in constant evaluation ([ptrtag.pair.cons]/2: "Constant When: Preconditions are met"), and
  `__cpp_lib_pointer_tag_pair` is not defined (DECISIONS §9; `ptrtag/constexpr_nonzero_tag`
  XFAIL, audit P1-01).
- Clang 23 rejects `return *opt;` where `opt` is a temporary `std::optional<int&>` ("returning
  reference to local temporary object"), though the reference names the referred-to object, not
  the optional; the same with libstdc++ (`tests/realworld/glaze/repro/clang23_optional_ref_dangling.cpp`;
  glaze's `inplace_vector_test` is not built with Clang).
- GCC 16.2's `<omp.h>` includes libstdc++'s internal `<bits/new_throw.h>`, so OpenMP code cannot
  include it with another C++ library (oneTBB's `test_openmp` is not built with GCC).
- GCC 16.2 at -O1 and above: an internal compiler error in `cxx_eval_indirect_ref`
  (constexpr.cc:7530) when it constant-folds an array of aggregates whose members are containers
  of different allocator types built with the default allocator argument
  (`struct { std::string in; std::vector<std::string> out; } a[] = {{"", {""}}};`, the shape of
  table-driven tests: Abseil's `str_split_test`, CLI11's `TransformTest`). GCC binds the default
  argument to the other member's allocator temporary and crashes reading it. Worked around:
  `vector`, `vector<bool>`, `deque` and `basic_string` copy an empty, trivially copyable
  allocator by value-initializing it (`__alloc_copy`, the same value without the read), and
  `vector`'s initializer-list constructor is two overloads. Reproducer without the workaround:
  `tests/realworld/cli11/repro/gcc16_ice_default_allocator_standalone.cpp`; own test
  `vector/aggregate_array_default_allocator` (-O1).
- GCC 16.2, at every optimization level: the constant evaluation of `__builtin_memchr`,
  `__builtin_memcmp`, `__builtin_strchr` and `__builtin_strcmp` on a pointer into a string
  literal at an offset counts the offset twice (`__builtin_memchr("abcabcab" + 3, 'c', 5)` is
  the literal + 8; `__builtin_strlen` is right; reproduced without libycxx). GCC also folds the
  `if !consteval` branch of a constexpr function called with constant arguments outside a
  manifestly constant-evaluated context, so `string_view("abcabcab").find('c', 3)` was 8 at run
  time (the nightly's -O2 job, `string_view/find`). Worked around: `char_traits<char>::find` and
  `compare` and the byte `find` of the algorithms call the builtins through non-constexpr inline
  functions (`ycxx/core/mem_builtins.hpp`), which the constant evaluator does not fold; own test
  `string_view/find_folded_offset`.
- GCC 16.2, on targets where `long double` has `double`'s representation (macOS arm64): an
  internal compiler error in `compare_ics` (call.cc:12857) when overload resolution compares a
  conversion to `long double` with one to `_Float64` from an alias of `double` (issue #1:
  `cp_compare_floating_point_conversion_ranks` compares the standard types without stripping
  aliases; reproduced without libycxx). Through libycxx it took an argument of an alias type
  (`std::vector<double>::value_type`) and a call that GCC resolves taking the candidates in
  reverse declaration order: the global `abs` (`abs(a[0])`, HiGHS) or `using std::sqrt;` in a
  function. Worked around: `abs` and every `<cmath>` function declare the `double` overload
  between the `long double` and `_Float64` ones, so it is always the best candidate before those
  two would be compared; own test `cmath/double_alias_overloads_gcc_ice`.
- GCC 16.2 at -O2 (C and C++; not -O1, not with `-fno-ipa-modref` or `-fno-tree-pta`, not
  Clang) folds `f == a + 4` to false where `f` is the pointer a non-inlined function returns after
  walking from `a` to `a + 4`, one past the end of the array `a` (a local or from `new[]`),
  although `f - a` is 4: `__attribute__((noinline)) int* fill(int* p, int* e) { for (; p != e; ++p) *p = 1; return
  p; }` and `int a[4]; fill(a, a + 4) == a + 4` is 0. The nightly's -O2 job met it in
  `memory/ranges_uninitialized_parallel` (the returned end iterator of
  `ranges::uninitialized_default_construct`), which now checks the distance. Not worked around in
  the library: any function returning such a pointer is affected. libstdc++'s
  `uninitialized_fill/constrained.cc` previously failed this way with GCC on macOS; it passed
  the 2026-10-09 nightly, so its expected-failure entry is removed. The reduced compiler bug
  still depends on which functions GCC inlines.
- GCC 16.2 assumes by default (`-fassume-sane-operators-new-delete`) that the replaceable global
  allocation and deallocation functions neither read nor change global state their callers see;
  a program's replacements may ([replacement.functions]). At -O2 a counter a replacement
  increments reads as unchanged after the new-expression (the nightly's -O2 job,
  `new/class_aligned_lookup`, `memory/shared_ptr_ctor_exception`). Own tests that count such calls
  keep the shared state volatile, and pass the result of a new-expression through `unelided`
  (`check.hpp`) where the allocation could be omitted ([expr.new]/14, which both compilers do).
- GCC 16.2, modules (`-fmodules`): one translation unit cannot both #include a standard header
  and `import std;`. Importing after an #include of some of the headers fails to read the module
  ("failed to read compiled module cluster N: Bad file data"; reduced: a module whose global
  module fragment has `<vector>` and `<string>`, imported after `#include <vector>`); an #include
  after the import redefines what the module made reachable ("redefinition of ...": textual
  merging after an import is not implemented, gcc.info "C++ Modules", reproduced without
  libycxx). Own tests `modules/include_then_import`, `modules/import_then_include` are XFAIL on
  GCC; separate translation units mix freely (`modules/mixed_translation_units`). Clang handles
  both orders. libycxx's own module units that need both are rewritten for GCC to include std's
  headers instead of importing it (DECISIONS §21).
- GCC 16.2, modules: a declaration of the C library's that a program redeclares differently
  before `import std;` (`extern "C" void abort();` without `noexcept`, as
  `tests/ycxx/support/check.hpp` does) is rejected ("conflicting 'noexcept' specifier for imported
  declaration"); module tests use `module_check.hpp`.
- GCC 16.2, modules and reflection: the CMI of `std` records the `-freflection` setting it was
  built with. Built without it, `std::meta` is empty for every importer, whether or not the
  importer has `-freflection` ("'nonstatic_data_members_of' is not a member of 'std::meta'");
  built with it, an importer compiled without `-freflection` is an internal compiler error
  (segmentation fault) at its first use of the module, even of `std::vector`. libycxx's tools
  keep the two alike (`YCXX_MODULES_REFLECTION`, `tools/ycxx-modules`, `tools/ycxx-cxx`;
  docs/USAGE.md, "Modules"); own test `modules/import_std_reflection`.
- GCC 16.2, modules: an internal compiler error (`tsubst_expr`) in an importer when a
  requires-parameter appears in a template argument inside a requires-expression (nested, simple
  or type requirement), as in the draft's `unstoppable_token`
  (`requires bool_constant<(!tok.stop_possible())>::value`), so every `std::execution` algorithm
  that checks it (`when_all`, `parallel_scheduler`, `counting_scope`, `task`) failed through
  `import std;`. Worked around: the concept uses a declared-only `const Token` object of unknown
  value instead (COMPILER-BUG(gcc) in `stop_token.hpp`; own test
  `modules/import_std_unstoppable_token_gcc_ice`; #4).
- GCC 16.2: no `__builtin_is_within_lifetime`, so `std::is_within_lifetime` is unavailable on GCC
  (constraint, probed in-language). Consequence: `std::start_lifetime` cannot detect an
  already-live object in constant evaluation on GCC, so it re-begins its lifetime and loses
  the values (own test `memory/start_lifetime`, XFAIL on GCC).
- Clang 23.1: no reflection (P2996) and no `__builtin_is_structural`, so `<meta>` is empty and
  `std::is_structural` is not declared (own tests `meta/*` XFAIL on Clang).
- GCC 16.2: `is_applicable_type`, `is_nothrow_applicable_type` and `apply_result` are not
  metafunctions ("unknown metafunction"); the library implements them through `substitute`.
- GCC 16.2, reflection: the `tuple_size`, `tuple_element` and `variant_alternative`
  metafunctions instantiate their class template, so `tuple_size(^^int)` ("couldn't instantiate
  'std::tuple_size<int>'") and `variant_alternative(5, ^^variant<int, long>)` (the Mandates'
  static_assert) are compile errors instead of throwing `meta::exception`
  ([meta.reflection.traits]/3.1); own test `meta/reflection_traits_errors` is XFAIL on GCC.
  `__has_unique_object_representations(decltype(^^int))` is an internal compiler error (in
  `type_has_unique_obj_representations`, cp/tree.cc:5150), so
  `has_unique_object_representations_v<meta::info>` cannot be evaluated.
- Clang 23.1: no `__builtin_is_corresponding_member` or
  `__builtin_is_pointer_interconvertible_with_class`.
- Clang 23.1: `std::optional<Inner>` declared as a member of the class enclosing `Inner`, where
  `Inner` has default member initializers, leaves `Inner` non-default-constructible for
  `optional::emplace()` even after the enclosing class completes (libc++ test
  `empty_in_place_t_does_not_clobber`). Investigation time-boxed; trigger not yet isolated.
- Clang 23.1: `tuple<X>` where `X` is constructible from `const tuple<X>&&` gives "satisfaction of
  constraint depends on itself" (libc++ `convert_const_move`); GCC accepts.
- GCC 16.2: `Pack...[I]` inside a pack expansion over an empty `I` is diagnosed ("cannot index an
  empty pack") although nothing is instantiated; `bind` uses `tuple_element_t` instead.
- GCC 16.2: `static constexpr decltype(auto) v = (X);` with a class-type template parameter
  object `X` deduces `const T` instead of `const T&`; constant_wrapper spells the type out.
- GCC 16.2: a default template argument `decltype(X)` is computed from the substituted
  expression when `X` is given a dependent expression (`L::value ->* R::value` gives
  `constant_wrapper<9, const int>`); constant_wrapper's default is `remove_cvref_t<decltype(X)>`.
- Clang 23.1: the address of an explicit-object member function cannot be a template argument
  ("must explicitly qualify name of member function"); own test
  `functional/function_ref_cw_explicit_object` is XFAIL on Clang.
- GCC 16.2: `requires (void* p) { delete p; }` is satisfied (deleting `void*` is only a
  warning), so `shared_ptr<void>` is constructible from `void*` alone although
  [util.smartptr.shared.const]/3 requires `delete p` to be well-formed; own test
  `memory/shared_ptr_void_pointer` is XFAIL on GCC.
- GCC 16.2: `PR31384` (conversion function vs converting constructor in direct-init of `tuple`)
  resolves differently from Clang; the libc++ expectation matches Clang.

- GCC 16.2: value-initializing a class whose implicit default constructor is not trivial and
  that has a `const` member of an empty class type without a default member initializer is
  rejected ("uninitialized const member"), although an empty class is const-default-constructible
  ([dcl.init.general]/8); reduced: `struct E {}; struct V { V() {} }; struct S { const E e; V v;
  }; auto s = S();`. Clang accepts. `execution::prop` avoids the pattern (own test
  `execution/prop_env_construction`).
- Clang 23.1: no exceptions during constant evaluation (P3068). A sender's consteval
  `get_completion_signatures` that throws is just not a constant expression there, so which
  exception it threw cannot be told: without an environment such a sender counts as dependent
  even when it throws something other than `dependent_sender_error` ([exec.getcomplsigs]/3.1,
  [exec.snd.concepts]), and a library check-types' exception cannot be caught (DECISIONS §17);
  own test `execution/get_completion_signatures_throws` is XFAIL on Clang.
- GCC 16.2 and Clang 23.1: neither implements [expr.new]/20.2 (retrying the allocation
  function lookup with an added `align_val_t` argument for an over-aligned type); own test
  `new/class_aligned_lookup_added_alignment` is XFAIL on both.
- GCC 16.2: a `&&`/`const&&`-qualified member coroutine gets `S&` as the object parameter type
  for `coroutine_traits`; own test `coroutine/traits_object_parameter_rvalue` is XFAIL on GCC.
- Clang 23.1: copy-list-initialization `f({T()})` with candidates `f(X)` (X(T)) and
  `f(atomic_ref<T>)` (explicit, deleted `atomic_ref(T&&)`) picks `f(X)`; GCC (and the libstdc++
  test 29_atomics/atomic_ref/ctor) treat the explicit constructor as a candidate and find the call
  ambiguous ([over.match.list]).

- Clang 23.1 (also Apple clang 21) on Darwin: an `inline thread_local` variable with dynamic
  initialization and hidden visibility (from `-fvisibility=hidden` or from its type's visibility,
  so every such variable of a libycxx class type, DECISIONS §2) gets its TLS init function
  `_ZTH<name>` as a strong private external symbol: the IR has a `linkonce_odr hidden alias` to the
  TU's `__tls_init`, which the Mach-O backend emits without the weak bit (with default visibility
  it is a local symbol; ELF targets emit it weak). Two TUs defining the variable fail to link with
  "duplicate symbol 'thread-local initialization routine for ...'". GCC 16.2 (weak `_ZTH`) links.
  Repro without libycxx: `s.h`: `struct S { S(); int v; }; inline thread_local S t;`; `a.cpp`:
  `#include "s.h"` `S::S() : v(1) {} int* f() { return &t.v; }`; `b.cpp`: `#include "s.h"`
  `int* f(); int main() { return f() != &t.v; }`; `clang++ -fvisibility=hidden a.cpp b.cpp`.
  Own test `linkage/odr_inline_entities` is XFAIL on Clang on Darwin (`XFAIL: clang-darwin`).
- Clang 23.1: the type_info name string of a class with internal linkage is emitted without the
  leading `*` (GCC emits `*N12_GLOBAL__N_1...`) that tells the Itanium runtime to compare
  type_info objects by address, so same-named unnamed-namespace classes of different translation
  units compare equal and match each other's handlers (with libstdc++ too); own test
  `except/handler_internal_linkage_types` is XFAIL on Clang.

## Deliberate omissions
Removed features are not implemented (`auto_ptr`, `result_of`, `is_literal_type`,
`random_shuffle`, `<strstream>`, `<codecvt>`/`wstring_convert`, the `shared_ptr` atomic free
functions, ...; `removed` in `tests/SKIPPED.md`).

## Annex D (deprecated features)
Every deprecated library feature the current draft still specifies (Annex D, [depr]) is provided,
and every Annex D entity carries `[[deprecated("...")]]` with a short hint where the language
allows the attribute (DECISIONS §6); own tests `depr/` check each one (`-Werror=deprecated-
declarations`) and that the non-deprecated neighbours stay silent:
[depr.numeric.limits.has.denorm] `float_denorm_style` and its enumerators, `has_denorm`,
`has_denorm_loss`; [depr.cerrno] the `errc` enumerators `no_message_available`,
`no_stream_resources`, `not_a_stream`, `stream_timeout`; [depr.meta.types] `is_trivial(_v)`,
`is_pod(_v)`, `aligned_storage(_t)`, `aligned_union(_t)` (`type_traits_depr.hpp`); [depr.relops]
`std::rel_ops`; [depr.tuple] and [depr.variant] `tuple_size`/`tuple_element`/`variant_size`/
`variant_alternative` of `volatile` and `const volatile` T; [depr.vector.bool.swap] static
`vector<bool>::swap(reference, reference)`; [depr.iterator] `std::iterator`; [depr.move.iter.elem]
`move_iterator::operator->`; [depr.locale.category] `codecvt` and `codecvt_byname` for
char16_t/char32_t with char/char8_t; [depr.format.arg] `visit_format_arg`; [depr.ctime]
`asctime`/`ctime` (`<ctime>` redeclares the C library's functions with the attribute, so
`::asctime` after `<ctime>` warns too, as in C23); [depr.fs.path.factory] `u8path`,
[depr.fs.path.obs] `path::string()`/`generic_string()`; [depr.atomics] `memory_order::consume`,
`memory_order_consume`, `kill_dependency`, `atomic_init`, and the volatile members of `atomic<T>`
for a T that is not always lock-free (each is a separate, deprecated overload constrained on
`!is_always_lock_free`; the lock-free ones are not deprecated; the volatile `store_key` members are
constrained on `is_always_lock_free` as [atomics.types.int] requires). The volatile non-member
functions ([atomics.nonmembers]: they call the member) are split the same way, so
`atomic_load(volatile atomic<Big>*)` warns too; [depr.istream.extractors]/
[depr.ostream.inserters] the `signed char`/`unsigned char` stream operators.
Not marked, because the attribute cannot apply to a macro: `FLT_HAS_SUBNORM`, `DBL_HAS_SUBNORM`,
`LDBL_HAS_SUBNORM`, `DECIMAL_DIG` ([depr.c.macros], `<cfloat>`), `INFINITY`/`NAN` from `<cmath>`,
`__bool_true_false_are_defined` (the compiler's `<stdbool.h>`), `ENODATA`/`ENOSR`/`ENOSTR`/
`ETIME` ([depr.cerrno], `<cerrno>`) and `ATOMIC_VAR_INIT` ([depr.atomics.types.operations]).
Compiler gap: GCC 16.2 ignores `[[deprecated]]` on a class template partial specialization (Clang
23.1 honours it). The `volatile` forms of `tuple_size`/`tuple_element`/`variant_size`/
`variant_alternative` therefore also mark their `value`/`type` member: on GCC a direct
`tuple_size<volatile T>::value` warns, but `tuple_size_v<volatile T>`/`tuple_element_t<I,
volatile T>` (which name the member inside the library's system header) do not.
libc++'s `*.deprecated.verify.cpp` tests check only warnings and are reported unsupported by the
harness (`infrastructure`). Formerly skipped as `deprecated`, now run: libc++ 21 of 22 pass (both
compilers; `visit_format_arg.pass.cpp` needs `EOF` from `constexpr_char_traits.h`); libstdc++ 0 ->
28 pass (both); the rest are reclassified (`removed`, `pre-c++26`, `extension`,
`implementation-specific`) in the skip lists.

## Deliberate divergences
- `expected<T, E>`: `operator==(const expected&, const T2&)` deduces its left operand (it must be
  the expected or derived from it). With the draft's literal `const expected&` parameter, a
  constraint check such as `int == pair<int, expected<int, int>>` found through ADL re-enters
  itself. The cost is that a type which only *converts* to `const expected&` is no longer
  accepted on the left.

- `to_chars(fixed)` without precision prints an integer value whose spacing is 2 or more exactly
  (e.g. `1e300` as its 301 exact digits). Where the rounding interval reaches below 10^(L-1)
  (L the value's digit count), L-1 nines would also round-trip and be one character shorter,
  which [charconv.to.chars]/2 read literally prefers; MSVC prints the exact value too, and
  libc++'s MSVC-derived tests expect it.
- `to_chars(general)` without precision is the shortest %g output over all precisions P (the
  draft's "smallest number of characters"; own test `to_chars_float_general_shortest`). MSVC,
  and libc++'s MSVC-derived tests, decide the style with P = 6 (`1234000` vs `1.234e+06`).
- The plain `to_chars` follows P3505 ([charconv.to.chars]/7: f for 10^-4 <= |v| < 10^U);
  libc++'s and libstdc++'s tests still encode the C++17 shortest-of-f-and-e rule, and
  libstdc++'s `to_chars/version.cc` expects `__cpp_lib_to_chars` 202306L, not 202606L.
- `num_get` into an unsigned type converts a negative field as strtoull does
  ([facet.num.get.virtuals] Stage 3): "-1" is ULLONG_MAX, so `unsigned int`/`unsigned short`
  get their maximum and failbit, a 64-bit type ULLONG_MAX without failbit. libc++'s tests negate
  in val's type (UINT_MAX without failbit); libstdc++ reads "-4294967295" as 1.
- Floating-point `from_chars` leaves the value unmodified on `result_out_of_range` (overflow, or a
  nonzero value that rounds to zero), as the draft says; MSVC stores +-inf or +-0.
- `<regex>` ECMAScript follows ECMA-262 where libc++'s tests expect otherwise: `\a` is an
  identity escape ([re.grammar]/3: "SourceCharacter but not c"), a back-reference may precede its
  group, and `(a*)*` leaves group 1 unmatched after a rejected empty iteration. Under
  `match_prev_avail`, `^` matches at `first` only in multiline mode after a line terminator (the
  previous character exists, so `first` is not the beginning of the input), which keeps
  regex_iterator from matching `^a` at every position. Details in `tests/libcxx/skip.txt`.
- `<regex>` `regex_traits::transform_primary` with the classic locale's collate facet returns the
  whole sort key (a copy of the string: code point order, each character its own equivalence
  class) where the letter of [re.traits]/7 returns an empty string (the facet is `collate<charT>`,
  not a `collate_byname`), which would make every `[[=x=]]` invalid in the default locale
  ([re.grammar]/10). Portable code relies on `[[=a=]]` working there, and libc++ and libstdc++
  both make it work; see "Draft issues noticed" and DECISIONS §3. Facets whose key form is unknown
  (a user's own collate, Darwin's collate_byname) still give an empty key.
- `num_put::do_put(bool)` with `boolalpha` pads the name to `width()` (and resets the width) as
  the other conversions do; [facet.num.put.virtuals]/6 read literally inserts the name unpadded.
  libc++ and libstdc++ pad, and their tests expect it. Likewise a character-sequence inserter
  whose output fails sets `badbit` (as `write()` and the arithmetic inserters do), where
  [ostream.formatted.reqmts]/1 says `failbit`; `fail()` is true either way.
- x87 `long double` `%a`: normal values print with a leading 1 (`1.8p+0`), subnormal ones as the
  C library does (`0x0.000000000000001p-16385` is the smallest), so that both forms agree there.

## Known limitations and draft defects
- `list`, `map`, `multimap`, `set`, `multiset` cannot be `constexpr` variables (`constexpr
  std::set<int> s;` is rejected: "must have constant destruction"); they are constant-initialized
  at namespace scope (`constinit` works) and usable in constant evaluation. `end()` stays the same
  from construction on ([associative.reqmts.general]/175, [list.modifiers]/2; issue #5) without
  the constructors setting anything up. At run time the header (sentinel) is a member; during
  constant evaluation it is allocated by the first member that needs it, `end()` included, so the
  pointer to it is `mutable`, and the destructor reads it. An embedded header in constant
  evaluation would need none of this, but GCC 16 mis-evaluates pointers from the nodes into it
  when the container is returned from a function (`return std::list<int>{1, 2, 3};`).
- UBSan's vptr check (`-fsanitize=vptr`, part of GCC's `-fsanitize=undefined`) is not available:
  its runtime inspects type_info objects through the `__dynamic_cast` of the C++ runtime it was
  built against (libstdc++ or libc++abi), which libycxx's ABI runtime cannot serve. The
  wrappers, `ycxx::ycxx` and the instrumented builds turn it off (`-fno-sanitize=vptr`); every
  other UBSan check runs (DECISIONS §6.8).
- Reserved names (DECISIONS §2): the headers spell every name of their own as a reserved
  identifier, so a program may `#define` any name the standard library does not declare
  (`tests/ycxx/conformance/nasty_macros*`, 5874 such macros; `tools/uglify.py --check` in the
  policy stage). The standard names come from the draft's index of library names (a snapshot,
  `tools/uglify.py --fetch-index`), the std modules' export lists and a hand-kept list of the
  names the index misses (`tools/data/uglify/allowed.txt`); a standard name missing from all
  three is renamed, harmlessly. Not covered: 17 names that glibc's own headers break on when
  they are macros (`f`, `l`, `y0`, `link`, ...; `tools/data/uglify/nasty-macros.txt`). The PAL
  (`ycxx_pal_*`) and the allocation table (`__ycxx_allocation_functions`) changed their
  symbol names; a port's PAL implements the reserved names.
- Modules (`import std;`, `import std.compat;`; DECISIONS §16): built per project from
  `modules/*.cppm` (CMake `ycxx::modules`, `tools/ycxx-modules`), never shipped as BMIs. CMake's
  `CMAKE_CXX_MODULE_STD` is not supported (needs CMake >= 3.30, and would build the toolchain's
  library's module; CMake here is 3.28). The export lists are generated on Linux/glibc; on Darwin
  the modules are untested (std.compat's global C names may differ there). The implementation's
  inline namespace `std::ranges::__cpo` (and `std::__cpo`) is visible to importers (the CPOs must be
  exported from it, DECISIONS §16). GCC: see known compiler gaps (no #include and import of the
  library in one translation unit). `<bits/stdc++.h>` exists (every header) because GCC's
  `-fmodules` looks it up for every standard #include.
- `submdspan` of a `layout_stride` (or non-unit-stride) mapping: [mdspan.sub.map.common]/6 builds
  a `layout_stride::mapping` whose strides need not meet [mdspan.layout.stride.cons]/4.3, although
  the layout is unique: that condition is sufficient, not necessary, despite its Note (extents
  {2, 4} with strides {6, 9}, the slice `extent_slice{0, 2, 3}, full_extent` of {4, 4} with
  {2, 9}, is unique and fails it). libycxx constructs submdspan results without that check (the
  other preconditions are still checked in hardened builds); a draft defect to report.
- Hidden visibility (DECISIONS §2), static mode (shared mode: "Shared library" above, where
  the warning, the hiding of functions and the per-image runtime state below do not apply between
  shared-mode images): a program or shared library exports none of libycxx's
  symbols; its images share their default allocation functions through the allocation table
  `ycxx_allocation_functions` (DECISIONS §2), kept in a program by link options the CMake
  package and `tools/ycxx-cxx` add (`-u`, and `--export-dynamic-symbol` on ELF); other build
  systems add them themselves (`<build>/ycxx-link-options` lists them). Without them, a program
  that references no default allocation function lacks the table, and its replacements do not
  reach the libycxx shared libraries it loads. **GCC warns** (`-Wattributes`: "'S' declared with greater visibility than the type of
  its field" / "than its base") for every program class outside libycxx's namespaces with a
  member or base of a library class type (`struct S { std::string s; };`, a class derived from
  `std::runtime_error`); GCC has no way to hide a class's members and type_info without hiding
  its type. The CMake package and `tools/ycxx-cxx` pass `-Wno-attributes` to GCC; other build
  systems add it themselves. Clang does not warn. **GCC also hides every function of a program
  whose signature names a library type** (a parameter, the return type, a pointer to one:
  `std::string f(const char*)`, `void g(const std::string&)`, also `extern "C"` functions: a
  plugin's entry point that returns a `std::shared_ptr`), unless the function is declared
  `[[gnu::visibility("default")]]` itself: GCC constrains a declaration's visibility by its
  type's, and Clang does not (checked with GCC 16.2 and Clang 23.1, also with a plain
  `namespace [[gnu::visibility("hidden")]] N { struct X {}; }`). So a C++ shared library built
  with GCC against libycxx exports only what it marks for export, as if built with
  `-fvisibility=hidden`; libraries that do (export macros, as GoogleTest's `GTEST_API_`, doctest's
  `DOCTEST_INTERFACE`, {fmt}'s `FMT_API`) work, and a program or test that calls a shared
  library's unmarked internals does not link (real-world projects: GoogleTest's
  `gtest_dll_test_`). Images that each link
  libycxx have separate runtimes: exceptions cross between them, but `uncaught_exceptions()` in
  one does not count the other's exception while it unwinds through its frames, a handler's
  `throw;` or `std::current_exception()` in another image than the handler's sees no exception
  (`std::terminate`: doctest's exception translators, registered by a program and called by the
  runner in its shared library, real-world projects), and each has its
  own `generic_category()`/`system_category()` objects, so an `error_code` made in one compares
  unequal to an `errc` or category of the other (`value()` and `category().name()` agree).
  The same holds for the other library singletons (`locate_zone` results, the default memory
  resources) and handlers: `std::set_terminate` and `std::set_new_handler` in the program do not
  reach a shared library's `std::terminate` or `std::get_new_handler()` (real-world projects:
  oneTBB's `terminate_on_exception` test and `libtbbmalloc_proxy.so`'s `operator new`), and a program's replacement `operator new`/`delete` replaces the program's own:
  allocations made inside a shared library that links libycxx use that library's copy (both reach
  `malloc`/`free`, so objects may still be deleted in the other image).
- C library wrappers: `std::free_sized`/`free_aligned_sized` call `free` (glibc 2.39 has neither);
  `memset_explicit` is memset plus a compiler barrier; `strfrom*`, `memccpy`, `strdup`, `strndup`
  are the C library's (on Darwin, which lacks them, `strfrom*` and `mbrtoc8`/`c8rtomb` are
  libycxx's own, and so is `timespec_getres`; see "macOS (Darwin)"). `<ctime>` has C23's `timegm`,
  `gmtime_r`, `localtime_r` and `timespec_getres` from the C library. `abs`, `labs`, `llabs`,
  `div`, `ldiv`, `lldiv`, `bsearch` (the const/non-const pair), `imaxabs` and `imaxdiv` are
  libycxx's own in both namespaces: `<cstdlib>`/`<cinttypes>` hide the C library's declarations
  (DECISIONS §3). `qsort`, `bsearch`, `atexit` and `at_quick_exit` have an overload for a
  callback of C and of C++ language linkage ([cstdlib.syn]); a C++-linkage callback is passed to
  the C library's function as the C type. Where the compiler makes the two function types one
  (GCC, Clang, ycxx outside `-fcompat=spec`), libycxx's own C-linkage overloads drop out
  (`ycxx/core/c_bsearch.hpp`). `<stdlib.h>`, `<inttypes.h>`, `<string.h>`, `<complex.h>` and `<tgmath.h>` are
  libycxx's (the global names of [support.c.headers.other]; `<complex.h>`/`<tgmath.h>` are
  `<complex>`/`<cmath>` in C++). Freestanding (`-ffreestanding`), `<cstdlib>`/`<cstring>`/`<cwchar>`
  are libycxx's own code, and the termination functions forward to the environment's.
- `make_exception_ptr` under `-fno-exceptions -fno-rtti` returns a null exception_ptr (the
  object's type_info cannot be named; DECISIONS §4). With RTTI it works without exceptions.
- `recursive_directory_iterator` with `follow_directory_symlink` opens a followed symbolic link by
  its whole path, so in a loop it reports ELOOP once the path holds more links than the system
  resolves (40 on Linux), and a followed link deeper than PATH_MAX reports ENAMETOOLONG.
- Own test `bit/oracle_cxx26` (Clang only): its `static_assert(all8_shifts())` needs 4-8 million
  constant-evaluation steps, beyond Clang's default `-fconstexpr-steps` (1,048,576); the oracle
  alone needs more than 2 million (test defect; the run-time checks pass, GCC passes).
- `<optional>`: on Clang 23, `x != y` (and the reversed `y == x`) still compile through
  `operator==` when `*x != *y` is unusable: Clang forms rewritten candidates from a template
  `operator==` although a corresponding template `operator!=` exists ([over.match.oper]/4;
  GCC does not). libstdc++ relops/constrained.cc fails there.
- `std::start_lifetime` on GCC 16 (no `__builtin_is_within_lifetime`): in constant evaluation it
  re-creates an object that is already within its lifetime, so `__cpp_lib_start_lifetime` is
  defined only on Clang.
- `std::div`/`ldiv`/`lldiv` are constexpr templates (like `abs`): an unqualified call under
  `using namespace std;` picks the C library's `::div`, which is not constexpr.
- `<format>`: own tests `format/float_shortest_plain_style` (1e-4f) and `format/extended_float`
  (16777217.0f, float16 65504, bfloat16 256) expect fixed notation for values outside
  [charconv.to.chars]/7's [l, u): float(1e-4) is below 10^-4, and u is 1e7 (float), 1000
  (float16), 100 (bfloat16); libycxx follows the draft (as its own charconv tests do). The int
  `c` presentation accepts sign, # and 0 ([format.string.std]/5, /7, /8 make them valid for
  arithmetic types other than charT; libc++ rejects them) and ignores them. `fmt-iter-for<charT>`
  is format_context's iterator, so a formatter accepting only `format_context&` is formattable.
  Widths and precisions have no upper bound (written or dynamic; beyond size_t they saturate):
  `formatted_size`/`format_to_n` count huge padding and floating-point zeros without writing
  them, `format` throws `bad_alloc` when the result cannot be held. The
  deprecated `visit_format_arg` is provided ([[deprecated]]). Non-UTF-8 ordinary literal encodings are
  detected but untested. print writes the whole formatted output with one `fwrite` after
  formatting it (no partial output on a format error); no terminal needs a native Unicode API
  on POSIX. `<vector>`, `<stack>`, `<queue>` (and the other headers declaring a formatter) provide
  the formatters of [format.formatter.spec]/2 and their own as class layouts (DECISIONS §11);
  `formattable` is false until `<format>` defines the contexts, so with `<stack>`/`<queue>` alone
  the adaptor formatters are disabled even for a program-defined formattable container (they also
  need the range formatter of `<format>`), and a program that checks `formattable` before including
  `<format>` and again after it is ill-formed, no diagnostic required ([temp.constr.atomic]/3:
  GCC reports the changed satisfaction value, Clang keeps the first answer).
- `<chrono>`: parsing reads the stream locale's `time_get` (DECISIONS §14): a named locale's
  `%c %x %X %r` are expanded and parsed field by field, its names, `%p` and `%EY` are its facet's;
  a program's own `time_get` (not derived from `time_get_byname`) is called once per
  locale-dependent flag, and then `%EC` reads as `%C` and `%OU %OW %OV %Ou` as plain numbers (a
  `tm` cannot hold them), and `%S` fractions and a `%Z` inside its `%c` are not read; a char
  stream compares names through `ctype<char>::tolower`, so a multibyte name's non-ASCII
  letters must match in case (wchar_t folds them). With L, a locale whose `time_put` is not the
  classic facet writes `%c %x %X` etc. from a C `tm` (so its `%Y` there is `strftime`'s,
  unpadded, and the hours of a duration are passed as is up to INT_MAX), while the classic
  facet's conventions are built in (`{:L%c}` equals `{:%c}` for the "C" locale); the duration
  count of `{:L}` goes through the locale's `num_put` (as `os << d` does); `%OS` without L keeps the fraction like `%S` (libc++'s reading;
  libstdc++'s tests expect whole seconds); `hh_mm_ss` of a period whose denominator needs more
  than 18 decimal digits has `fractional_width` 6 per [time.hms.members]/1 (libstdc++ gives 18 for
  ratio<1, 2^62>); `duration` inserters print character reps as the stream does (LWG 4118 is not
  in the draft); parsing into a coarser time point floors (libstdc++ rounds decaseconds); time
  points format with `enable_nonlocking_formatter_optimization` true for every Rep. `sys_info`'s
  `save` is derived (TZif has only an is-DST flag), `begin`/`end` of the first/last period are
  `sys_seconds::min()`/`max()`. Zone data comes from the zoneinfo directory only (no IANA source
  parsing, no download for `remote_version`/`reload_tzdb`).
- `<filesystem>`: `ycxx/hosted/file_clock.hpp` includes `<chrono>`'s clocks. The native encoding
  is assumed UTF-8 whatever the C locale; ill-formed UTF-8 converts to U+FFFD rather than
  throwing (libstdc++ u8path test02 expects an exception; unspecified by the draft). No
  root-names (`//host` is not special). `file_time_type` spans 1677-2262; setting
  `file_time_type::min()` succeeds where the file system clamps the time silently (libc++
  last_write_time test_write_min_time expects `value_too_large`). `directory_entry(p, ec)`
  clears the path on errors other than "not found" as [fs.dir.entry.cons]/2 says (libc++ test
  path_ctor_cannot_resolve expects it kept). `permissions(..., nofollow)` on a symbolic link
  fails with `ENOTSUP` on Linux. Permission-error tests need a non-root user.
- `<stacktrace>`: symbolization reads ELF objects only and
  needs the object file on disk: compressed debug sections, separate debug files
  (`.gnu_debuglink`, build-id directories) and split DWARF are not read (the queries return ""
  and 0; the function name then comes from the symbol tables). The demangler shows no
  requires-clauses.
- `<contracts>` (GCC): an exception escaping a contract predicate is reported with
  `detection_mode::predicate_false`, where [basic.contract.eval]/7.2 and Table 46 call for
  `evaluation_exception` (own test `contracts/observe`, XFAIL). GCC emits one constant violation
  object per assertion (mode 1, `.data`) and passes the same object from the normal path and from
  the implicit handler of the exception path. The library cannot recover the mode:
  `current_exception()` is non-null in the handler in both cases when the assertion is evaluated
  inside an active handler, and nothing marks the start of the predicate's evaluation.
- `<text_encoding>`: comp-name assumes an ASCII-compatible ordinary literal encoding.
- `<meta>`: needs GCC 16 with `-freflection` (Clang 23 has no reflection). Exceptions the library
  itself raises (`access_context::via`, the apply traits) carry the library's source location in
  `where()`, not the caller's. `meta::exception::what()` is inherited from a base class (GCC 16
  requires member functions of a class holding an `info` to be consteval). With a non-UTF-8
  ordinary literal encoding, only ASCII messages transcode. Under hosted `-fno-rtti`,
  `std::exception`'s destructor is out of line (DECISIONS §4), so a `meta::exception` cannot be
  caught (destroyed) during constant evaluation there. `data_member_options::name-type` is
  spelled `name_type` and stores the name in the members GCC reads (`_M_is_u8`, `_M_u8s`, `_M_s`)
  rather than a `variant`.
- `<contracts>`: Clang 23 has no contracts (`-fcontracts` is unknown); the header only declares.
- `<regex>`: the backtracking matcher stops with `regex_error(error_stack)` beyond 4M stack frames
  (about 2M iterations of a quantified group, e.g. `(?:a|b)*` over 2M characters) and with
  `error_complexity` beyond a step budget that grows with the input (reached by exponential
  patterns with back-references, or with counted loops `(..){m,n}` or nullable-body loops with
  min 1 that the failure memo does not cover). POSIX patterns with back-references, or whose
  bounded repetitions expand beyond 256 copies or 65536 nodes, backtrack exhaustively for the
  leftmost-longest match (exponential in the worst case: the step budget above), then assign the
  subexpressions by the POSIX rule with a guided search over the match (DECISIONS §3; the same
  step budget over the match length and the tree size, error_stack beyond 2^22 pending goals or
  choice points). A combination of
  several grammar flags throws `regex_error(error_complexity)` (error_type has no code for it).
  Groups nested more than 1000 deep throw `regex_error(error_space)` (the translator and the
  matchers recurse over the tree).
  regex_traits::transform_primary: the primary key of a collate_byname whose key form is known
  (glibc's multi-level keys: `[[=a=]]` matches `A` and `á`; keys that copy the string), the whole
  key of the classic locale's collate facet (a deliberate divergence from [re.traits]/7, see
  "Deliberate divergences": `[[=a=]]` matches only `a` there), and an empty string otherwise (a
  user's collate facet, Darwin's collate_byname), which makes `[[=x=]]` invalid (error_collate,
  [re.grammar]/10). Multi-character
  collating elements (`[[.ch.]]`) are those of a named locale's collate_byname, as the C
  library's `regcomp` accepts them (glibc's cs_CZ: "ch", "Ch", "CH"; the classic locale has
  none); in a bracket expression they match as one element, and a non-matching list does not
  match where a listed one begins (XBD 9.3.5 leaves both unspecified). A list cannot name the
  elements of an equivalence class that are multi-character (only the class's own name is
  added: `[[=ch=]]` matches "ch", not "CH"): the C library does not enumerate them.
- Iostreams/locale: named locales are the C library's (DECISIONS §7): a name the C library
  lacks throws `runtime_error`, and tests that need one are UNSUPPORTED (`tests/ycxxlit/locales.py`;
  `tools/ci/gen-locales` generates the suites' names on glibc). Where the draft leaves a choice,
  libycxx's differs from libc++'s in places its tests check (skip.txt, "Named locales"): money
  patterns keep the C library's `curr_symbol` and put the separating space in the pattern
  (libstdc++'s choice); `money_put` without `showbase` then writes that space; a numpunct
  separator that is not one char (fr_FR.UTF-8's U+202F) is `' '` for char; `time_get` of a named
  locale reads its `%x`/`%c`/`%X`/`%r` formats strictly (no libc++-style separator leniency); it reads the locale's eras (`%EC %Ey %EY %Ec %Ex %EX`) and alternative digits (the O forms, `%OC` too);
  the base `time_get`/`time_put` facets are the "C" locale's whatever the stream's locale (only
  the `_byname` facets read a named locale; libstdc++'s base facets consult the stream's);
  the classic `moneypunct::negative_sign()` is "-" (libstdc++'s tests expect the C locale's "");
  `messages` has no gettext extension (`catopen`/`catgets` catalogs only); `codecvt::encoding()`
  of a named locale does not detect state-dependent encodings (0); a composite name lists the six
  standard categories, not glibc's twelve. `codecvt<wchar_t, char>` is UTF-8 in the classic locale, so `encoding()` is 0 and wide file streams cannot seek by an
  offset other than 0 (libc++ filebuf move/swap/seekoff wide cases and wchar_t encoding/max_length
  tests expect a single-byte C locale); long double hexfloat output is normalized (`0x1.…p+N`,
  not glibc's `0x9.…p+N`); `time_get` stops a number at the digit that leaves its range ("24" for
  %H reads "2"), as libstdc++ does and libc++ does not; `stringbuf` with `app` but not `ate`
  starts writing at the beginning ([stringbuf.members] init-buf-ptrs); bitmask types are
  enumerations, so `basic_stringbuf(s, 0)` does not compile; `basic_iostream`/`basic_istream`
  have no default constructor (libstdc++ extension); no `wstring_convert`/`wbuffer_convert`
  (removed in C++26), no `<codecvt>`; `fstream`'s path overloads are constrained templates.
  Standard stream objects synchronized with stdio write character by
  character through `putc` (bulk writes through `fwrite`); the wide ones do wide I/O on the C
  streams (`fputws`, `fgetwc`, `ungetwc`; DECISIONS §7), so the C library converts with its
  `LC_CTYPE`: before `setlocale`, `wcout << L"\u00e9"` fails (badbit) as `fputwc` does on glibc,
  unless a codecvt facet of the program's own is imbued. The UTF-16 codecvts' `out` takes a
  high surrogate into the state (so out(from, from + 1) succeeds, as [locale.codecvt.virtuals]/4
  requires of a filebuf facet); `unshift` reports `error` while one is pending. libstdc++'s
  `codecvt_unicode.h` expects `partial` with from_next before it instead; `money_get` with
  frac_digits() > 0 accepts a value without a decimal point as the digits that appear ("1056"),
  but a decimal point must be followed by exactly frac_digits() digits.
- `<memory>`: `pointer_tag_pair` cannot store a non-zero tag during constant evaluation (Known
  compiler gaps), so `__cpp_lib_pointer_tag_pair` is not defined; at run time it is complete.
  `atomic<shared_ptr<T>>` / `atomic<weak_ptr<T>>` are
  lock-based (the striped lock table of `<atomic>`); the execution-policy overloads of the
  specialized algorithms run sequentially. shared_ptr reference counts are plain while the
  process has one thread (DECISIONS §15), atomic otherwise. get_deleter identifies
  the deleter type by a per-type tag address (same shared-library caveat as `any`).
  make_shared of a multi-dimensional array of a non-trivial class type cannot be
  constant-evaluated on Clang (Clang will not let element construction begin the enclosing
  array's lifetime).
- GCC 16.2: `new T[3]` of a class with a non-trivial destructor and a 256-byte
  `std::array` member (default member initializer) reads back wrong values in a generic lambda
  (libc++ unique.ptr.observers/op_subscript.runtime; fails with libstdc++ too). libstdc++
  destroy/121024.cc fails on GCC (PR c++/102284, marked dg-xfail-if, which the harness ignores).
- `FLT_ROUNDS` is the constant 1 with GCC (no `__builtin_flt_rounds`), as in GCC's own
  `<float.h>`; it does not follow `fesetround`. Clang reports the current mode.
- The searching functions (`strchr` ... `wmemchr`) are libycxx's const/non-const pairs in both
  namespaces on every C library: the C library's declarations are renamed while its header is
  read (DECISIONS §3), so a C header read before libycxx's (bypassing its include directory)
  leaves the C signature in place.
- `std::any` allocates large values with a plain new-expression, honouring a class-specific
  `operator new`. A type that deletes it cannot be stored (libstdc++ any/83658 relies on this).
- Freestanding programs built with GCC link libgcc (helpers such as `__popcountdi2`).
- `char_traits<char16_t>::eof()`: [char.traits.require] wants a value distinct from
  `to_int_type(c)` for every `c`, but `int_type` is `uint_least16_t` (16 bits here), so no such
  value exists. libycxx returns 0xFFFF (own test `char_traits/eof` fails by design).
- `std::function`, `move_only_function` and `copyable_function` (40 bytes: a 24-byte buffer and
  two pointers) store targets that fit and are nothrow-move-constructible in place, others with a
  plain new-expression. Built from another owning wrapper with the same return type and
  argument passing, they adopt its target instead of wrapping it ([func.wrap.general]/2-3); an
  empty `std::function` so adopted becomes a stateless target that throws `bad_function_call`.
  Construction is noexcept when nothing can throw (a strengthening, as libstdc++ does).
  `function::target<T>()` without RTTI uses the same table-address identity as `any`.
- Non-null `exception_ptr`s during constant evaluation exist on GCC only, through GCC 16's
  undocumented builtins `__builtin_current_exception`/`__builtin_eh_ptr_adjust_ref` (found with
  `__has_builtin`, DECISIONS §4); Clang 23 cannot throw during constant evaluation at all.
- The Itanium ABI records a handler's type without its reference-ness, so `catch (T*&)` also
  accepts pointer conversions that only `catch (T*)`/`catch (T* const&)` may ([except.handle]/3;
  own tests `except/handler_pointer_reference*`). libsupc++ behaves the same.
- GCC 16 omits `__noexcept_mask` in the type_info of pointers to noexcept member functions, and
  records a member function's cv- and ref-qualifiers only in the name (`M1BKFivE` has the same
  `__pointee` as `M1BFivE`); the runtime compares the mangled names instead.
- GCC 16 records `catch (int(&)())` as a handler for `int(*)()` and `catch (int(&)[3])` as one
  for `int*` ([except.handle] Note 1: neither may match); the runtime cannot tell. Own tests
  `except/handler_function_pointer` and `except/handler_array_decay` fail on GCC.
- Programs link the shared unwinder (`-shared-libgcc`): glibc's pthread_exit/pthread_cancel
  unwind through libgcc_s.so, and a second, static unwinder copy would abort.
- `<system_error>`: `errc` has no `no_message_available`,
  `no_stream_resources`, `not_a_stream`, `stream_timeout` (removed from the draft; libstdc++'s
  `errc_std_c++0x.cc` still expects them). Messages are the C library's `strerror_r` text for
  both categories.
- Floating-point `<charconv>` for `long double`/`float128_t` works on stack-allocated big integers
  (no heap, so it stays freestanding): parsing needs about 21 KB of stack (two 38,500-bit numbers
  and an 11,566-digit buffer, exact for any input length), `%g` with a large precision about 20 KB.
- `<cxxabi.h>` (not a standard header) declares `abi::__cxa_demangle` (Itanium C++ ABI 3.4:
  symbols and type names, over the runtime's demangler) and `abi::__cxa_current_exception_type`;
  not yet provided: `__cxa_vec_*`, `abi::__forced_unwind`. Hierarchy walks (handler matching, `dynamic_cast`) remember up to 64
  visited virtual bases; a hierarchy with more falls back to walking repeated paths again.
- The default terminate handler prints the thrown type's mangled name (no demangler yet).
- `any` without RTTI identifies types by the address of a per-type table, so `any_cast` across a
  shared library built with hidden visibility or `-Bsymbolic` does not recognise the type.
- `<random>`: the implementation-defined subsets of [rand.req.genl] are empty except that
  `generate_canonical` accepts the extended floating-point types and `__float128`; no `__int128`
  IntType/UIntType (libc++ int128 tests). `default_random_engine` is `mt19937` (libstdc++'s
  default_random_engine.cc expects minstd_rand0). `generate_canonical` follows the C++26 wording
  exactly, so libstdc++'s gencanon.cc / 64351.cc (which reject a rounded 1.0 and count extra
  calls) and libc++'s pre-P0952 generate_canonical test fail. seed_seq::generate rejects signed
  value types per its Mandates (libstdc++ seed_seq/97311.cc accepts them).

- `<string>`: the libc++ tests using `constexpr_char_traits.h`/`nasty_string.h` (`EOF`),
  `deallocate_size` (`::uint32_t`) and libstdc++'s `errno.cc` expect `<string>` to pull in C
  headers, which core `<string>` does not (DECISIONS §3). With those headers and `<vector>`/
  `<deque>`/`<algorithm>` stubbed, libc++ strings passes 225/252 on Clang; the remaining
  failures are missing headers, `reserve()` without argument (removed in C++26), and
  `to_string(double)` tests that expect the pre-C++26 `"%f"` output (libycxx implements
  `format("{}", v)`, P2587).
- `<string>` deviations by design: the string-view-like constraint also excludes classes derived
  from `basic_string` (so a derived rvalue is moved, not copied through a `string_view`);
  `resize_and_overwrite` passes `p` and `m` as prvalues; if the (precondition-violating)
  operation throws, the string is unchanged when it had to grow, and otherwise keeps its size
  and null terminator (characters the operation wrote stay written); `resize_and_overwrite`
  and `reserve` grow the capacity geometrically, like `append`; the libstdc++ tests checking
  `__cpp_lib_constexpr_string == 201907` see 202511 (constexpr integral `to_string`).
- Floating-point `to_string`/`to_wstring` are the plain `to_chars` output (`format("{}", v)`,
  [string.conversions]): shortest round trip, fixed notation only in [1e-4, 10^U)
  ([charconv.to.chars]/7). Defined out of line in the hosted runtime.

- `<vector>`: `pmr::vector` names the
  forward-declared `polymorphic_allocator` until `<memory_resource>` exists. No AddressSanitizer
  container annotations (libc++'s asan tests check them: 16 libc++ tests fail under ASan for that
  reason only). The static `vector<bool>::swap(reference, reference)` is provided, deprecated
  ([depr.vector.bool.swap], "Annex D"). Not provided: libstdc++'s `vector<bool>::insert(pos)` /
  mismatched-allocator extensions. vector<bool> shifts on
  insert/erase bit by bit. shrink_to_fit swallows an allocation failure (a non-binding request).
  Strengthened noexcept: `vector(vector&&, const Allocator&)` when the allocator is always equal;
  inplace_vector's copy operations when T's are. fill, find and count (std:: and ranges::, a
  bool value, no projection) work a word at a time on vector<bool>'s iterators
  (`ycxx/core/bit_iter_algos.hpp`).
- `<inplace_vector>`: Clang 23 cannot begin the lifetime of one element of a union array member
  in constant evaluation (P3074; GCC 16 can, probed in-language). On Clang a trivially destructible,
  default-constructible T is value-initialized as a whole array first, a non-trivially-destructible
  T lives in std::allocator storage during constant evaluation (so a constant-initialized
  inplace_vector of such a T cannot hold elements), and other T cannot be used in constant
  evaluation. A second union member (a pointer) is added for the second case, which can raise
  sizeof/alignof on Clang only.
- Own-suite test defects (reported, not changed): `vector/adl_robustness` and
  `inplace_vector/adl_robustness` `pointers()` part: every operator expression on
  `evil::Iter<Holder<Incomplete>*>` or `vector<Holder<Incomplete>*>` (including the test's own
  `a == d`, `++it`) performs ADL that instantiates `Holder<Incomplete>`, which no library can avoid
  (libstdc++ fails it too). `inplace_vector/adl_robustness` also calls `reserve(200)` on an
  `inplace_vector<T, 128>`, which must throw bad_alloc ([inplace.vector.capacity]/9). Both pass
  with those parts removed.
- The shared container feature-test macros (`__cpp_lib_containers_ranges`, `__cpp_lib_erase_if`,
  `__cpp_lib_nonmember_container_access`, `__cpp_lib_incomplete_container_elements`,
  `__cpp_lib_node_extract`, `__cpp_lib_associative_heterogeneous_erasure`/`_insertion`,
  `__cpp_lib_map_lookup`, `__cpp_lib_map_try_emplace`) are defined now that every container
  provides the feature.
- `<deque>`, `<list>`, `<forward_list>`, `<stack>`, `<queue>` (core, constexpr): everything in the
  draft (the adaptors' formatters are defined with `<format>`, DECISIONS §11). Own suite: deque 14/17,
  list 16/19, forward_list 10/12, stack/queue/priority_queue 4/4 each, on both compilers (adaptors
  measured with a local stand-in `<vector>`); clean under ASan. Remaining: `range_kinds` need
  `views::iota`/`counted`, `pmr_alias` needs `<memory_resource>`, and `adl_robustness` cannot
  compile with any library: its `evil::Iter<Holder<Incomplete>*>` makes every operator call on the
  iterator instantiate `Holder<Incomplete>` through ADL (reduced case, both compilers).
  libstdc++ 23_containers/{deque,list,forward_list,stack,queue,priority_queue}: 0 -> 154/199 (GCC),
  152/199 (Clang); 175/173 with a stand-in `<vector>`; the rest need `<vector>`,
  `<memory_resource>`, `<scoped_allocator>`, iostreams, `__cpp_lib_erase_if` (defined once every
  container has erase_if), or test libstdc++ extensions (mismatched allocator value_type,
  assigning non-assignable elements, trivially copyable iterators, a non-constexpr `swap` overload).
- deque: blocks of about 1 KiB (a power of two, at least 16 elements) and a map of block pointers;
  emptied blocks are freed eagerly, an empty deque keeps one block until `shrink_to_fit`. A middle
  `insert`/`emplace` of one element or of n copies builds the value in allocator storage first
  (it may alias an element). list: at run time the sentinel is a member; during constant
  evaluation it is allocated with `std::allocator` (GCC 16 mis-evaluates pointers from heap nodes
  into an object returned with NRVO). Extensions: the adaptors' default constructors are
  constrained, a moved-from priority_queue is empty (when its container has `clear()`), `X(X&&, const A&)` is noexcept for
  always-equal allocators. `<queue>` includes `<vector>`, so it (and the include-graph and
  freestanding checks for it) needs `<vector>` to exist.
- `<map>`, `<set>` (core, constexpr): everything in [associative] including the C++26
  heterogeneous members (P2363), `lookup`, node handles (shared `ycxx/core/node_handle.hpp`),
  merge across comparators and unique/equivalent containers. One red-black tree
  (`ycxx/core/rb_tree.hpp`) with a header node (the run-time header is a member; during
  constant evaluation it is allocated, as for list) and cached leftmost/rightmost nodes; a correct
  hint costs O(1) comparisons, so construction from sorted input is linear. Unique-key insertion
  reads the key from the arguments when it is a key_type (or an arithmetic value for an
  arithmetic key) and allocates nothing for a present key; of several elements equivalent to a
  heterogeneous key, the first is found. Extensions: noexcept default construction, swap
  (nothrow-swappable comparator) and allocator-extended move (always-equal allocator); the move
  constructor copies the comparator. Element-wise moves of maps move the (const) key out of the
  source node. Own suite map + set: 39/39 on both compilers, clean under ASan. libc++
  containers/associative + container.node: 0 -> 344/347 (both); the rest: iterator_types expects
  `iterator::pointer` to be the allocator's pointer, deduct_const encodes the pre-C++23
  iter-mapped-type (no remove_cvref) and remove_const on initializer_list keys. libstdc++
  23_containers/{map,multimap,set,multiset}: 0 -> 153/162 (GCC), 149/162 (Clang); the rest:
  explicit_instantiation/3 and alloc_ptr_ignored (allocator of another value_type,
  testsuite_allocator.h), `<sstream>`, hetero/insert.cc counting libstdc++'s exact comparisons
  for hinted insertion, and (Clang) swap/1.cc declaring a non-constexpr `std::swap`
  specialization.
- `<flat_map>`, `<flat_set>` (core, constexpr): everything in [flat.map]/[flat.set]. Bulk
  insertion appends, then stably sorts the new rows through an index permutation and merges them
  in (`ycxx/core/flat_support.hpp`), linear for sorted input; flat_map moves keys and values
  through the same permutation. If any member exits via an exception the underlying containers
  are cleared (invariants restored, [flat.map.overview]/6); a moved-from adaptor is empty.
  flat_map iterators have proxy references (`pair<const Key&, T&>`), `iterator_category`
  random_access (as libc++ expects) and an arrow proxy as `pointer`. Extensions: operator[]
  is constrained on the try_emplace it is equivalent to; the hidden-friend operator<=> is a
  template so a key without `<` does not make the class ill-formed. Own suite flat_map + flat_set:
  27/27 on both, clean under ASan. libc++ container.adaptors/flat*: 0 -> 314/314 (Clang),
  312/314 (GCC: two size tests inserting 1000 elements into a deque exceed GCC's constexpr
  operation limit). The libstdc++ flat_* tests are skipped by the harness (they use
  `__gnu_test`).
- `<unordered_map>`, `<unordered_set>` (core, constexpr): everything in [unord] including the
  C++26 heterogeneous members (P2363), `lookup`, node handles (`ycxx/core/node_handle.hpp`, shared
  with the node-based associative containers) and merge across compatible containers. One hash
  table (`ycxx/core/hash_table.hpp`): separate chaining over a singly linked node list with
  cached hashes, power-of-two bucket counts with Fibonacci hashing, the before-begin node in the
  bucket array (no heap pointer into the container object). New equivalent elements go to the
  end of their group, or right after an equivalent hint; other hints are ignored. Own suite
  unordered_map + unordered_set: 20/31 on both compilers, 31/31 with stand-ins for the missing
  views, `std::erase` (the sequence harness) and `sorted_unique` (flat_map); clean under
  ASan/UBSan. On Clang `unordered_set/unord_reqs` exceeds Clang's default constexpr step limit (passes
  with `-fconstexpr-steps=2000000`; the test's own O(n^3) adjacency checks dominate).
  libstdc++ 23_containers/unordered_*: 0 -> 187/199 (GCC and Clang); the rest: 4
  explicit_instantiation/3 tests use an allocator of another value_type (Mandates violation),
  `__cpp_lib_erase_if` (left to the containers' integration), `<set>`, libstdc++'s
  `__is_fast_hash`, and 3 operations/1.cc cases expecting a heterogeneous key that matches
  several elements of a unique-key container ([unord.req.general]/10.20 excludes it) or
  libstdc++'s order of equivalent elements. libc++: 4 deduct tests expect `remove_const` on the
  Key deduced by the initializer_list guides (the draft deduces `const Key`), and
  iterator_difference_type expects `iterator::pointer` to be the allocator's pointer (it is
  `T*`). Extensions: the default constructor is constrained and noexcept when the hash,
  predicate and allocator are nothrow default constructible (it allocates nothing); the move
  constructors copy the hash and predicate (the moved-from container stays usable) and are
  noexcept when those copies are, with an allocator also when it always compares equal; the
  (first, last, alloc), (from_range, rg, alloc) and (il, alloc) constructors (LWG 2713) that the
  deduction guides already name. A non-copy-constructible Hash or Pred is diagnosed.
  Not defined yet (shared with `<map>`/`<set>`): `__cpp_lib_node_extract`,
  `__cpp_lib_associative_heterogeneous_erasure`/`_insertion`, `__cpp_lib_map_lookup`.
- `<mdspan>` (core, constexpr throughout; [views.multidim] of the current draft, including the
  C++26 names `extent_slice`, `range_slice`, `canonical_slices`, `subextents`, `dims`, the padded
  layouts, `aligned_accessor`, `at` and the mdspan `copy`/`fill`). Own suite mdspan + linalg:
  18/18 on both compilers, clean under ASan (Clang). libstdc++ 23_containers/mdspan: 0 -> 33/41 (GCC),
  25/41 (Clang), 5 unsupported; the rest: unqualified `uint8_t`/`uint16_t` (2; padded.cc also passes a
  padding of 0, canonical_slices.cc a constant stride of 0: tests/libstdcxx/TRIAGE.md), submdspan_mapping.cc
  slices an extent of 11 with `extent_slice{2, cw<7>, cw<2>}` (a precondition violation, diagnosed in
  constant evaluation), and on Clang test code GCC accepts (`Layout::mapping<E>` without `template`,
  a constexpr variable template without initializer) and constexpr step limits. Choices: pair-like
  slices are tuple-protocol types and aggregates of exactly two fields; the positivity checks of
  layout_stride strides and of a padding value are skipped for an empty index space (submdspan of
  an empty mdspan produces zero strides and paddings, [mdspan.sub.map.common]/6, a draft defect);
  the static padding stride is not stored; the standard mappings' `operator()` checks the index once
  for `mdspan::operator[]`. Strengthenings: `layout_left::mapping(const layout_stride::mapping&)` is
  noexcept (as layout_right's), `mdspan()` and the `is_[always_]*` members are noexcept when the
  mapping's are. No `_BitInt` index types.
- `<linalg>` (core; the norms and Givens rotations call libm at run time): everything in [linalg].
  Plain loops (no blocking, no vendor BLAS); not constexpr (the draft does not make it so); the
  ExecutionPolicy overloads run sequentially, are noexcept, and accept any cv/ref execution policy
  type. The 2-norms use a scaled sum of squares (no spurious overflow/underflow; NaN and infinity
  propagate). Draft questions: complex `setup_givens_rotation` returns r with the phase of a (LAPACK
  xLARTG); "r is the Euclidean norm" cannot hold with a real c unless a is real and nonnegative. The
  overloads taking a BinaryDivideOp exclude mdspan arguments, otherwise `triangular_matrix_vector_solve(A,
  t, d, b, x)` (and the matrix solves) would be ambiguous with the in-place overload. Neither
  external suite has linalg tests.
- `<simd>` (core; the `<cmath>` overloads call libm at run time): everything in [simd] of the
  current draft (P1928 with the C++26 follow-ups: `vec`/`mask`/`basic_vec`/`basic_mask`,
  `unchecked_`/`partial_` loads, stores, gathers and scatters, flags, static/dynamic/mask
  permutes, `chunk`/`cat`, `iota`, `vec<complex<T>>`, the `<bit>` and `<cmath>` overloads and their
  using-declarations in `std`), constexpr where the draft says; `__cpp_lib_simd`, `_bitops`,
  `_complex`, `_permutations`. Representation in DECISIONS §12 (vector-extension chunks sized by
  the enabled registers, or scalar chunks at the same public width without the vector-size
  attribute). With vector chunks, `a * b` on `vec<float, 4>` compiles to one `mulps`. The own SIMD
  suite exercises both layouts, including optimized narrow signed arithmetic with scalar chunks.
  libstdc++ std/simd (24 tests) is skipped: its harness uses libstdc++-internal names; libc++ has
  only the Parallelism TS's `experimental/simd`. Limitations: no implicit conversions to the
  compiler's vector types (recommended practice only); widths that are not powers of two are
  element arrays (no padded vectors); the mathematical, bit and complex functions other than
  `fabs`/`abs` apply the scalar function element by element; `uninit_element` gives `T()`.
- `<hive>` (core; only the constructors without elements and the limit queries are constexpr,
  as specified): element blocks with a 16-bit jump-counting skipfield and per-block free lists of
  erased runs, so insertion, erasure and iteration are O(1); blocks are numbered for O(1)
  iterator ordering. Hard limits [2, 65535]; default limits [8, min(8192, max(64, 1 MiB / slot))];
  limits outside the hard limits (erroneous) are diagnosed when hardened and clamped. A slot is
  at least 4 bytes (it holds a free run's links when empty). Emptied blocks stay as reserved
  blocks until `trim_capacity()`/`shrink_to_fit()`; `shrink_to_fit` only frees reserved blocks.
  `reshape` reallocates every element (in order) when an active block is outside the new limits.
  `sort` allocates two N-element arrays (pointers and a permutation). Own suite hive: 8/9 on both
  compilers (move_only needs views; 9/9 with a stand-in); clean under ASan/UBSan, as is a
  randomized model check. Neither external suite has hive tests.
- `<algorithm>`/`<numeric>`/`<execution>` (core): every std:: and ranges:: algorithm of the
  draft, constexpr where specified. The std:: ExecutionPolicy overloads run sequentially and
  are noexcept (an escaping exception calls terminate); so are the ranges:: ExecutionPolicy
  overloads (P3179, `algo_ranges_parallel.hpp`: each algorithm object's type adds them to the
  sequential niebloid), including the ranges:: uninitialized_*/destroy ones of `<memory>`;
  `__cpp_lib_parallel_algorithm` is 202506L. The senders/receivers part: next entry.
- `<execution>` senders and receivers ([exec], core; DECISIONS §17): queries and environments
  (`forwarding_query`, `get_allocator`, `get_stop_token`, `get_env`, `get_domain`,
  `get_scheduler`, `get_start_scheduler`, `get_delegation_scheduler`,
  `get_forward_progress_guarantee`, `get_completion_scheduler`, `get_completion_domain`,
  `get_await_completion_adaptor`, `prop`, `env`), receivers, operation states, completion
  signatures, the sender and scheduler concepts, `default_domain`/`indeterminate_domain`,
  `transform_sender`, `apply_sender`, `get_completion_signatures`, `connect` (awaitables too);
  factories `just`, `just_error`, `just_stopped`, `read_env`, `schedule`; adaptors `write_env`,
  `unstoppable`, `then`, `upon_error`, `upon_stopped`, `let_value`, `let_error`, `let_stopped`,
  `bulk`, `bulk_chunked`, `bulk_unchunked`, `when_all`, `when_all_with_variant`, `into_variant`,
  `stopped_as_optional`, `stopped_as_error`, `schedule_from`, `continues_on`, `starts_on`, `on`,
  `affine`, `associate`, `spawn_future`, the pipe syntax (`sender_adaptor_closure`); consumers
  `this_thread::sync_wait`, `sync_wait_with_variant`, `spawn`; `run_loop`, `inline_scheduler`,
  `as_awaitable`, `with_awaitable_senders`, `simple_counting_scope`, `counting_scope`, `task`,
  `task_scheduler`, `with_error`, `parallel_scheduler` with the `parallel_scheduler_replacement`
  interface and a thread-pool backend in the hosted runtime. `__cpp_lib_senders`,
  `__cpp_lib_counting_scope`, `__cpp_lib_task` 202506L, `__cpp_lib_parallel_scheduler` 202506L
  (hosted). Own suite execution: every test passes on both compilers, also under ASan+UBSan and
  (the threaded ones) TSan. Known limitations: `split`/`ensure_started` are not in the draft
  (P3682) and not provided; `tag_of_t` recognises tuple-like senders only; the draft questions
  of DECISIONS §17. task_scheduler keeps a small scheduler's backend inside itself, without
  allocating ([exec.task.scheduler]/4), and spawn_future's sender reports its completion domains
  given an environment (DECISIONS §17). task_scheduler's backend uses the constructor's allocator
  for its schedule and bulk operation states that require storage beyond the proxy's buffer (#24).
  Every adaptor reports its completion domain and scheduler per tag as [exec.snd.general]/3-4
  describe them (DECISIONS §17, "Attributes"; spec-coverage audit G8).
- `boyer_moore_searcher`/`boyer_moore_horspool_searcher` (`ycxx/core/searcher.hpp`): bad-character
  table (a 256-entry array for byte-sized integers compared with `equal_to`, otherwise a hash table of
  the pattern's equivalence classes that calls pred only on equal hash values), plus the good-suffix
  table for Boyer-Moore; the tables are heap arrays, deep-copied with the searcher. Every alignment
  makes at most m predicate calls, lookups included, so [func.search.bm]/8 holds for any hash. A
  match ending at `last` is found ([func.search.bm]/7.1 says `[first, last - m)`, which excludes it:
  a draft defect).
- stable_sort / stable_partition / inplace_merge take their buffer from `operator new(nothrow)`
  (std::allocator during constant evaluation) and fall back to O(N log^2 N) / O(N log N)
  rotation algorithms when it fails; sort and nth_element are introsort/introselect.
- `<ranges>` (core): every factory, adaptor and range utility of the draft, constexpr, in
  `ranges_adaptor.hpp` (closures, movable-box, caches), `ranges_factories.hpp`,
  `ranges_adaptors.hpp`, `ranges_zip.hpp`, `ranges_join.hpp`, `ranges_chunk.hpp` and
  `ranges_to.hpp`. libc++ std/ranges: 534/561 (Clang), 532/561 (GCC), was 21/46; the rest
  need missing headers (`<map>`, `<sstream>`, `<regex>`, `<istream>`) or are range-access CPO
  tests that predate possibly-const-range ([range.access.cbegin]); tests of exposition-only
  constructors and draft divergences are skipped. libstdc++ std/ranges: 39/49 on both, was 14
  (the rest missing headers). Notes:
  - `basic_istream_view` needs only the stream's interface: `basic_istream` is declared in
    core without default arguments and must be complete where the view is used.
  - Choices where the draft leaves room: IOTA-DIFF-T of the 64-bit types (and of `__int128`)
    is `__int128`; `cartesian_product_view` uses `__int128` as its difference type when it
    has two or more ranges; filter, drop, drop_while and reverse cache a random-access
    position as an offset. `iota_view::size()` is unsigned also for types narrower than `int`
    (the specified expression would promote to `int`), and never negates a minimum value.
  - The ranges:: parallel set_difference returns the loop's position in the second range when
    the output is complete; [set.difference]/4.3.1 counts "skipped" elements, which differs
    when elements of the second range lie between later elements of the first.
- `std::is_permutation` enforces its Mandates (same value type); libc++'s sort/heap tests call
  it with `MoveOnly*` and `int*` and fail to compile for that reason (12 tests).
- shuffle/sample draw their indices as 64-bit values; a generator with a wider range (an
  `unsigned __int128` result_type) is first reduced to uniform 64-bit values by rejection.

- `<memory_resource>`: synchronized_pool_resource is the unsynchronized pool behind one lock
  (no thread-specific pools). Pool block sizes are powers of two from 8 bytes to 64 KiB (the
  `largest_required_pool_block` limit; `max_blocks_per_chunk` limit 65536, chunks also capped
  at about 1 MiB); every chunk is aligned to its block size. monotonic_buffer_resource starts
  at 1 KiB and doubles. new_delete_resource uses the aligned allocation functions only above
  `__STDCPP_DEFAULT_NEW_ALIGNMENT__`. libc++ `construct_piecewise_pair_evil` expects
  polymorphic_allocator::construct to pass a non-const allocator; the draft's uses-allocator
  construction passes `const Alloc&`, so libycxx rejects it.

- Numerics (`<cmath>`, `<math.h>`, `<numbers>`, `<ratio>`, `<complex>`, `<valarray>`):
  own suite 70/71 on both compilers (complex/io needs `<sstream>`); libstdc++
  26_numerics + 20_util/ratio + special_functions 164/208 on both (was 13). Every `<cmath>` function
  is a template per floating-point type (extended types included), so the C library's `::sin` wins
  unqualified calls under `using namespace std` instead of being ambiguous. Constant evaluation
  follows Annex F: exact functions use soft code; transcendentals use the compiler's folding
  where it folds (GCC/MPFR) and otherwise correctly rounded multiprecision soft code; operations
  that raise invalid, divide-by-zero or overflow are not constant expressions. At run time the
  calls go to libm (linked by CMake and `tools/ycxx-cxx`). Hosted, the macros come from the C
  library's `<math.h>` (freestanding: `cmath_c_macros.hpp`, checked against glibc at build time);
  libycxx's `<math.h>` adds the global names except the special functions and lerp
  ([support.c.headers.other]/1). Special functions report domain errors as EDOM/FE_INVALID and
  return NaN. `<complex>` is constexpr throughout, with Annex G special values (kept cheap
  in constant evaluation: the libc++ `complex_times_complex`/`complex_divide_complex` stress
  tests fit Clang's limit); I/O is not provided yet (no streams). valarray evaluates eagerly (no expression templates).
  Remaining external failures: `<ctgmath>`/`<ccomplex>` (removed from the draft), libc++
  `cmath.pass` (expects overloads in the global namespace without `<math.h>`), `abs` of
  `_BitInt` (Clang), `numbers/value.pass` (expects the double value for long double),
  `polar(-0.0, θ)` (libc++ expects NaN; -0 is not negative, so libycxx computes it), the
  mask_array tests (call `std::count` without `<algorithm>`), libstdc++ `special_functions/*/compile_2`
  (global names `<math.h>` must not declare), `fabs(complex)` (extension), `complex/synopsis`
  (explicit specialisation declarations), `abs(__float128)` returning `__float128`, the valarray `mask-*_neg` tests (abort only with
  `_GLIBCXX_ASSERTIONS`; libycxx checks only under YCXX_HARDENED), and tests needing
  `<sstream>`/`<iostream>`/`<chrono>`/`<map>`/`<limits>`.

- Concurrency support (`<atomic>`, `<stdatomic.h>`, `<thread>`, `<stop_token>` (core since the
  senders: DECISIONS §3), `<mutex>`,
  `<shared_mutex>`, `<condition_variable>`, `<semaphore>`, `<latch>`, `<barrier>`, `<future>`,
  `<rcu>`, `<hazard_pointer>`; DECISIONS §3): own suite atomic, thread, mutex,
  condition_variable, future, latch, barrier, semaphore, stop_token, ratio and
  memory_resource/synchronized_pool_threads 128/128 on both compilers,
  stable over repeated runs, clean under ASan and under TSan (Clang, `tools/test -s tsan`, with
  libycxx instrumented too; `atomic/fences`' report is suppressed, since TSan does not model
  fences: `tests/ycxx/tsan.supp`). `<chrono>` is complete (see Time below). libc++
  atomics 5 -> 115/115 and thread 11 -> 334/338 (both compilers); libstdc++ 29_atomics 0 -> 82/82
  (GCC), 81/82 (Clang, compiler gap above) and 30_threads 0 -> 309/315 (both; the rest need
  `<iostream>`/`<sstream>`/`<format>` or utc_clock). Limitations: `notify_one` can wake more than
  one waiter when another waiter has registered but not yet blocked (a permitted spurious wakeup;
  libc++ `condvar/notify_one.pass` assumes none and can fail rarely); atomic wait slots are shared
  between addresses, so notify wakes every waiter of the slot; no `native_handle` for mutexes and
  condition variables; the `*_at_thread_exit` actions run for a thread that calls `exit` (or
  returns from `main`) after its thread_local destructors, through the C library's thread_local
  destructor list (tested on Linux, also with every thread_local registered past libycxx as
  Clang does on Darwin; on Darwin `_tlv_exit` is relied on to run before the static destructors
  and `_tlv_atexit`'s list to run last-in first-out), never on `quick_exit`/`_Exit`/`abort`; RCU has one domain; `rcu_barrier` called
  from inside a scheduled evaluation evaluates everything scheduled before it except the
  evaluations in progress on its own thread (the draft asks for those too, see Draft issues);
  `rcu_barrier` inside a region does not wait for objects another thread retired after the region
  began (taken as not happening before the call), blocks for ever after the caller's own retire
  in the region (as /4 requires; a hardened precondition), and runs the deleters it evaluates
  inside that region (such a deleter must not call `rcu_synchronize`); retired hazard-pointer
  and RCU objects still pending at exit are not reclaimed. `atomic<T>` for a non-default-
  constructible T has a constrained (not mandated) default constructor. The deprecated atomics
  features are provided, declared [[deprecated]] (Annex D).

## Draft issues noticed
Wording problems found while writing the spec-derived tests (tests/ycxx), not yet reported:
- [re.traits]/7 with [re.grammar]/10: `transform_primary` returns a key only for a facet whose
  dynamic type is exactly `collate_byname<charT>`; the classic locale's facet is `collate<charT>`,
  so with the default (global, classic) locale every `[[=x=]]` is invalid, although the "C"
  locale's collation (code point order, one character per class) is fully known. libc++'s and
  libstdc++'s tests (and implementations) treat `[[=a=]]` as valid there, portable code relies on
  it, and libycxx deliberately does the same (STATUS "Deliberate divergences", DECISIONS §3).
- [set.symmetric.difference]/4.2: the returned `{last1, last2, result + N}` applies "if N is
  equal to M+K", but K is defined nowhere in the paragraph (M is; the count of the second
  range's copied elements is meant).
- [linalg.algs.reqs]/1.1: the overloads taking an `ExecutionPolicy&&` require
  `is_execution_policy<ExecutionPolicy>::value`, but the deduced forwarding-reference parameter
  makes `ExecutionPolicy` an lvalue reference type for an lvalue policy, for which the trait is
  false (the parallel algorithms of [algorithms.parallel.overloads] remove the cvref first).
- [alg.rotate]/15.2 (the parallel `ranges::rotate_copy` with an output sentinel): the result
  `{last, first + (N + (middle - first)) % M, result + N}` divides by M = `last - first`, which
  is 0 for an empty input range (N = 0 = `last - middle`, so 15.2 is the case that applies).
- [exec.task.scheduler]: the class `ts-domain` declares
  `transform_sender(set_value_t, BulkSndr&&, const Env&) noexcept(see below)`, but /14-15
  specify `transform_sender(BulkSndr&&, const Env&)` without the tag (the parallel scheduler's
  domain, [exec.par.scheduler], has the tag in both places).
- [simd.bit]/15: the Constraints of `shl(const V& x, S s)` / `shr(const V& x, S s)` name
  `VX::value_type`, but those templates' parameter is `V` (`VX` belongs to the two-vector
  overloads of /13).
- [exec.snd.transform]/3: transform-recurse uses `transformed-sender(dom, tag, s)`, a name
  defined nowhere (the paragraph defines `transformed-sndr`).
- [exec.affine]/7 says that get_completion_signatures of `affine(sndr)` exits with an exception
  when the receiver's environment has no (infallible) start scheduler, but for a child with an
  `affine()` member /5 makes `affine.transform_sender(sndr, ev)` that member's result whatever
  `ev` holds, and get_completion_signatures transforms the sender first
  ([exec.getcomplsigs]), so `affine(just(1))` has `just(1)`'s signatures in `env<>`. libycxx
  follows /5 there (own test `execution/affine_member_and_signatures`).
- [task.state]/5.2: when the receiver's stop token is not of type `stop_token_type`, the task's
  own `source` must be initialized so that `source->stop_possible()` returns the receiver
  token's `stop_possible()`. With the default `stop_source_type`, `inplace_stop_source`, whose
  `stop_possible()` is always true ([stopsource.inplace.mem]), that cannot hold for a receiver
  whose token cannot be stopped (`never_stop_token`, e.g. any `env<>` receiver). libycxx meets it
  for a source type constructible from `nostopstate` (`stop_source`; own test
  `execution/task_environment_customization`).
- [exec.sched]/6 requires `get_completion_scheduler<T>(sch, envs...)` and
  `get_completion_scheduler<T>(get_env(schedule(sch)), envs...)` (and the same for
  `get_completion_domain`) to be both ill-formed or both well-formed and equal, but
  [exec.get.compl.sched]/5.2 makes a scheduler without the query its own completion scheduler
  only when `envs` is not empty, and for every tag. So without an environment the schedule
  sender may not answer, while [exec.run.loop.types]/5 requires run_loop's to answer
  (`get_completion_scheduler<set_value_t>(get_env(schedule(sch))) == sch`, also [exec.sched]/5);
  and with one, the sender must claim the scheduler for `set_error_t` too, which
  [exec.run.loop.types]/5 excludes and [exec.get.compl.sched]/6 makes ill-formed to ask for a
  sender without error completions. libycxx answers per tag where the completions run on the
  scheduler (own test `execution/scheduler_query_consistency`).
- [exec.get.compl.domain]/2.3 asks the completion scheduler for its domain through `TRY-QUERY`,
  and /2.4's `default_domain` applies only when `attrs` is itself a scheduler: attributes whose
  completion scheduler has no domain of its own (`run_loop`'s, a program's) have no completion
  domain, though [exec.snd.general]/3 gives every sender with completions of a tag one (e.g.
  `then(schedule(sch), f)`), and [exec.sched]/6 requires the schedule sender's to match the
  scheduler's (`default_domain` given an environment). libycxx's run_loop schedule sender answers
  `default_domain` itself. The adaptors that transfer to a scheduler (continues_on, starts_on, on,
  affine) take the agents of their completions from the schedule sender's attributes, per tag (as
  [exec.run.loop.types]/5 makes run_loop's answer without an environment), and from the
  scheduler's own queries only when `schedule` can throw (DECISIONS §17).
- [exec.when.all]/15.1: the value completion `set_value(rcvr, values...)` is evaluated (not
  under `if constexpr`) whenever the disposition is `started`, also when `values_tuple` is
  `tuple<>` because some child has no value completion (/13). By [exec.snd.expos]/47 that makes
  `set_value_t()` a completion signature of, e.g., `when_all(just(1), just_stopped())`, which
  can never complete with a value; libycxx (and, presumably, the intent) leaves it out.
- [stoptoken.general]/1, [stopsource.general]/1: `bool operator==(const stop_token& rhs)
  noexcept = default;` is a defaulted comparison member without `const`, which
  [class.compare.default]/1 does not allow (GCC 16 and Clang 23 reject it); libycxx declares the
  `const` member (spec-coverage audit, part 3, D1).
- [exec.snd.expos]/43: `basic-sender::get_env()` returns `impls-for<Tag>::get-attrs(data,
  child...)`, but neither `default-impls` nor any `impls-for` specialization declares `get-attrs`
  any more: the name is used once in the draft and defined nowhere (part 3, D2). P3826R5 struck
  every `get-attrs` and gave the attributes in [exec.adapt.general]/3.2-3.3 (FWD-ENV of a single
  child's, else env<>) and [exec.snd.general]/3-4 (completion domain and scheduler per tag); the
  call in /43 is a leftover. libycxx reads /43 as those attributes (DECISIONS §17, "Attributes";
  own tests `execution/completion_attributes_adaptors`, `completion_attributes_when_all_let`,
  `domain_dispatch_through_adaptors`).
- [exec.snd.expos]/60-61 and /10, [exec.let]/2: inline-attrs (just, read_env, inline_scheduler)
  reports `get_scheduler(env)` as the completion scheduler, but the environment let gives the
  sender its function returns (SCHED-ENV) names only `get_start_scheduler` (and the scheduler's
  `get_domain`, when it has one). So, e.g., starts_on(sch, just()), whose let_value form starts
  just() on sch, would report the receiver's `get_scheduler` as its value completion scheduler,
  and an outer domain where sch has none. libycxx follows the wording for the factories; let and
  starts_on report only domains for the sender a let function returns (DECISIONS §17).
- [ptrtag.bits]/2 names `tagged_pointer_pair` and `tp.tagged()`: the class is `pointer_tag_pair`
  and the member `tagged_pointer()`.
- [ptrtag.pair.tagops]/2 uses `ptr` and `tag`, defined nowhere (meant: `pointer()` and `tag()`
  of `*this`); /3 twice names `pointer_tag_type` (meant: `pointer_tag_pair`).
- [ptrtag.pair.general]: the deduction guide `pointer_tag_pair(Ptr*) -> pointer_tag_pair<Ptr*>`
  has no constructor taking a pointer alone, so an initialization deduced through it always
  fails; libycxx declares it as written and adds no constructor
  (`ptrtag/deduction_one_argument.compile.fail`). The guide `pointer_tag_pair(Ptr*, TagT) ->
  pointer_tag_pair<Ptr*, bits-available<element-of<Ptr>>, TagT>` applies element-of to the
  pointee type (`pointer_traits<int>` has no `element_type`), so it can never be used; libycxx
  uses `bits-available<Ptr>`, the pointee's alignment (DECISIONS §9).
- [saferecl.rcu.domain.func]/4: `rcu_barrier` "blocks until E has been evaluated" for every E
  scheduled by an evaluation that happens before the call, with no exception for a call made
  from inside a scheduled evaluation: E is then also that evaluation itself (and those that
  called it), whose evaluation cannot complete before the call returns. libycxx evaluates
  everything else and returns. Inside a region, /4 with [saferecl.rcu.general]/5 makes the
  barrier block for ever after the caller retired something in the region (as `rcu_synchronize`
  inside a region, /2); no precondition says so (libycxx checks it as a hardened one).

## Performance
`bench/` times the hot paths against libstdc++ on both compilers and against libc++ with Clang;
`bench/RESULTS.md` has the full tables and every hypothesis tried. `bench/check` (nightly in
`full.yml`, DECISIONS §15) fails on a regression of a ratio to libstdc++ beyond 30% that repeats
in two confirmation runs; `bench/baseline.json` holds the ratios.

`<ycxx/cstring.hpp>` provides the opt-in `ycxx::memset_up_to` for short byte fills. It uses
masked stores when compiled for AVX-512BW and the ordinary compiler builtin on other targets,
for lengths above the supplied hint, and for lengths the compiler already knows.
`ycxx.extensions.cstring` and `ycxx.extensions.functional` expose the two groups separately.
`import ycxx.extensions;` exposes both through the same declarations as their headers.

Second pass (2026-10-07), largest changes (libycxx / libstdc++, GCC / Clang; libycxx / libc++):

| benchmark | before | after | vs libc++ before -> after |
|---|---|---|---|
| sort 1e6 int (random / sorted) | 1.05 / 1.05, 1.05 / 1.01 | 0.44 / 0.40, 0.09 / 0.15 | 2.45 -> 0.95, 8.9 -> 1.3 |
| stable_sort 1e6 int | 1.11 / 0.97 | 0.12 / 0.11 | 4.1 -> 0.38 |
| deque push_back / both ends + pop | 1.45 / 1.66, 1.56 / 1.70 | 0.65 / 0.66, 0.78 / 0.88 | 2.4 -> 0.88, 1.8 -> 0.98 |
| getline from istringstream / file | 4.5 / 4.5, 6.7 / 4.5 | 0.65 / 1.1, 0.85 / 1.3 | 2.8 -> 0.73, 2.6 -> 0.64 |
| from_chars double | 2.45 / 1.88 | 1.20 / 1.0-1.1 | 1.20 -> 0.6 |
| to_chars double fixed .6 | 1.44 / 1.36 | 0.35 / 0.52 | 1.47 -> 0.50 |
| dynamic_cast to intermediate (Ir) | 58M / 147M | 23M / 43M | 37M (libc++) |
| condition_variable / atomic notify, no waiter | 2.9 / 3.2, 7.4 / 7.8 | 0.16 / 0.21, 0.33 / 0.33 | 3.2 -> 0.18, 2.3 -> 0.11 |
| string SSO construct / copy | 0.60 / 1.26, 1.11 / 1.41 | 0.41 / 0.66, 0.37 / 0.75 | 0.98 -> 0.69, 1.54 -> 1.35 |
| find int / mismatch bytes / search bytes | 1.0, -, 1.3 | 0.6-0.7, 0.19, 0.05 | 1.9 -> 1.1, 4.7 -> 0.9, 1.2 -> 0.03 |
| hash<string> 12 chars (GCC) | 1.93 | 0.70 | 1.27 -> 1.03 |

Still slower than one of them (see RESULTS.md for the reasons): dynamic_cast across virtual bases
and cross casts (1.0-1.3x libstdc++, 1.5-1.9x libc++), map<string>.find (1.8x libc++ on Clang),
vector<string> push_back and copy (1.6-1.9x libc++, whose string is trivially relocatable),
regex construction (2.3x libc++), to_chars shortest and integers (1.3-1.7x libc++, Clang),
string operator+ on GCC (store forwarding), mutex ping-pong between threads (1.5-2x).

### First pass (2026-10-06)
`bench/` (manual, not in CI; DECISIONS §15) times the hot paths against libstdc++ on both
compilers; `bench/RESULTS.md` has the full tables. Before this pass 31 of 104 benchmark rows were
more than 1.5x slower than libstdc++ on at least one compiler; afterwards (on a noisy shared
machine) about 10, all listed in RESULTS.md. Largest changes (libycxx/libstdc++, GCC / Clang):

| benchmark | before | after |
|---|---|---|
| find byte (memchr) | 28.8 / 17.8 | 1.0 / 1.1 |
| shared_ptr copy+destroy | 12.8 / 1.9 | 1.0 / 0.1 |
| mutex lock/unlock | 2.0 / 2.5 | 0.1 / 0.2 |
| istringstream >> int / >> double | 5.0 / 4.6, 2.1 / 1.9 | 1.0-1.4 / 1.5, 0.5 / 0.8 |
| ostringstream << int, construct+str | 1.6 / 1.8, 1.9 / 2.0 | 1.1 / 1.0, 0.5 / 1.0 |
| dynamic_cast cross cast / failure / to intermediate | 5.0 / 4.1, 6.2 / 2.7, 2.9 / 1.6 | 1.5-2.0 / 1.6-1.9, 1.5 / 0.9, 1.1 / 1.0 |
| from_chars double | 4.1 / 3.5 | 2.2 / 1.9 |
| vector insert at front | 1.1 / 2.6 | 1.0 / 1.0 |
| make_heap + sort_heap | 1.6 / 0.5 | 0.9 / 0.4 |
| throw/catch int | 1.6 / 1.0 | 1.0-1.3 / 0.8 |
| regex construct | 1.6 / 1.2 | 0.7 / 0.6 |
| mt19937_64 + normal | 1.5 / 1.2 | 0.7 / 1.0 |

Stacked virtual diamonds no longer make handler matching and `dynamic_cast` exponential (18
levels: 29.7 s -> 0.01 s; libstdc++ 8.6 s). Remaining above 1.5x: deque push at the ends,
`from_chars(double)`, `to_chars` fixed with precision, Clang `dynamic_cast` across virtual bases
(anonymous-namespace type names have no `*` marker), GCC `string + "x" + string`.

## Open issues / next
- Every header of the C++26 library is provided (Phases 1-4 complete; `<meta>` needs GCC's
  `-freflection`, `<contracts>` GCC's `-fcontracts`). Own suite: no failures on either compiler (configurations above); the expected
  failures carry their reasons in the tests.
- **Decided (user, 2026-10-05): C names through `<string>` and `<cstdint>`.** Hosted `<string>`
  provides `EOF` (its transitive includes have `<cstdio>`, DECISIONS §19; `WEOF` comes with `<wchar.h>`),
  and `<cstdint>` also declares the global `::int64_t`... names, as libstdc++, libc++ and MSVC do.
  Hosted `<cstdint>` matches the target C library's fast 16- and 32-bit types and limits
  when `<stdint.h>` is available, including musl and glibc on Linux x86-64. It uses compiler
  predefines when the header is unavailable.
- **Transitive includes (user decision, 2026-10-07; DECISIONS §19).** On by default (what
  libstdc++ and libc++ both provide, measured by `tools/probe_transitive.py`, plus the reliances
  of the real-world projects and suites); `-DYCXX_NO_TRANSITIVE_INCLUDES` turns them off. Three
  libstdc++ tests that compile since then fail at run time and are not triaged yet (skipped with
  that said): `27_io/basic_filebuf/seekoff/*/11543` (`bad_cast` from a `basic_filebuf` with a
  program's `codecvt<char, char, MyState>`), `underflow/wchar_t/11544-1`, `-2` and
  `22_locale/codecvt/codecvt_unicode_char8_t` (tests/libstdcxx/TRIAGE.md).
- libstdc++ suite, still failing (tests/libstdcxx/TRIAGE.md, "Whole suite with the DejaGnu
  default"; every other failure is fixed, skipped or an expected compiler failure): the
  template-parameter name `C` vs. a user macro (bitset/cons/string_view{,_wide}.cc, DECISIONS §2).
  Fixed since: the locale facets (named-locale branch: money_get's optional symbol, time_get
  fields with failbit on entry, facet refs wraparound, unbuffered wide filebuf reads), the wide
  standard streams (C wide I/O when synchronized, DECISIONS §7) and
  `__cpp_lib_constexpr_exceptions` on GCC (DECISIONS §4; Clang cannot throw in constant evaluation).
- libc++ suite: the former gaps are closed: `import std;`/`import std.compat;` (DECISIONS §16;
  modules/std and std.compat pass on Clang) and senders/receivers (DECISIONS §17). support.limits
  execution.version and version.version are skipped (divergence: they expect older drafts'
  values, `__cpp_lib_senders` 202406L among them). (The `<wchar.h>` and
  `<stddef.h>` wrappers exist since the own-suite fixes.)
- Next (Phase 5): full libc++/libstdc++ sweeps with triage (tests/libcxx/TRIAGE.md,
  tests/libstdcxx/TRIAGE.md), fixing the libycxx bugs they find; then a whole-library review
  (performance passes done, see Performance).
- libstdc++ triage (A) fixed (outcomes in tests/libstdcxx/TRIAGE.md): `<compare>` CPO noexcept
  and `compare_three_way`'s constraint (LWG 3530); `less<>` & co. no longer take a rewritten
  `operator<=>` for a built-in pointer comparison; `std::ignore` from `<utility>`; `<bitset>`
  includes `<string>`; `tuple t(func)`; `<optional>` (const T assignment, `optional<T&>::value_or`,
  corresponding `==`/`!=`, `format_kind<optional<T>>`, PR 117858/104606 recursion, Clang reset
  workaround); `any_cast<T>(any*)` for non-copyable T; `basic_const_iterator` PR 112490. New
  macros: `apply`, `tuple_like`, `constexpr_functional`, `result_of_sfinae`,
  `freestanding_{cstdlib,execution,functional,memory}`, `start_lifetime` (Clang only); `div`,
  `ldiv`, `lldiv` are constexpr and `memalignment` exists.
- Constexpr exceptions (P3068): done for `exception`, `bad_alloc`, `bad_array_new_length`,
  `bad_exception`, `bad_cast`, `bad_typeid`, `bad_optional_access`, `bad_variant_access`, and
  `bad_expected_access`. Those the library throws are thrown from headers through `raise_with`,
  so GCC can throw them during constant evaluation; Clang 23 cannot throw during constant
  evaluation at all. Under -fno-rtti the six classes libsupc++ defines keep an out-of-line
  destructor, so they are not constexpr-destructible there (DECISIONS §4).
  The nine `<stdexcept>` classes are constexpr too (DECISIONS §4; under hosted -fno-rtti they
  also keep out-of-line destructors), and the library's
  `throw_out_of_range`/`throw_length_error`/... throw them during constant evaluation, so on GCC
  `std::string("ab").at(5)` can be caught in a constant expression. `__cpp_lib_constexpr_exceptions`
  is defined on GCC and undefined on Clang 23, which cannot throw during constant evaluation;
  `current_exception`, `uncaught_exceptions` and the `nested_exception` facilities are not
  constexpr in the draft (P3818; DECISIONS §4). On GCC `make_exception_ptr`,
  `rethrow_exception` and `exception_ptr_cast` work there too (DECISIONS §4). (`format_error` is constexpr.)
