# S40 actual input plan range and guarded three-parameter LP64 addition

The real `dev/cxc_interpret_input_plan.h::plan_interpret_inputs` previously
validated frontend nonempty, offset nonzero, offset at most actual argv
size, then count at most remaining argv extent. Later it formed the
suffix iterator by repeating `frontend.begin()+rest_offset+rest.size()`.
The shared actual pure helper `dev/src/support/checked_input_range_end.h`
now returns 0 exactly for an invalid range (offset 0, offset > total, or
count > total-offset), otherwise the nonzero checked end. Nonempty
frontend follows from a valid nonzero offset <= total, so the original
failure semantics are preserved including count zero. The planner caches
the actual `rest_end` once and uses it for the actual suffix iterator;
no extra allocation or rescanning. This is a narrow arithmetic proof of
the production scalar boundary, not a claim for dynamic container memory,
raw pointers, per-element iteration or entire input planner.

Previous actual selected compiler Strict compile-only refused at actual
helper line 9:12, CXN0001 unsigned LP64 operation outside existing
comparison/subtraction/guarded-addition scope, 9.264242 ms; no object.
Actual ordinary same-source LowIR observation 6.815147 ms without
execution: three exact I64 parameters and one-write typed spills; actual
`cmp eq offset,0`, `cmp ugt offset,total`, `sub total,offset`,
`cmp ugt count,remainder`, each safe false branch reaching actual Add of
same offset and count parameter origins. Twelve actual literal boundary
calls, including UINT64_MAX and wrap-refusal. No huge vector constructed.

New typed admission distinguishes the existing two-parameter fixed
PTRDIFF allocation guard from exact three-distinct unsigned LP64
parameter source functions. Add operands must be different direct actual
parameters; all three formal parameters and result are actual LP64
unsigned values in same-TU concrete runtime scope. No pointer result or
arbitrary computed addition operand. Actual source-operation identities
remain independently reconciled with LowIR. The solver's extra state is
limited to functions with this new actual Add: fixed small bitsets for
ordered parameter pairs, triples and nonzero facts, exact immutable
parameter spill/loads. The actual nonzero offset branch records its
sentinel condition. Only a true must fact offset<=total on every path
allows the actual matching subtraction total-offset to identify an
unwrapped remainder. The safe branch of actual comparison of the third
distinct count with that specific remainder records the exact triple
relation. Add requires both exact offset/count origins, the matching
third-total relation and actual nonzero offset. Merges intersect all
facts; no mutable slot/address escape or arbitrary loop. Existing fixed
allocation guard narrow proof unchanged. Independent actual source,
LowIR, ABI/MIR/machine/ELF checks, exact operation counters and bounded
work are still required.

Direct unit covers both actual safe edge orientations, unguarded,
missing nonzero/first bound, wrong edge/complement, merge, mutated
origin, and wrong Add identities. Actual source gate has twelve boundary
outcomes, internal link/run42 and seven precise guard refusals. Independent
wider production-helper relay and stale parameter fixture separate.
Actual shared candidate tests pending. No full self-bootstrap claim.

## Actual first shared candidate gate

The compatible maintenance build (6 actual CXX actions plus link) took
14.698783317 s; compiler 39,235,248 B. Fresh explicit combined
freestanding-runtime installation accepted on the first attempt in
285.066082 ms. This is a maintained producer, not a selfhost generation.
The direct actual source gate passed all ten actions first time in
99.470693 ms: Native Strict source compile 9.533604 ms, actual two
functions, 12 selected calls, 15 typed/LowIR comparisons, one
typed/LowIR subtraction, one typed/LowIR range addition, three actual
guard edges, 17/17 proved integer rules with 644 work steps and 210
state cells. Existing two-formal allocation addition counters zero.
Physical machine accepted 118 instructions, 477 code bytes, 3,800 B
object; LowIR/ABI/MIR/machine/object accepted. Actual internal link
4.702862 ms, two objects, 22 validated relocations, 4,096 B executable;
target returned 42 in 0.225347 ms. All seven invalid guard controls
refused with actual CXN0001 and preserved prior artifact; no fallback.
Direct LowIR unit first pass 11/11 (maintenance unit link 1.498509926 s,
run 4.143806 ms). Independent wider real helper fixture remains a
separate downstream gate.
