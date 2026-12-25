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
Actual results pending.
