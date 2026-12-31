# S40 G1: exact normal-completion provider write summary

CP85 current actual Program report showed 3 providers and 4 destination
calls/six scalar reads, but all local initialization and reaching-definition
facts remained unsupported. Provider call boundaries conservatively may
unwind. This next narrow observation does not change any of those results.

Only a previously consumed actual typed provider site can supply its
numeric Program symbol, scalar parameter/source temp and field Store
identities, plus actual selected enumerator bits. The independent kernel
reads the real retained Program, actual function and result signature,
one-block instruction order, actual single scalar spill and load, bounded
field address chains from the exclusive destination parameter, ordered
region stores (error U8/I64/tag0, value I64/tag1) and single void return.
Every actual instruction must be covered; every actual SSA operand must
match the independent use-def owner rows. No reference/escape/call/copy,
padding, extra effect or alternate return, no general initializer. Result
describes normal completion only, not a proof that call cannot unwind or
that caller slots are initialized/lifetimes started.

Actual CP85 preopt shapes 11 instructions /10 SSA uses for each error,
8/7 for scalar value, support bounded checker and mutation controls.
Host unit creates both real LowIR shapes and rejects bad signature,
source/width/offset/payload/tag/enum/address/return/use-def controls.
Matching one actual group compile with distinct new report observations
requires all three summaries, no old target/link or physical/preflight
replay; previously real CP85 and CP82 evidence remain separate. Generic
unknown initialization and may-unwind counts must remain unchanged.
No Strict admission, lifetime, machine or external ABI claim.

Measured CP86 matching: actual maintenance build 7 CXX + link
21.303145233s, 36957904 B; selected install .680597569s / 37676658 B.
Actual host unit native-program-provider-writes-unit compile/link
2.877500653s, image1305440 B, target rc0 .022708900s, both shapes
and 14 mutation refusals passed. Actual new selected group receipt
native-expected-provider-writes: rc0 .902211435s, object4584 B and
Program report140445 B, no output diagnostics, no link or target replay.
Program source units unchanged. Symbol1/2 exact respective signature0/1
normalCompletion observed=true, return instruction10, all11 instructions,
10 actual SSA uses and 3 regions each. Symbol3 signature2 return7,
all8 instructions, 7 actual SSA uses and 2 regions. All three
exclusiveResultSignature/storeInstructionsObserved true, provider
parameter slot0/source Temp2, actual typed error/value distinction.
Report ok=true, complete=false; all5 functions localInitialization
and reachingDefinitions remain unsupported. Actual caller's four
result provider calls conservatively mayUnwind=true; actual four
operator-bool calls still mayRead/mayWrite=true. No transfer of
initialization or claims of no unwind/physical/ABI/Strict.
