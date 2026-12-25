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
