# S40 G1: exact selected tag-reader prerequisite

Actual CP86 provider normal-completion writes passed; caller's four
intervening tag operator calls still have generic unknown read/write
effects. It would be unsound to propagate initialization through those
calls without separate evidence. The prior actual tag symbol 5 has a
one-block five-instruction body and four actual SSA uses.

The existing verified caller source rows retain actual selected Boolean
getter identity, tag field and guard polarity into the existing graph-local
plan. Optional numeric Program observations capture that selected symbol and
guard only while this graph lives, alongside the already consumed leaf
and owner slot. No declaration spelling or cross-TU sema pointer proof.
No codegen changes. The actual Program checks the unique definition,
pointer input and U8 result, whole linked one-block body, pointer local
spill/load, actual inbounds byte field Index at 16, one actual U8 Load
and return of that scalar, all actual use-def ownership. No other effects
or escape. This summary concerns normal completion only.

Each actual guarded leaf's binding separately reconciles the actual
operator call target/actual one-argument signature, singleton owner slot
origin, actual Addr of the same fixed 24/8 slot and exact sole temporary
use in that call, plus actual selected guard vs independently verified
provider tag. Four owners, six leaf rows; do not yet conclude dominance,
normal edge transfer, lexical lifetime or any general effect rewrite.
Raw existing mayRead/mayWrite/mayUnwind and incomplete local initialization
facts remain unchanged. No Strict admission, external ABI or caller proof.

Host two positive LowIR shapes + 14 mutation refusals, actual matching one
new metadata group compile only; previous CP82 target and CP85/86 receipts
retained, no old target/physical/preflight replay.

Measured CP87: actual matching maintenance build10 CXX + link
23.468008678s, compiler37000392 B; selected install .714465161s /
37719993 B. Actual host unit native-program-tag-read-unit compile/link
3.294553800s, image1318384 B, target rc0 .022336749s, two positive
shapes +14 mutation refusals. Actual matching ordinary new report
native-expected-tag-read group rc0 .938493920s, object4592 B/report141359 B,
no diagnostic output. Unique actual Program tag SymbolId5, load3,
return4, all5 instructions and 4 actual SSA uses observed, no failure.
Actual caller SymbolId4, owner slots0/1/2/3 respectively tag calls
3/17/31/52, source guard bits1/1/0/0, provider calls1/15/29/50.
Six actual leaf reads9/23/37/44/58/65 retain all independent old
read/address/destination witnesses. All six tagBinding rows actual
accessorObserved=true, providerGuardMatches=true and one matching
owner call. Program ok=true complete=false, generic caller four
result calls mayUnwind:true and four tag calls mayRead/mayWrite:true
unchanged; all five localInitialization unsupported. No new link/target
or prior gate replay, no normal-edge transfer or Strict/ABI admission.
