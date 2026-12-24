# Program-local direct-call effects

The normal LowIR facts collector owns interproceduralEffects at the top level
of cxc.lowir-facts.v1. It consumes the existing local effect summaries and the
actual LowIR call graph; it does not change the Program or optimization choices.
The existing nativeStrictLifetime/nativeExceptionFlow fields are retained.

Identity is the current Program's lowir::SymbolId. No object-name matching,
cross-translation-unit identity, external body discovery or CTU cache is added.
Only direct calls to actual local function definitions consume a callee body
summary. External, unresolved and indirect targets keep their actual declared
call boundary and remain body-coverage gaps.

The graph walks the same linked instructions in laid-out blocks as local facts.
Detached instruction storage is not a call edge. All laid-out blocks contribute
structural may-effects, including blocks that another stage may find
unreachable; this is not an executed-path or invocation-count report.

For a consumed local definition, the analysis removes the generic declaration
read/write/unwind estimates from the caller's intrinsic domain and joins the
actual callee-body domain. The original localCounts remain unchanged. Recursive
SCCs use a finite boolean closure over unique local definition IDs. Recursive
calls do not sum or inflate static counts.

Every function row contains symbol, scc, recursive/reachesRecursion,
localSummaryAvailable, bodyCoverageComplete, allNonlocalCallsHaveBoundary,
reachableDefinitions, uncoveredCalls, localCounts, intrinsic and effects.
uncoveredCalls indexes the owning top-level calls array. Every call retains its
actual caller/callee/instruction, target kind, source location, boundary
presence, usesLocalSummary and read/write/unwind may-effects. An unavailable
local summary is conservative rather than a purity result.

Domain fields:
- observedLocalReads / observedLocalWrites: accesses in the function bodies in
  this domain. A propagated callee's slots remain owned by that callee; these
  fields do not remap them into caller storage.
- mayReadNonlocalMemory / mayWriteNonlocalMemory: unknown-address accesses and
  remaining declared/unknown nonlocal call effects.
- hasCalls, mayUnwind, mayHaveAtomicOperations.
- hasExplicitThrow, hasExplicitResume, hasDeclaredNoReturnCall: structural
  observations, not a proof that all paths throw, escape a handler or never
  return.

The propagation stage runs on CPU and says so independently of device selection
for other facts stages. A declared external readnone/nounwind boundary can
produce false read/write/unwind may-flags while bodyCoverageComplete remains
false. Boundary presence does not certify an external implementation.

Source units are in tests/gpu_lowir_interprocedural_effects_unit.cpp. They cover
normal Program/FunctionBuilder chains, SCC recursion and stores, callee-local
stack ownership, external unwind contracts, unresolved/indirect calls, absent
local material, detached instructions and the owning facts JSON contract.
The CPU target is the stage unit directory's lowir-interprocedural-effects;
the optional CUDA closure has the same test target. These are registered under
cxc-gpu-lowir-unit-build / cxc-gpu-stage-unit-build and the optional CUDA unit
aggregate. They were not compiled or executed in this source-writing task.
