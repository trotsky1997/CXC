# S40 actual allocation extent and guarded LP64 two-parameter addition

Existing `sdk/runtime/host.cpp::cxcrt_allocate` normalizes zero payload
size to one, validates alignment, computes allocator metadata overhead,
then rejects either operand beyond signed `PTRDIFF_MAX` total before
adding. The owned char/vector storage ultimately uses this actual selected
allocator via real malloc. The original two guard conditions and addition
are now shared exactly in `sdk/runtime/include/cx/checked_allocation_extent.hpp`.
The host uses the returned extent; zero refuses before allocation.
The helper has private per-TU static inline linkage, retaining no public
weak/COMDAT runtime artifact (the prior observed ordinary helper used
inline linkage; only binding changes, not the guard/operation shape).
The normalized nonzero payload makes zero unambiguous for this caller.
The helper's standalone zero plus zero also returns zero. Current actual
standalone targets are x86-64 with 64-bit ptrdiff; no generalized narrower
or unrelated ABI claim. This is not allocator pointer/ownership proof or
proof of arbitrary vector count multiplication.

Actual prior selected compiler Strict compile-only failed at the precise
header addition (`:9:12`, CXN0001 unsigned LP64 operation outside checked
comparison/subtraction scope), 16.855279 ms, no object. Actual ordinary
same-source LowIR observation 8.184145 ms, no execution, showed two exact
I64 ABI parameters, typed one-write parameter spills and loads; `cmp ugt`
first parameter vs 9223372036854775807, only false edge reaches the
literal cap minus the immutable first parameter, `cmp ugt` distinct
second parameter vs this complement, false edge reaches actual I64 Add
of the identical two immutable parameter origins. Twelve actual literal
boundary calls in the source fixture; no enormous memory allocation.

New typed scope permits addition only for two distinct direct LP64 unsigned
parameter operands of a same-TU two-parameter unsigned-result runtime
function. Actual source/LowIR operation identity matched independently.
The source-selected I64 integer gate only tracks an allocation relation
if a real guarded Add is present; exact origin proof rejects parameter
slot reassignments or address escapes. On each actual acyclic CFG path the
first guard must bound one actual parameter at or below PTRDIFF_MAX.
Only after that bound can the exact source-selected cap-minus-parameter
subtraction produce an unwrapped remainder; the actual distinct parameter
comparison to that remainder must take its safe unsigned edge. Every
merge retains the relation only if all reaching paths prove it. The real
Add must have both distinct original parameter origins, and count and
identity must reconcile with source, plus actual ABI/MIR/machine/ELF gates.
No broad LP64 arithmetic, asserted nowrap, unchecked allocator, or
arbitrary memory proof. Source/LowIR work counters remain distinct from
ordinary observations. Direct unit covers actual true/false safe edges,
no guards, one guard only, wrap-prone subtraction, wrong edge, wrong
parameter, wrong cap, merge and stale origin. Focused actual source tests
verify prior missing proof, twelve boundaries, four refusal controls, and
actual internal link/run42. Independent dynamic relay and stale-guard
negative separate. Actual shared candidate receipts to follow; no full
self-bootstrap or std::vector coverage claim.

Actual first combined maintenance candidate after durable configuration
recovery: 8 changed CXX actions and one link, 15.904110789 s; actual
39,158,376-byte compiler. Selected combined installer initially refused
its separate new functional archive literal validation (340.204871 ms),
not the guarded allocator proof. Same-candidate explicit default core
installation accepted in 186.803266 ms. Actual first focused allocation
Strict gate 7/7 in 71.832600 ms; compile 8.710123 ms, actual internal link
3.307883 ms, actual program exit 42 in 0.465537 ms. Twelve actual boundary
calls. Exact 14 unsigned LP64 comparisons, one subtraction, one guarded
addition, two actual guard edges; 16 typed-source-matched integer checks
proved, 473 work steps / 152 state cells. CFG 79 nodes, 78 edges, 81 node
and 80 edge visits; two functions, ABI 12 calls/26 parameter/29 return
checks, machine 107 instructions/459 code bytes, actual 3,608-byte ELF
object; all LowIR/ABI/machine/object accepted. Four source controls
returned 1 with CXN0001: `unsigned LP64 allocation extent addition lacks
proved distinct parameter bound on every actual CFG path`; no objects.
Actual direct LowIR unit first 10/10; link 1.599343404 s, unit execution
4.142434 ms. No huge allocation took place. Separate functional literal
validator fix did not change this semantic proof and did not rerun it.
Final one affected verifier CXX + link 5.586215431 s accepted; final
39,164,896-byte compiler, combined profile real install accepted
339.134305 ms. New actual selected stdio host archive 54,480 bytes / ten
real members; host allocator calls the exact new private guard helper.
Actual initial refusal and current raw preserved. Still no full Native
self-bootstrap generation.
