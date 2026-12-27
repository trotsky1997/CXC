# S40 G1: exact selected caller ABI shape reserved metadata (CP114, draft)

CP113 actual matching candidate built 4 CXX+link39.786756654s,
compiler37283552 bytes/stamps3. New targeted host compile-link
2.199483580s/image25120 bytes, execution rc-6 .135713938s, retained
actual assertion in reject(bool,M) lambda(auto:22&) at line14.
No SDK installed or actual corrected group's positive/2 controls.
Raw native-program-caller-abi-owner-unit. CP112/113 still incomplete.

Actual AggregateShape::operator== in ir_symbol_model.h compares only
count and element, not reserved; its != is inverse. The exact existing
generic Strict ABI validator separately requires zero reserved in
both parameter and result shapes. The selected first-parameter helper
had checked semantic equality only, so the retained last synthetic
shape.reserved=1 mutation was accepted. Do not weaken/remove it.

One exact shared selected-only default-shape predicate requires both
semantic default and reserved=0, used at existing first parameter
observation/guard, same actual call result and second scalar parameter
guards. Actual reported defaultShape includes reserved=0. No change
to generic AggregateShape comparison, generic ABI, source roles,
ordinary codegen, other proof flags or output route. Preserve tag
implicit owner extent24 and all exact other guards.

Same two actual host roles and all eleven retained mutations (including
the old failed reserved p0), plus two targeted same-helper reserved
result/second-parameter mutations and actual malformed metadata check.
Only after matching host passes, actual previously unrun corrected
ordinary positive + two no-plan controls on matching producer.
No CP112 host replay, old target/link/Strict or final ABI/runtime/
exception/lifetime proof. Actual matching gate recorded below.

## Actual matching CP114 receipt and cumulative corrected CP112-114 scope

Independent configured source set: 4 CXX+link21.453373647s,
compiler37283664 bytes, three stamps unchanged; selected SDK
.698881021s/38010786 bytes. Corrected actual retained host
2 roles+13 mutations (including failed CP113 reserved negative and
both added controls) passed compile-link1.309963380s/image29264
bytes, target0 .018759912s; actual malformed metadata assertion
also passed. Raw native-program-caller-abi-owner-shape-unit. No CP112 host replay.

Actual previously unrun corrected ordinary positive rc0 .901423223s,
compile-only ELF4600 bytes/report151182 bytes; seal/observed=true,
both failures null, caller4, eight selected calls: provider4/tag4,
12 register arguments, stack argument bytes0. Actual slots0..3
provider call IDs1/15/29/50, signature IDs2/2/0/1, MIR indices
2/16/30/47, masks192 (RDI+RSI), Void result, register255 (none),
return parts0. Actual tag call IDs3/17/31/52, signature4, MIR
4/18/32/49, masks128 (RDI), U8 result part1 register0 (RAX).
Actual all first parameters pointer8/objectBytes24/classes0/
defaultShape=true; provider pass1/alias2, tag pass0/alias0, confirming
the selected implicit owner extent and exact shape checks.
Actual prior handoff/effect observations retained, generic local
initialization unsupported and local mayUnwind4 unchanged.

Both previously unrun genuine no-plan controls compiled ordinary
rc0: unguarded .527512821s/ELF4264/report81345 bytes, wrong guard
.545590776s/ELF4800/report96288 bytes. Both actual seal=false
prerequisite and selected=false/no-sealed-caller, all counters0,
prior handoff/effect false and lexical0. Raw
native-expected-program-caller-abi-shape/observations.json.
No target/link/run of this new group, no Strict or external ABI,
physical, exceptional, runtime/lifetime or generation admission.
