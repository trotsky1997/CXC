# CXC language and runtime profile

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
| C++23 | P3950R1, P3847R1, P3733R1 | Both coroutine returns, closure member order and named escapes |
| C++26 | P4466R2, P4101R1 | Transparent using declarations and consteval-only values with negative cases |
| C++26 | P3861R1, P4451R2, P4453R1 | Library types as template arguments, enforced contracts under ignore mode and scheduler allocator lookup |
| C++29 | P3822R2, P3248R5 | Conditional `noexcept` in a compound requirement and a pointer round-trip through `uintptr_t` |
| C++29 | P2953R5, P3424R2 | Invalid defaulted assignment signatures and throwing deallocation declarations |
| C++29 | P4206R0, P3154R3 | Constant wrapper deduction and the signed character stream diagnostic |

The runtime fixture for each paper must return zero. For the six negative fixtures, a specified primary error must be present and the driver must return 1. The stream case explicitly promotes the deprecation warning to an error. Tests establish those examples only.

## Runtime boundaries

- `--runtime=auto` selects static C++ runtime support for an ordinary hosted executable. `--runtime=shared` requests the shared C++ runtime. `--runtime=static` selects static C++ runtime libraries. A static C++ runtime alone does not remove dependencies on the OS or C library.
- `--runtime=freestanding` disables default startup files and hosted libraries. The CXC archives supply startup, memory and string operations, compiler helpers, allocation and object lifetime hooks. The driver supplies libgcc, Kernel32 on Windows and the Windows synchronization import library for waits. Unreferenced archive members stay out of the executable. Use [ordinary main](tests/special/rt_main.cpp) or [supply a custom entry](tests/special/free.cpp). This x86-64 profile omits exceptions, RTTI and general TLS support. See the [runtime guide](../manual/runtime.mdx).
- The [cxlib++ module](runtime/include/cx/std.cppm) exports a freestanding subset of `std` starting in C++23. [Container and ownership tests](tests/special/cxlib.cpp) run against the module and headers. [Numeric fixtures](tests/special/charconv.cpp) compare the hosted and freestanding implementations for the same dialect. [Contended smart pointers](tests/special/owners_thread.cpp) use OS threads in the harness to exercise the synchronization runtime.
- Hosted builds can use the bundled [C++ extension headers and named modules](runtime/include/cx). [One executable](tests/special/extensions.cpp) combines the JSON parser, tests, thread pool, process runner, TCP and cleartext HTTP/1.1 support.
- The Windows hosted compiler produces PE x86-64 UCRT programs. A native-engine ELF produced on Windows needs a suitable execution environment. The suite checks that file's format there. Linux also executes native ELF cases.
- Experimental interfaces, compiled modules and internal dumps can change between builds. Pin the compiler and the source record to reproduce a build.

## Reference material

The profile tracks the [WG21 working draft](https://eel.is/c++draft/), [WG21 standing documents](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/), [P2841R7](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2841r7.pdf), [private module fragments](https://eel.is/c++draft/module.private.frag) and [GNU C++ status](https://gcc.gnu.org/projects/cxx-status.html). The CXC patch series extends this particular GNU snapshot. GNU's status page describes upstream.
