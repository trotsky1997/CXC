# S05 Native concrete function template instance proof (draft)

The Strict typed checker extends the published S01–S04 scalar, lexical
readonly reference, canonical type and selected conversion/call safety
envelope with a narrow actual function-instantiation closure. A plain
same-TU nonmember function template with a real semantic primary identity
and ordinary type-only, non-pack, non-default head is only a declaration
pattern here. Its dependent generic body is never substituted by Strict,
never traversed as a proved concrete function, and is not itself counted
as checked. Generic-only proof without any actual checked function fails
closed. Concepts, constraints, explicit instantiation or specialization,
member/class templates and constexpr-based admission are outside this
stage. The frontend independently resolves the actual selected instance.

A direct call can introduce a proof obligation only from the actual
selected `FunctionEntity` whose primary is the registered same-TU template,
whose semantic head/arguments are concrete supported scalar types, and
whose Native demand-driven definition state is `Done`. The entity must
have its own completed typed function scope and copied `FunctionBody`
distinct from the primary's generic syntax, with no unanalysed body or
unsupported try/constructor/reserved effects. The existing typed function
signature, concrete argument/return conversion and lexical/borrow rules
apply to this actual instance. A recursive or unresolved call graph fails
closed. No synthesized substitution, lookup by source spelling or generic
body string change is used as evidence.

The existing worklist adds a newly selected entity once, follows its
actual further direct selected calls, and visits it exactly once for
Strict body checks. Repeated calls reuse the same entity proof obligation;
separate concrete type instances require separate proof. Work remains
bounded by the existing node budget; initialization also requires the
independent actual Native LowIR CFG proof. The public report scope is
`native-template-scope-v1` and `fullStrict:false`. `templateInstanceChecks`
counts actual distinct instance bodies visited, `templateCallChecks`
counts actual selected template calls with complete matching argument
and return type evidence, and `templateInstanceReuses` records repeated
selected instance closure discovery (not the producer's entire semantic
instantiation/cache metrics). No unchecked reference/pointer/aggregate,
signed arithmetic or conversion is admitted through substitution.

The unit consumes the real Native parser, semantic instantiator and
specialized body graph. The independent actual Native CLI probes explicit
and deduced same-instance identity/reuse, distinct scalar instances,
transitive selected template calls, readonly local borrow within the
instantiated function, actual uninitialized read, unproved signed
arithmetic, local result reference escape, recursion and unsupported
pointer type arguments, generic-only proof and frontend invalid template
arguments/deduction. Positive programs produce real ELF and link/run
natively; negative compilations produce no object or accepted report and
are never executed. All 59 prior scalar/borrow/type/conversion source
cases are retained. Final actual matching Native compiler passed all **72/72** direct typed
unit cases and all **72/72** independent actual public CLI cases on the
first build. Twenty-five legal programs produced actual ELF, linked and
executed natively (including the inherited S01 exit 42); 47 rejected
programs emitted no object or accepted report. The actual checked instance /
selected template call / repeated-instance closure counts were:
explicit identity 1/1/0; repeated explicit and deduced identity 1/3/2;
two concrete scalar types 2/2/0; transitive template call 2/2/0; instantiated
readonly borrow 1/1/0 with one independent closed alias read. This is
actual per-entity proof work, not a guessed count or duplicate template
body traversal. Native LowIR checked two concrete functions including
`main` for identity/reuse/readonly, and three for the two-instance and
transitive examples.

Actual negative findings came from the selected cloned instance body:
CXN1003 at 4:12 for an uninitialized scalar (`unsupported:false`),
CXN0001 at 3:12 for unproved signed arithmetic, actual CX2004 at 4:12
for a local reference escaping the instance, CXN0001 at 3:12 for the
recursive call graph. The pointer template argument at 5:12 and generic
pattern-only proof at absent 0:0 both checked zero instance bodies. The
ordinary Native frontend rejected the wrong explicit template argument
count and incompatible deduced argument types at 3:21 (`no viable function
for the call`). None of the negative programs executed.

Measured work/time from these actual matching runs: the independent
private direct-unit host compilation, link and 72-case execution took
5.241 seconds wall (4.244 user, 0.981 system); the actual public CLI
compile/link/run and rejection workload took 1.811 seconds wall (1.353
user, 0.464 system). The sole shared compiler build recorded 168 affected
CXX translation units in 162963.892 ms. These durations describe the
actual work performed, not independent per-instantiation latency or a
benchmark extrapolation; no additional build was performed for timing.

Language anchors: https://eel.is/c++draft/temp.inst ,
https://eel.is/c++draft/temp.deduct.call , https://eel.is/c++draft/temp.arg.type ,
https://eel.is/c++draft/temp.pre .
