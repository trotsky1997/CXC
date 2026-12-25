# S06 Native concepts, constraint caching and specialization work

The independent S06 runner uses the actual Native
`cxc emit semantics --stats` producer. It extends the existing PA15
concept-normalization-DAG shape (C0 through C24, with repeated child
edges) to 512 groups of four concrete calls. Two constrained primary
function templates have distinct result types. The shared C24
constraint accepts int and bool, and its refinement with
`sizeof(T)>1` is more constrained, accepting only int among these
two. The exact emitted callee/result/argument types must show the
refined winner for 1024 calls and the base candidate for 1024 calls.
The normalized graph shares repeated edges instead of unfolding
2^24 occurrences. Actual predicate requests, cache hits/evaluations,
atomic checks, normalization requests/builds/hits, atom requests,
subsumption requests/hits/evaluations/steps and viable candidates
are measured from the real production compiler.

See C++23 [temp.constr.normal](https://timsong-cpp.github.io/cppwp/n4950/temp.constr.normal),
[temp.constr.constr](https://timsong-cpp.github.io/cppwp/n4950/temp.constr.constr)
and [temp.constr.op](https://timsong-cpp.github.io/cppwp/n4950/temp.constr.op)
for shared atomic identity, mappings, conjunction/disjunction and
short-circuit satisfaction. The actual two-template workload uses
only basic constraints and fixed type sizes, not arbitrary constexpr
execution. Its input-derived bounded work distinguishes real cached
reuse from repeated evaluation, rather than imposing unrelated
time thresholds or comparing another compiler.

A separate class-template type-only workload requests each of four
forms 512 times: primary, pointer partial, more-specific const-pointer
partial and explicit bool specialization. All 2048 actual semantic
type aliases must match the correct selected type. Pointer types are
only template argument shapes; no pointer values or class objects
are created. Only the three implicit class bodies should be needed.
Actual candidate/match/selection and partial-order counters must stay
bounded by the few distinct types, not the repeated alias queries.
C++23 [temp.spec.partial](https://timsong-cpp.github.io/cppwp/n4950/temp.spec.partial)
specifies match and ambiguity selection.

The independent negative cases are: false left operand short-circuits
a type requirement, a concrete missing-member type requirement fails
satisfaction, distinct source atomic constraints with the same truth
remain ambiguous, and two competing partials are ambiguous. These
must fail the real semantic gate and publish no output; no rejected
source executes. The atomic source-position check is about actual
distinct atomic origin, not token spelling or equal boolean results.

The final resource negative uses 21 disjunction pairs of distinct
concept declarations (42 shared atoms) in forward/reversed conjunctions.
It genuinely reaches the producer's bounded subsumption work path
rather than the same-node/operand shortcut or the small shared-atom
bitwise path. The explicit 2^22 work budget must fail closed rather
than hang or choose an unproved overload; no output is published.
Every compiler child has its own 8 MiB stack limit. The real runner
records monotonic process elapsed nanoseconds; successful invocations
also expose parse/analyze/print phase times and resource usage from
the production compiler. These are actual operation/time observations,
not unrelated baselines or general build-speed claims.

```sh
python3 dev/tests/native_s06_constraints_trace_cli.py \
  --compiler /path/to/cxc --strace "$(command -v strace)" \
  --audit-log /path/to/constraint-exec.log
```

Explicit `--without-process-audit` runs the real gates without claiming
exec tracing when cloud ptrace is denied. A separate permitted WSL
audit records actual executable attempts; strace elapsed includes
its tracing overhead. Strict selected constrained/specialized scalar
bodies are verified by the independent Strict proof fixture, not
inferred from ordinary semantics.

The exact S06 cloud Native CXC passed the entire independent runner
(exit 0). The two positive workloads emitted every expected typed
selection. Actual producer work:

| Counter | Concept DAG | Partial selection |
| --- | ---: | ---: |
| Selected calls / typed alias queries | 2048 | 2048 |
| Visited overload candidates | 4096 | 0 |
| Viable overload candidates | 3072 | 0 |
| Concrete constraint requests | 4198 | 0 |
| Predicate cache hits / evaluations | 4142 / 56 | 0 / 0 |
| Dependent predicate results | 51 | 0 |
| Atomic checks | 106 | 0 |
| Normalization requests / hits / builds | 55 / 27 / 28 | 0 / 0 / 0 |
| Atom requests / hits | 2 / 0 | 0 / 0 |
| Subsumption requests / hits / evaluations | 4096 / 4094 / 2 | 0 / 0 / 0 |
| Actual subsumption work steps | 6 | 0 |
| Class template requests / hits / entities | 0 / 0 / 0 | 2049 / 2045 / 4 |
| Completed class / function bodies | 0 / 2 | 3 / 0 |
| Partial candidates / matches / selections | 0 / 0 / 0 | 6 / 3 / 2 |
| Partial-order requests / hits / evaluations | 0 / 0 / 0 | 4 / 2 / 2 |

The repeated concept graph resolves with only 56 actual concrete
predicate evaluations and two normalized atom identities despite the
24 levels of logically repeated edges. The two real subsumption
evaluations use six measured work steps; subsequent queries reuse
their result. The partial comparison cache similarly reuses two
results across four requests, and repeated aliases do not repeatedly
instantiate or match partial candidates. These input-relative counts
show no duplicate concrete constraint evaluation requiring a
speculative optimization.

The false-guard and missing-type-requirement inputs both truly
rejected at their source 4:10, with two atomic checks, zero viable
candidates and no output. Distinct-origin atomic ambiguity rejected
at ambiguous.cpp:6:10 with two viable candidates and two actual
subsumption evaluations; no function body was instantiated.
Partial ambiguity rejected at the actual first template-id point
partial-bad.cpp:4:11, with two partial matches, two ordering evaluations
and no selection. The distinct-class alias selections remain correct.

The reversed 42-atom shared constraint pair actual resource run
rejected at budget.cpp:45:9, exactly **4194304 charged work steps**, one
subsumption evaluation and no instantiated function body. This
observes the newly bounded real production path; the earlier unbounded
algorithm was not executed for an unnecessary baseline. The exhausted
query does not cache a false implication or publish a semantic dump.

Actual monotonic process elapsed: DAG 45.233685 ms (producer
parse 24.0629 ms, analyze 8.72415 ms, print 4.07797 ms; 524288 arena
bytes / 9396 KiB peak RSS); partial aliases 36.313770 ms (parse
27.3749 ms, analyze 3.05272 ms, print 0.681692 ms; 262144 arena bytes /
9652 KiB peak RSS). False guard 4.284867 ms, missing requirement
4.714952 ms, atomic ambiguity 5.307511 ms, partial ambiguity 4.527656 ms,
and resource exhaustion 558.436992 ms. These are actual durations of
these particular compiler invocations, not a general build benchmark
or a before/after wall-clock speed claim. The cloud executable audit
was not observed; the permitted independent WSL strace run is the
remaining no-foreign-exec observation.

No S07+ claims.
