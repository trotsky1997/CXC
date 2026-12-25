# S05: Native primary-template identity and actual instantiation work

The independent S05 runner uses the actual Native
`cxc emit semantics --stats` producer. It extends the existing PA14
repeated implicit-call contract without needing aggregate objects.
Three concrete types (int, unsigned int, bool) are requested by
deduction, explicit type arguments, equivalent aliases, and the nested
type alias of a primary class template. Each of 1024 groups contains
twelve concrete calls and three class alias queries. All 12288 exact
selected function signature/argument pairs in the emitted semantic
view must correspond to just three canonical instantiated functions.
The actual producer counts canonical key requests, returned/cached
entities and completed bodies; it must demand each of those three
function bodies just once. The class side similarly makes 3072 member
type queries and forms one intentionally undemanded `Tag<long>` type.
Only the three queried class definitions may instantiate. One unused
function template must never instantiate. The distinction between
entity formation and definition demand follows C++23
[temp.inst](https://timsong-cpp.github.io/cppwp/n4950/temp.inst) and
[temp.deduct](https://timsong-cpp.github.io/cppwp/n4950/temp.deduct).
No explicit or partial specialization, concepts, constexpr execution,
class object, pointer value use, or later template feature is tested.

Every meaningful compiler invocation records actual monotonic elapsed
nanoseconds around the process, and the successful workload includes
real producer parse, analyze and print phase times and resource counters.
These are the actual execution durations and measured operation counts of
the fixed workload, not a synthetic benchmark, repeated warm-up, or a
performance threshold. A trace under strace includes its overhead and
must not be compared as if it were a bare compiler invocation. If the
actual instrumentation identifies redundant template work, only the
relevant source is corrected and this same acceptance workload is run
against the changed compiler; any observed time difference describes
these invocations and not general build speed.

Conflicting type deduction and too many explicit type arguments fail
at the actual call sites without forming a concrete erroneous function
entity or publishing a semantic dump. A separate intentionally unbounded
compile-time primary-template demand grows the argument type by one
pointer layer at each instantiation; no pointer values are dereferenced
or created at runtime. The actual Native instantiation-depth limit is
2048, with rejection on the attempted 2049th entry. C++23
[temp.inst](https://timsong-cpp.github.io/cppwp/n4950/temp.inst) defines
recursive-instantiation depth as implementation-defined. The runner
restricts its own child compiler to an 8 MiB stack and requires an actual
diagnostic instead of a process signal; none of these failing programs
is executed. No semantic output may appear for a negative input.

Reproduce against the exact S05 Native compiler:

```sh
python3 dev/tests/native_s05_template_instantiation_trace_cli.py \
  --compiler /path/to/cxc --strace "$(command -v strace)" \
  --audit-log /path/to/template-instantiation-exec.log
```

An explicit `--without-process-audit` run collects the genuine
template semantic, resource, and elapsed results if cloud ptrace is
denied. A separately permitted WSL process audit attests actual no
foreign executable attempts. Strict concrete scalar body proof is
verified separately in its owning S05 fixture.

The exact cloud S05 Native candidate passed every independent gate
(exit 0). The successful workload actually emitted all 12288 selected
call signatures and source argument types. Real production counters:

| Counter | Equivalent primary-template workload | Growing-depth rejection |
| --- | ---: | ---: |
| Resolutions | 12288 | 2049 |
| Canonical instance entities (all) | 7 | 2049 |
| Unique definition demands | 3 | 2049 |
| Function template requests | 12288 | 2049 |
| Function template cache hits | 12285 | 0 |
| Function template entities | 3 | 2049 |
| Class template requests | 3073 | 0 |
| Class template cache hits | 3069 | 0 |
| Class template entities | 4 | 0 |
| Function body requests | 3 | 2049 |
| Completed function bodies | 3 | 2048 |
| Class body requests | 3 | 0 |
| Completed class bodies | 3 | 0 |
| Body reuse/in-progress counters | 0 | 0 |
| Peak attempted instantiation depth | 1 | 2049 |

All 12288 function requests matched the number of written calls;
all 3073 class requests matched the 3072 written class alias queries
and the single undemanded class type. There was no duplicate body
dispatch and no eager definition of the undemanded class entity.
No measured redundancy of this template path required speculative
optimization. The growing-argument primary template hit the configured
depth exactly, emitted depth.cpp:1:30 (template instantiation nested
too deeply), and published no semantic dump. Inconsistent deduction
and wrong template argument count each rejected at their actual
3:10 source point; both had no canonical function instance or body
and left no output.

Actual monotonic compiler process elapsed for the equivalent workload:
300401750 ns (300.401750 ms), with producer parse 227.260 ms, analyze
38.0138 ms, and print 25.7331 ms; semantic arena 2097152 bytes,
peak RSS 22692 KiB. The three negative invocations observed 5303422 ns
(deduction mismatch), 4506528 ns (incorrect template argument count)
and 17151877 ns (depth rejection). These are actual durations of
this specific compiler workload, not a before/after speed improvement
or a general build benchmark. The dominant phase in this invocation
is parsing the large repeated input, outside the current template
reuse repair scope. The cloud process audit was explicitly not observed;
the permitted separate WSL audit remains necessary before claiming
actual no-foreign-exec observation.

No S06/S07 or later-stage claims.
