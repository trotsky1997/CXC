# S40: actual production checked uint64-to-uint32 limit

Two real production callers now share the same dependency-free (except
actual cstdint) support/checked_u32_limit.h function. The Native optimizer
parse_inline_limit parses a real unsigned long, checks nonzero and <=
UINT32_MAX and assigns one of four inliner resource limits. Actual
ProgramLowering::debug_location formerly checked line/column both nonzero
and <=UINT32_MAX, then cast them. The shared uint64_t helper maps both
zero and overflow to zero and only casts on the <=UINT32_MAX branch;
both real call sites reject zero unchanged. No host data model narrowing
before the guard (the input is uint64_t), no broader pointer or allocation
proof, no fake whole compiler self-host claim.

The exact preceding actual compiler rejected the exact newly extracted
production header witness: actual compile rc1 in 35.201734 ms,
CXN0001 at checked_u32_limit.h:12:12, expression outside native scalar
scope coverage, no object. The actual same source ordinary LowIR
observation (no execution) is 8.692118 ms, after an initial options-only
refusal because -emit-lowir requires -S. Physical function is
I64 parameter %value, one store typed i64 to its real slot $value,
load, cmp ugt i64 4294967295, true branch returns u32 zero, false branch
loads the same slot, convert trunc u32 i64, and returns. Scope does not
infer safety from type spelling, a nowrap annotation or a source guard.

The source checker allows only the exact actual typed static_cast from
a direct LP64 unsigned scalar parameter to unsigned int, with actual
standard integral conversion and no reference, user-defined, pointer,
qualified or dynamic conversion. Actual typed operation identity joins
the actual LowIR truncation with exact source/destination widths. Physical
analysis allocates additional bounded state only if selected actual
truncation is present. It identifies the actual direct SSA parameter or
a single full-width typed immutable parameter spill (no other writes,
address escape or extended-operand use). It propagates upper bounds
only from a selected unsigned compare of that same parameter with
an actual literal on the correct actual branch edge; at a join every
incoming path contributes its upper bound and the maximum survives.
The actual truncation requires bound <= UINT32_MAX on every path.
No signed range approximation of uint64, no arbitrary runtime pointer
or offset inference. Existing CFG initialization, 32-bit range proof,
actual ABI/MIR and machine/ELF obligations still apply.

Direct unit covers actual LowIR of the observed spill and direct
parameter comparison, and negative absent, lower-only, wrong-edge,
too-wide, competing store, join, different-parameter and signed
predicate controls. The real Native Strict fixture uses the shared
actual header with zero, 42, UINT32_MAX, UINT32_MAX+1, UINT64_MAX,
internal link/run42; five additional source guard controls refuse
without object. Independent workload exercises additional actual
production/ABI boundaries and lower-only refusal. Actual shared
compiler build and real test receipts follow.

## Actual current corrected candidate

The sole normal maintenance increment compiled eight C++ units and
linked successfully in 15.962458153 s, current actual compiler
38,853,040 B. Fresh actual core install87.334888 ms. The exact actual
shared production header Strict CLI8/8 passed first74.639574 ms:
compile8.239250 ms, internal link3.588801 ms, native target42 in
0.942759 ms (zero, normal, uint32 max, max+1 and uint64 max checked).
Actual typed/LowIR comparison1/1 and narrowing1/1, actual bound
refining edge1; actual integer rule checks2/proved2, work101/state30,
CFG37 nodes/38 visits; actual machine2 functions/51 instructions/
160 code bytes, object3112 B, ABI2 functions/5 calls/6 parameter and
15 return checks. All five source negatives genuinely refused rc1 with
CXN0001 "unsigned LP64 narrowing lacks a proved bound on every actual
CFG path" and no object. Actual direct production LowIR unit10/10,
build/link1.212841193 s, run3.885938 ms. No correction/rebuild required.
Actual guarded numeric size/index prerequisite does not establish full
pointer, allocation, standard library or compiler self-bootstrap.
