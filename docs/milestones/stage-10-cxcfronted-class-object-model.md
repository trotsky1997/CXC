# S10 CXCfronted Native class/object model

S10 is based on the published S09 Native CFG milestone. Existing actual
class layout, object/member lifetime, construction, destruction, copy,
slicing, inheritance, virtual and RTTI paths are exercised through Native
typed semantics/LowIR; execution is separately tested where existing Native
emission and internal linker can support it. No new machine emitter or ABI
runtime is claimed. The current Strict profile is **native-object-scope-v1**,
not full C++ Strict. It admits only proven fixed, trivial scalar-field local
objects and exact direct field access; nontrivial construction/destruction,
whole-object copy, escaping alias, virtual dispatch and unknown shapes remain
fail-closed in this profile. Ordinary C++ semantics are not a Strict receipt.

Primary specification: [aggregate initialization](https://eel.is/c++draft/dcl.init.aggr),
[class members](https://eel.is/c++draft/class.mem.general),
[object lifetime](https://eel.is/c++draft/basic.life),
[virtual functions](https://eel.is/c++draft/class.virtual),
[dynamic cast](https://eel.is/c++draft/expr.dynamic.cast),
[Itanium C++ ABI class layout](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#layout).

## Native proof

Source proof uses the actual canonical class/member entities and cached
semantic layout, checks lexical owner lifetime and field syntax and rejects
unproved aliases/copies. Actual lowering emits identity links from admitted
local Var entities to their physical slot and function body. Join while
semantic graph lives, check actual storage size/alignment and exact field
offset/type. Close actual LowIR pointer definitions and uses: direct local
Addr, in-bounds constant byte field Index, exact full-width Load/Store only.
Unregistered object slots, overlapped/unknown regions, other pointer use,
dynamic addressing and escape fail closed. Distinct fields and owners have
separate initialization bits; scalar slots and field regions use the same
bounded partitioned CFG solver (1024 facts, 64 per graph). No uninitialized
field read receives an accepted report or executable artifact. Actual
object region/read/write counts are independent of typed
layout/lifetime/member/call counters; no fake method proof. Existing
emitted-body identities, LowIR validation and S09 proof gates remain.

## Test and instrumentation plan

Direct unit constructs genuine field Addr/Index accesses to validate separate
initialization, absent/misaligned/overlap and escaping address rejection.
Run selected existing PA11-13/20-23 original LowIR fixtures without changing
their oracle. Run the cumulative scoped typed and public Native tests,
independent layout work and lifetime trace plus actual CX two-TU acceptance.
Class layout request/hit/miss/build, dependency visits, real field/base
visits, layout budget work and empty-layout conflict/table probes, virtual
slot requests/hits/builds map to actual producer work. Time actual required
shared compilation and fixture execution; record measured redundant work,
not hypothetical speedups. Results pending actual shared build.

Initial actual shared build 166199.931 ms completed. All 21 selected original
course cases passed (0.903 s), direct field-region and report units passed
(5.286 s), and initial 143/143 typed scope tests passed. Physical CLI exposed
a real false rejection: authentic LowerIR field stores/loads carry
`IF_TYPED` (64) and the first field gate had rejected all flags. Accept
only this typed memory fact, never volatile or unrelated flags; keep fixed
address, exact region type and bounds, complete pointer usage, source
identity and CFG proof. Direct unit tests real typed flag and volatile
rejection. Initial independent 70-field fixture rejected at the first
store (no accepted report); retained as actual pre-fix evidence.

The independent 512 same-type potentially-overlapping empty-member actual
layout measured 131852 conflict candidate checks and 170369 table probes;
all exact offsets, mixed identity/align-holes and size boundaries passed.
Direct root candidates spent no layout budget (zero work). The measured
redundancy is repeated search of the same already-occupied prefix. Retain
only the previous consecutive simple empty root placement under unchanged
type, starting byte and stride; all earlier candidates already conflicted
and recording the previous placement makes it occupied too. Recheck the
next candidate via the existing exact collision table and record normally.
Any different type, start, stride, base/member shape or intervening member
resets the hint. Charge every actual conflict candidate to the existing
per-class budget, including direct roots. Retain the same measured workload,
mixed/hole probes and original regressions; separately reject excessive
alternating types by the genuine layout budget without publication.

## Actual final receipt

One required final 2-TU increment (layout and physical projection)
compiled and linked CXC/cppgm in 5802.509 ms; standalone LowIR unchanged.
Original PA11 (6/6), PA12 (4/4), PA13 (3/3), PA20 (2/2), PA21 (2/2),
PA22 (2/2), PA23 (2/2) all pass final 21/21 in 1.005 s. Actual direct
physical region plus JSONL report units pass in 6.098 s. The final typed
scope has 143/143 direct and 150/150 CLI expected outcomes (55 lawful
Native ELF/internal-link/execute, 75 Strict rejects, 20 frontend rejects),
5.566 s and 3.448 s respectively. Two-object case typed layout1/lifetime2/
member6/call0, physical regions4/read4/write6; partial init 2/1/1; two
different scalar-width fields 2/2/2; fully initialized loop object 2/1/2.
Real uninitialized member reads at 5:12 identify box.tag or box.value,
and local member escape at 4:12 remains CX2004.

The independent exact Native trace passes 12/12. Same 512-member
layout produced exactly the same class identities, fields, offsets and
query counts (2583 queries, 2581 hits, 2 misses, 4 completed layouts).
Actual candidate inspections fell 131852 to 525 (99.60% fewer), hash
slot probes 170369 to 2071 on first corrected run and 2064 on the final
run (address-dependent hashing); charged work was 525, rather than the
previous uncharged direct candidates. The first corrected comparable
single run observed analyzer time 9.00796 to 6.00542 ms and total
32.471722 to 31.271809 ms; these are observed runs, not universal timing
claims. Alternating-type case reaches the 1048576 charged per-layout
work limit, attempted candidate 1048577, rejects at 1054:20 without
publication. Ordinary Native constructor/destructor/slicing/inheritance/
virtual-dispatch fixture executes 42 via native ELF/internal linker
with actual no-RTTI/no-exceptions configuration for that runtime test;
separate native typed RTTI/vtable LowIR and standalone reader/writer
roundtrip pass. No unsupported runtime RTTI helpers synthesized. Strict
70-field fixture positive uses exactly 70 independent regions, 1 read,
3 writes, 2 partitions and real initialized CFG; negative with a missing
conditional write uses 70/1/2 and rejects CXN1003 at 77:10 naming a.f69,
no accepted ELF. Unknown virtual class is explicitly rejected.
