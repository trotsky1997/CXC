# S09 CXCfronted typed LowIR and scalar control flow

Exact base published milestone/0.1.0-m2-s08. S09 only: PA8 model,
typed reader/writer, actual procedural scalar lowering and CFG foundation
(PA10). The existing native producer retains actual FunctionEntity to
physical function definition identity. Before a bounded Strict report can
be accepted, the actual complete constructed program must pass its LowIR
structural/type validator and every emitted checked source definition must
complete actual scalar initialization CFG analysis. This is not a
class/object/layout/ABI/backend completion (S10+).

Actual current bounded typed source control-flow subset: ordinary selection
and previously proved scalar scopes, finite int32 zero-initialized
literal-bounded counted for with typed same-entity increment and protected
induction variable, false while and do-while (zero/one trip), active
lexical break/continue with selected experimental C++29 named target.
Unknown loop or target, unproved numeric control, arbitrary goto, and
unproved repeated automatic local storage lifetime remain fail closed.
This is deliberately not a generic loop invariant/termination or object
lifetime theorem. Actual CFG dataflow merges may-invalid facts on incoming
paths and requires initialized reads; no report may count typed source
checks as missing runtime body proofs.

Canonical public Native emit lowir now uses the actual explicitly selected
native source environment (no forced host header mode), validates the
constructed program, and writes through the existing staged-file transaction
without building a second full IR string. Selected source/header output
aliases and invalid multi-TU programs cannot replace the destination.
Standalone reader/writer validates its actual external program, rejects
input alias and atomically publishes only complete output. Private PA
course entry retains its distinct hosted reference environment; it is not
a public fallback. Independent ordinary LowIR text remains untrusted and
is not admitted as Native Strict source.

New current policy scope native-cfg-scope-v1. Numeric edition and prior
actual source/runtime/constant-only identity retained. typed loopProofChecks
and controlTransferChecks account for admitted actual control facts.
validatedLowIR is true only after actual constructed validation. Physical
cfgBlocks/cfgInstructions counted once per actual body. cfgNodes/cfgEdges
are actual initialization graph sizes summed across necessary scalar-slot
partitions (one entry seed per graph), not asserted unique machine blocks.
cfgWorkSteps/cfgEdgeWorkSteps/cfgRounds are actual CPU transfer evaluations,
incoming-edge reads and synchronous sweeps, also on convergence failure.
Current CPU work instrumentation does not claim any CUDA work.

References: CXC PA8/lowir.md and PA10 are controlling specs. For related
primary IR and dataflow design references see
https://llvm.org/docs/LangRef.html (basic blocks and phi edge rules) and
https://clang.llvm.org/docs/DataFlowAnalysisIntro.html (joins and iterative
dataflow). The implementation remains CXC's own LowIR and proof.

Stage gates: direct may-invalid join/backedge and malformed/resource unit,
actual original PA8 reader/writer and PA10 scalar procedural reference
cases, distinct Native LowIR transactional CLI, independent instrumented
multi-partition diamonds/control and strict rejection, actual bounded
native ELF/internal link/runtime and CX dogfood. Measure actual compile
and necessary build work, only fix observed repeated work and retain
same-source exact semantics. No external frontend or new S10/S11 feature.
Initial real dependency build 155 C++ units / 103,132.910 ms. Actual
17/17 original selected PA8/PA10 (298.938 ms); standalone canonical
Native LowIR emitter/reader transaction passed including actual bad
second TU at 1:21, source and physically included header alias, actual
reader self-alias, malformed input and preserved destination. Lane4
actual 126/126 direct and 133/133 public (50 real Native ELF/internal
link/run, 63 Strict rejections,20 frontend rejections).
The independent trace initially passed 8/8: 256 diamonds,70 scalar
slots, 2 real partitions; positive 3,096 graph nodes / 3,606 edges /
2,056 logical synchronous rounds caused 3,182,688 actual transfer
evaluations and 3,706,968 predecessor reads (80.780203 ms observed).
The negative late uninitialized merge rejected x69 at 330:10, with
3,094 nodes / 3,606 edges / 2,060 rounds, 3,186,820 transfer evaluations
and 3,714,180 edge reads (78.157867 ms), after actual valid IR. The
1,025-slot case rejected at 1:1 prior to materializing the graphs.

This observed repeated full sweep justifies a CPU sparse synchronous
frontier, not a generic unrelated optimization. Initial round still
evaluates all nodes. Each later round evaluates only the deduplicated
successors of actually changed previous-round nodes with a lazily built
transpose. A round reads the prior snapshot for every active node,
collects changes, then commits them and forms the next frontier. No
within-round asynchronous propagation. Preserve exact logical final
unchanged round, maximum-round failure and changed-last-round partial
values, including zero budgets and empty graphs. Actual transfer and
incoming-read counters stay defined as before. Report separate
cfgScheduleNodeSteps (initial enqueue, prefix/cursor entries, active
dequeue, changed commit and actual enqueue) and cfgScheduleEdgeSteps
(two reverse-index edge passes and successor dispatch); no extra
scheduler work is hidden inside the transfer-evaluation reduction.
GPU path unchanged, no claim about GPU speed. Same source workload and
exact original rounds must pass before recording improvement; direct
64-node chain unit checks expected transfer visits 127, incoming edges
126, scheduling edges189 and exact 65-round closure. Initial logs retained.

Final sparse solver corrective dependency build 152 affected C++ units
in 101,469.419 ms, linked actual CXC and cppgm; independent LowIR reader
was already exact and unchanged. The actual direct graph unit passed
the may-invalid diamond (4 logical rounds,7 transfers,8 incoming reads),
cyclic entry invalidation, malformed predecessor, convergence limit,
zero/empty cases and the 64-node chain: 65 logical rounds,127 transfers,
126 incoming reads,447 scheduler node steps and189 scheduler edge steps.
Its timing wrapper had a text/bytes logging mistake after the unit had
printed PASS; do not claim a direct unit elapsed observation that was
not recorded. The unchanged original CPU solver unit actually linked
and executed successfully in 411.298 ms; report/atomic external writer
unit actually linked and executed in 1,234.810 ms. Prior original
17/17 PA8/10 and canonical transactional emitter/reader results remain
valid (the final change is only the CFG solver and its report fields).

The same actual 256-diamond and 70-slot trace final 8/8. Positive graph
3,096 nodes/3,606 edges, 2,056 logical rounds unchanged. Actual CPU
transfer evaluations 3,182,688 -> 6,174 and incoming reads 3,706,968 ->
7,196. New actual scheduler 21,620 node steps +10,802 edge steps, so
inclusive measured solver operations 6,889,656 -> 45,792 (99.335% fewer).
This includes the two reverse-edge construction passes and dispatch
reads not present in the original. Counters describe these enumerated
operations, not all CPU instructions or allocation cost; elapsed
80.780203 -> 20.485609 ms on the same actual observed workload, no
general timing guarantee. Negative late merge remains exact CXN1003 at
330:10, 2,060 logical rounds unchanged, inclusive operations
6,901,000 ->45,813 and observed elapsed78.157867 ->18.986237 ms.
1,025-slot cap still fails at1:1 before graph materialization. The
initial reader fixture corrected only the expected existing diagnostic
order to reader-format line (actual dangling block at line3); preserved
first raw receipt. No production correctness gate was relaxed.

Final exact shared scope 126/126 direct and133/133 actual public CLI,
same 50 legal native ELF/internal links/runs,63 Strict rejections and20
native frontend rejections. Scope suite actual graph transfer visits
6,492 ->1,303, incoming reads6,509 ->1,280, logical rounds441 ->441
(inclusive scheduler costs for the large independent workload above).
Named outer target actual work880 ->72, exact typed proof2 and transfers2,
same runtime42; true zero-trip, early break and outer named continue
leave uninitialized reads rejected at4:12,7:12,9:12; loop-local
uninitialized lifetime unsupported at4:9. Initialized loop-local
storage is actually assigned each admitted lifetime. No newly admitted
unproved arbitrary lifetime or loop, no S10/S11 claim. Final direct
scope unit/link6.049 s, public CLI3.268 s.

