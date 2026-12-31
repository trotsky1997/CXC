# S40 G1 CP79: exact fixed-frame reads vs dynamic stack-epoch invalidation

CP78 actual completed ordinary plan1/read6 and layout request/success1/1. Main's
actual independent local ranges were singleton fixed slots0/1 @0 width8,
slots2/3 @0 width1 and @8 width8, all size24 and status2; real pointerOrigins
unknown=false and one slot for each address. Actual instruction IDs9,23,37,
44,58,65. Stack-lifetime analysis nevertheless recorded six
unknown_or_derived_address unsupported findings at those instructions. Its
dynamic-stack epoch implementation in lowir_stack_lifetime_cfg.cpp final
load/store loop reports even a known fixed slot whenever no direct StackAlloc
temp matches and origin has any entries. This is not a diagnosis of lexical
lifetime, and no arbitrary known-pointer exemption is justified.

A separate bounded fixed-frame witness recognizes only the actual four
Plain obj24/align8 slots and six genuine scalar loads, no dynamic stack
save/alloc/restore, opaque stack action, unknown/unreachable CFG or malformed
instruction layout. For each real load, exact single use in the same block
of the strictly preceding pointer definitions, no copy/phi/call/escape or
extra uses of these chain values; real Addr(slot), two or three constant
inbounds field I8 Index, exact offset/width and load/result identity, singleton
matching actual slot for every chain temp. Whole four-slot offset/width
inventory must match two value8 and two enum1/index8 shapes. Only the
separately published fixed-frame-read rows are outside dynamic stack checkpoint
invalidation. Any failure leaves existing unsupported/dynamic findings.
No reinterpretation as typed/lexical/init/ownership or provider ABI proof.
Normal whole-program facts remain incomplete, external calls, initialization
and alias effects remain unproved.

Focused host unit constructs the actual LowIR records/CFG, computes real
pointer-origin facts and calls the real lifetime analyzer: six fixed reads,
17 mutated field/width/bounds/slot/scope/def-use/origin cases refuse, existing
direct StackSave/Alloc/Restore→Load still yields genuine invalidation.
Matching complete ordinary provider and consumer gate checks same actual
projection, six new distinct fixed-frame proof rows against the independent
range rows and actual depths2/3; unknown local initialization and incomplete
whole facts remain. Physical main call/field/relocation inspection and real
internal target42, two genuine compile-only no-plan controls. No Strict or
external ABI admission, no old diagnostic or separate target replay.

## Actual CP79 completed scoped ordinary gate
Matching coherent maintenance 9 CXX + link 11.224297564 s, compiler
36817528 bytes; three configuration stamps unchanged. Actual CPU host unit
compile/link 1.365865636 s, image502480 bytes, target0 0.016592097 s:
six frame reads,17 mutations refused, actual old dynamic epoch restore
finding retained. Raw /evidence/S40/receipts/native-fixed-frame-reads-unit.
Matching actual ordinary full gate raw native-expected-caller-projection-fixed-frame:
provider compile 0.730097605 s object6632B request/success/plan/read0;
consumer 0.435251581 s object3504B request/success/plan1/read6,
LowIR76/MIR66/code222 bytes (old95/94/328). Actual six fixedFrameReads
at inst9/23 depth2 and 37/44/58/65 depth3, each independently reconciled
with status2 local range, slots0/1 0:8, slots2/3 0:1 and8:8.
Actual dynamic-epoch advisory unsupported0, nativeStrictLifetime scope
local-stack-epoch covered-no-findings. This is explicitly not C++ lexical
life/ownership: localInitialization unsupported (possible alias escape),
both whole LowIR complete=false, localReads6/unknownReads8/unknownWrites8/
calls8 (four may unwind). Actual readelf 0.010517707 s and machine
0.012381016 s confirm real main 8 calls (4 external result +4 Bool),
no reference getters, four frame bases24/48/72/96, exactly BYTE72/96,
QWORD24/48/64/88. Internal link 0.318738155 s, 3 objects,22 relocations,
649 text bytes,8192-byte image, validated inputs/image, real target42
0.006499950 s. Both actual compile-only negatives plan/read/request/success0:
unguarded 0.256337361 s obj1064B, wrong polarity 0.294749287 s obj1328B,
not executed. All actual new gate steps passed; no prior replay. No Strict
product admission, no outer provider padding/init/lifetime/ABI proof.
