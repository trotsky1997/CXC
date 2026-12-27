# S40 G1 cx strict: ordinal8 actual entry/MIR ABI prerequisite (measured)

Rule general-abi is still pending. Actual CP124 Program's selected
caller had eight checked outgoing MIR and physical call sites, and
actual provider byte stores/returns, layout/ELF roundtrip, but
ObjectCompiler only recorded selected caller MIR plans. No actual
same-Program observation of all five entry/return/frame ABI shapes
had been made before each MIR is released.

Scope-selected actual concrete Program symbols only, based on actual
existing source/provider-machine and layout seals. Record actual MIR
call metadata for those five functions (instrumentation only), check
real signature and typed direct/indirect parameter modes, actual
selected parts/registers/payload widths/stack, actual result parts
and return operands/exits, fixed frame/callee-save and no extra
dynamic/outgoing transfer. Confirm actual caller outgoing plans,
frame, provider/tag leaves, and correlate each retained actual
placed symbol/range with the actual decoded symbol mapping from
CP124 roundtrip. No generic Strict ABI allowance or codegen change.
Separate scoped normalProgramEntryAbi report with row identities
and remaining hiddenResultEchoUnproved; ordinal8 not promoted.

External ABI gap: official System V AMD64 psABI low-level system
information, Returning of Values, MEMORY return requires caller
storage in RDI and its same address returned in RAX:
https://gitlab.com/x86-psABIs/x86-64-ABI/-/raw/master/x86-64-ABI/low-level-sys-info.tex
Actual CXC symbol_lowering.cpp lowers indirect class result into
exclusive hidden first ptr parameter and void; native/select/
emit_calls.cpp counts the physical RDI assignment independently of
classifier-created sret, and specifies object ABI classes in both
Host and Course. The selected providers are actual strong C++
definitions, not declared an alternate private calling convention.
Current exact provider byte decoder has no RAX echo and actual
MIR returns void: do not claim external MEMORY-result ABI. A later
genuine emitter/selector correction needs preserved original input
pointer across actual body/calls, no generic shim, actual affected
machine/ELF reproof and independent target ABI interop controls.
No speculative codegen fix here, no final ABI or Strict admission.

Host synthetic entry/placed numeric adapter 2 shapes + duplicate
collection +22 mutations; matching genuine fresh cx strict observe
group and genuine no-plan (if approved), no target replay and no
ordinal7 changes. Actual matching checks are recorded below.

## Independent scoped active-initialization sub-observation

The already-tested active-init kernel consumes the live Program, actual
normal regions/handoff/effects, caller control/ABI seal, closed no-unwind
scope, provider closure events and real lexical locals from this same
group. It reports a separate activeInitializationOwnership row, with
explicit reason and zero counters on refusal. No new generic slot-init
facts, ownership conclusion or exceptional lifetime admission.
The independent reduced-graph host gate actually passed: one reduced
graph, four logical fields, five wrong regions and 21 refusals;
11.458204080 s compile/link, 49568 bytes, target 0 in .015923664 s.
That host check is not a full Program or runtime proof. One fresh positive group and real no-plan group checked both actual
report additions. Ordinals 7 and 8 remain pending; finalAdmission remains false.

## Actual CP125 measurement

Matching independent source toolchain 430005 bytes; maintenance 4 CXX
+ link 21.086570127 s, compiler 37536440 bytes, three prior stamps
unchanged; selected SDK 151 files/38281033 bytes in .693454694 s.
Entry ABI host 2 shapes + duplicate + 22 refusals passed; compile/link
1.575393722 s, image 1363400 bytes, target 0 in .002779401 s.
Fresh actual cx strict groups cumulative 2/2; positive compiler exit0
.913865761 s, report 162202 bytes, ELF 4600 bytes, CLI pending3
1.582656750 s. Actual root normalProgramEntryAbi observed, failure null,
attempts5/definitions5/parameters7/returns9/directCalls8/MIR77/
placedDecoded5/hiddenResultEchoUnproved3. Actual numeric rows:

|role|source symbol/signature|placed/decoded|offset/bytes|MIR/frame|
|---|---|---|---|---|
|provider|1/0|1/6|0/17|4/0|
|provider|2/1|2/7|32/17|4/0|
|provider|3/2|3/8|64/13|3/0|
|caller|4/3|4/9|80/212|64/96|
|tag|5/4|5/10|0/10|2/0|

Provider first actual pointer13/RDI7, indirect-result1/exclusive2,
object24; second I64=8/RSI6, direct/default0/0, object0. Tag first
ptr13/RDI7 direct/default0/0 object24. All actual stack entries numeric0.
Provider semantic returns Void0/parts0/reg255; caller I32=6 and tag
U8=3 each one part/reg RAX0. Actual physical symbol indices/sections
6..9 section2, tag10 section3, checked against genuine raw ELF.
Provider frame0/no RAX echo remains actual missing external ABI proof.
Actual independent activeInitializationOwnership caller observed true,
null failure, 71 graph nodes/76 edges/4 owners/10 regions/4 tag reads/
4 guard edges/6 payload reads/5 normal returns/14 return-live owners.
This counts logical active fields and return owner states, not
destructor executions or generic initialized storage. Provider default
is no-active-init/all0. Actual unguarded compiler exit0 .665220603 s,
ELF4264/report89629 bytes, CLI pending3 1.119110808 s; entry no-entry-abi
all0/rows[], active-init no-active-init all0. Both graph ord7/8 pending,
finalAdmission false, generic localInit unsupported/unknown retained.
Initial positive raw retained and observer-only stack numeric0 correction
did not rerun it. No target, final Strict, generic ABI or runtime claim.
Raw native-cx-strict-entry-abi-active-init[-resume]-cp125; build and
entry host work/cp125-strict-entry-abi-active-init-native/receipts.
