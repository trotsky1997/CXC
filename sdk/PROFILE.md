# CXC language and runtime profile

A Linux application distribution can run inside the CX namespace or explicitly request a compatible host glibc. For the latter, the hosted driver derives the target sysroot from its installed `sdk/usr/lib/cx/lib/cxc/bin` path. `cxc --print-plan --json file.cpp` reports that choice. An explicit sysroot wins. A missing packaged C header or startup object stops the automatic selection. This path does not change the native frontend or grant sandbox access.

CXC ties its experimental dialect to a source snapshot, a patch series and runnable fixtures. C++29 remains a working designation. Wording, feature-test values, ABI and syntax can change. A probe, a passing regression suite or a feature-test macro alone cannot establish conformance to a future published standard.

## Selecting a profile

| Command | Meaning |
| --- | --- |
| `cxc app.cpp` | Default C++23 hosted compilation |
| `cxc -std=c++26 -freflection app.cpp` | C++26 mode and static reflection |
| `cxc -std=c++29 --experimental=contracts -fcontract-evaluation-semantic=enforce app.cpp` | Contracts with the enforcement policy selected explicitly |
| `cxc --experimental app.cpp` | C++29 with reflection, contracts and pattern matching |
| `cxc -std=c++29 --experimental=modules -c api.cppm` | Compile an interface, including its compiler-specific module file |
| `cxc --backend=native --emit-lowir small.cpp -o small.ir` | Use the native frontend and print LowIR |
| `cxc --print-plan --json -std=c++29 app.cpp` | Get the selected engine, revision, executable, runtime and actual argument array |

Use a fresh BMI cache when changing compiler, language flags or ABI. CX manages this automatically. If you use the driver directly, compile each module once per compatible option set and link its object alongside consumers. `import std;` requires compiling the matching SDK module source first. CX does this when it sees the import.

## Where to look for evidence

| Area | What is exercised | Sources and regression inputs |
| --- | --- | --- |
| Native cppgm | Language modes, embedded resources, character literal and suffix handling, labeled loops, jumps, constant evaluation and lowering | [Compiler](../dev/src), [shared tests](tests/common) |
| Experiments | `match` on scalars, guards, decomposition, optionals, variants, errors, values and references, branching and constant evaluation | [Pattern matching](gcc/cxc-match.inc), `match_*` and `bad_match_*` |
| Templates | Concept and variable template parameters, overload ordering, substitution failure, packs, defaults and constraints | [P2841 implementation](gcc/cxc-tt.inc), `ttp_*` and `bad_ttp_*` |
| Contracts and reflection | Virtual contracts with inheritance and separate translation units, constexpr diagnostics, reflection annotations | [Hosted changes](patches/01-gcc17-cxc.patch), `virt_*`, `reflect*` |
| Modules | Public/private definition domains, visibility, partition diagnostics, ownership and P1689 dependency scanning | [GCC patch series](patches), [module fixtures](tests/special) |
| Standard library | constexpr containers, smart pointers, math, algorithms, ranges, atomics, hardening and formatting | [Library changes](patches), [compile/run/reject cases](tests/hosted) |
| Supplemental library | Execution senders, hive, linear algebra, RCU, hazard pointers and SIMD | [Pinned components](vendor/sources.json), [headers](libstdcxx), [adaptations](install_support.py) |
| Strict and portable modes | Borrow flow through views, aggregate fields and closures, per-element initialization and guarded integer expressions | [Rules](../manual/safety.mdx), [positive and negative cases](tests/safety.py), [integer oracle](tests/portable.py) |
| Program ABI | Modules, separate object linking, streaming, container layout and ownership, runtime choice and freestanding entry | [End-to-end cases](tests/run.py), [memory helpers](runtime/memory.cpp) |

The exact fixtures live in [cases.json](tests/cases.json) and the driver section of the [test runner](tests/run.py). Rejected cases check process results and diagnostics, with compiler crashes treated as failures. The same case can run against both engines. The language profile is bounded by what those implementations support. For example, pattern matching is experimental and the native engine lacks the hosted engine's general standard-library support. Parallel execution policies may use serial paths. The bundled linear algebra headers supply a CPU implementation. Runtime tests cover actual examples, not every scheduling, floating-point or allocator combination.

### Draft revision checks

Run `python3 -I sdk/tests/run.py --cxc /path/to/cxc --match draft_ --json draft.json`.
These hosted fixtures use C++29 with experiments and report a paper identifier per case. Read the [Brno report](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/n5055.html) and the [Búzios report](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/n5071.html) for the adopted motions. The modes below are the ones used by CX for individual probes. Some changes are defect reports or also apply to the revised C++26 draft.

| CX probe mode | Paper | Representative check |
| --- | --- | --- |
| C++23 | P1949R6, P3658R1 | NFC and mathematical identifier boundaries on both frontends |
| C++23 | P2071R2, P2290R3 | Named and delimited escapes, including invalid inputs |
| C++23 | P3899R3 | Runtime overflow on these IEC 60559 targets and a rejected constant expression |
| C++23 | P3950R1, P3847R1, P3733R1 | Both coroutine returns, closure member order and named escapes |
| C++26 | P4466R2, P4101R1 | Transparent using declarations and consteval-only values with negative cases |
| C++26 | P3861R1, P4451R2, P4453R1 | Library types as template arguments, enforced contracts under ignore mode and scheduler allocator lookup |
| C++29 | P3822R2, P3248R5 | Conditional `noexcept` in a compound requirement and a pointer round-trip through `uintptr_t` |
| C++29 | P2953R5, P3424R2 | Invalid defaulted assignment signatures and throwing deallocation declarations |
| C++29 | P4206R0, P3154R3 | Constant wrapper deduction and the signed character stream diagnostic |
| C++29 | P2414R12, P2434R5, P3347R6 | Volatile access across reconstruction, pointer round trips after integer arithmetic, transport without dereferencing a released address |
| C++29 | P4354R0 | Decompose and run all three let adaptors using move-only callables |

Each positive program in this CX probe group must run and return zero. The eleven paired negative cases must produce their expected primary error and exit with status 1. The stream case explicitly promotes the deprecation warning to an error. Tests establish those examples only.

For lexical cases select `--match 'common|iso-identifiers'`. Both CXC frontends use Unicode 18.0.0 for the tested C++23 and later modes. CXC keeps GNU extension policy separate. The independent [Unicode check](tests/unicode18.cpp) covers normalization, identifier properties and character names. The pointer and sender probes exercise particular observable operations. They cannot establish correctness for every allocation history, optimization, interleaving or domain customization.

### Reference optional probes

Use `--match 'optional_ref_|opt_ptr|map_lookup'` with the hosted runner
above. The C++29 profile also includes the C++26
[P2988R12](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2988r12.pdf)
specialization `std::optional<T&>`. The positive probe checks rebinding,
independent copies, swap, exchange and reset in constant evaluation and
at runtime. Constructing `std::optional<const int&>` from a temporary
integer must select a deleted constructor. The C++29 working draft
probes cover [P3091R6](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/p3091r6.html)
associative lookup and [P4189R0](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/p4189r0.html)
pointer access. Each result names the paper that supplied the API.
The [Strict checks](../docs/strict-proof.md#reference-optionals-and-replacement)
apply an additional CXC lifetime policy to valid C++ programs.

### Type-erased views

The C++29 profile implements selected `std::ranges::any_view` operations
from [P3411R7](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/p3411r7.html),
adopted by [LWG Poll 5 in Búzios](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/n5071.html).
The checks below refer to the [N5070 working draft](https://github.com/cplusplus/draft/tree/n5070).
The existing [feature-test macro](https://github.com/cplusplus/draft/blob/n5070/source/support.tex#L496)
is `__cpp_lib_any_view == 202611L` in both `<ranges>` and `<version>`.

* [range.any.general, paragraph 2](https://github.com/cplusplus/draft/blob/n5070/source/ranges.tex#L2439-L2467)
  applies even to a default-constructed view. The element must be an
  object, `input` must be present, and the two reference types must have
  the specified common references. The difference type must be unqualified
  and signed-integer-like. Contiguous traversal requires the element's
  exact lvalue and rvalue reference types.
* [range.any.ctor, paragraphs 2–4](https://github.com/cplusplus/draft/blob/n5070/source/ranges.tex#L2575-L2649)
  separates overload constraints from the requirements on an actual
  construction. Tests check viewability and copyability of the stored
  target, and reject a source whose difference type is too wide.
  Constructing the target directly from an lvalue avoids an extra move
  that could throw. [Paragraphs 6–10](https://github.com/cplusplus/draft/blob/n5070/source/ranges.tex#L2653-L2695)
  govern copies, moves and copy assignment. A test counts copies and
  moves, verifies the empty moved-from view, and checks that a failed
  self-copy preserves the original.
* [range.any.iterator](https://github.com/cplusplus/draft/blob/n5070/source/ranges.tex#L2806-L2930)
  is exercised with a move-only, single-pass cursor, a distinct
  sentinel and a custom `iter_move`. Other probes traverse a contiguous
  borrowed target, sort through its erased iterator and use size hints.

Run the hosted examples and expected primary errors, then check macro
visibility independently in the earlier dialects.

```sh
python3 -I sdk/tests/run.py --cxc "$CXC_HOME/bin/cxc" --jobs 1 \
    --match 'any_' --json /tmp/any-view.json
"$CXC_HOME/bin/cxc" -std=c++23 -fsyntax-only sdk/tests/hosted/any_version.cpp
"$CXC_HOME/bin/cxc" -std=c++26 -fsyntax-only sdk/tests/hosted/any_version.cpp
```

These examples exercise selected constructors and iterators. They do
not establish every cross-specialization conversion or any guarantee
about allocation counts.

## Runtime boundaries

- `--runtime=auto` selects static C++ runtime support for an ordinary hosted executable. `--runtime=shared` requests the shared C++ runtime. `--runtime=static` selects static C++ runtime libraries. A static C++ runtime alone does not remove dependencies on the OS or C library.
- `--runtime=freestanding` disables default startup files and hosted libraries. The CXC archives supply startup, memory and string operations, compiler helpers, allocation and object lifetime hooks. The driver supplies libgcc, Kernel32 on Windows and the Windows synchronization import library for waits. Unreferenced archive members stay out of the executable. Use [ordinary main](tests/special/rt_main.cpp) or [supply a custom entry](tests/special/free.cpp). This x86-64 profile supports thread-local storage in the static executable. It omits exceptions, RTTI and dynamic TLS modules. See the [runtime guide](../manual/runtime.mdx).
- The [cxlib++ module](runtime/include/cx/std.cppm) exports a freestanding subset of `std` starting in C++23. [Container and ownership tests](tests/special/cxlib.cpp) run against the module and headers. [Numeric fixtures](tests/special/charconv.cpp) compare the hosted and freestanding implementations for the same dialect. [Contended smart pointers](tests/special/owners_thread.cpp) use OS threads in the harness to exercise the synchronization runtime. [Condition variables](tests/special/condition_variable.cpp) provide predicate waits, notifications and lock transfer to thread exit. [Relative waits](tests/special/condition_time.cpp) use a single monotonic deadline per `wait_for`, round positive durations up and recover the lock before returning. The module exports durations, their literals and `cv_status`. This subset omits absolute waits and stop tokens. The standalone thread finalizes its TLS objects before unlocking and notifying. The tests compare hosted and standalone observations without assuming that their destructor schedules agree.
- [Latches and reusable barriers](tests/special/coordination.cpp) are available as headers and through the freestanding `std` module in C++23 and later modes. The last arrival runs the nonthrowing completion, including phases without waiters. The barrier reuses the condition variable wait queue. [Guard tests](tests/special/coordination_guards.cpp) cover invalid counts and foreign, moved or consumed tokens.
- Hosted builds can use the bundled [C++ extension headers and named modules](runtime/include/cx). [One executable](tests/special/extensions.cpp) combines the JSON parser, tests, thread pool, process runner, TCP and cleartext HTTP/1.1 support.
- The Windows hosted compiler produces PE x86-64 UCRT programs. A native-engine ELF produced on Windows needs a suitable execution environment. The suite checks that file's format there. Linux also executes native ELF cases.
- Experimental interfaces, compiled modules and internal dumps can change between builds. Pin the compiler and the source record to reproduce a build.

## Reference material

The profile tracks the [WG21 working draft](https://eel.is/c++draft/), [WG21 standing documents](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/), [P2841R7](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2841r7.pdf), [private module fragments](https://eel.is/c++draft/module.private.frag) and [GNU C++ status](https://gcc.gnu.org/projects/cxx-status.html). The CXC patch series extends this particular GNU snapshot. GNU's status page describes upstream.
