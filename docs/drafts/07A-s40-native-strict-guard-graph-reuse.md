# S40 G1 cx strict: same-live preopt graph reuse (draft)

Actual CP116/CP119 Program report has one caller, 71 LowIR
instructions, 19 blocks, 24 CFG edges and six independently
verified read guards. Existing provider summaries are built once
per provider and tag accessor once per symbol. But each guard
previously rebuilt and revalidated the identical full CFG placement
and predecessor matrix. No persistent cache is justified.

Split this real unchanged graph verification from the original
per-read guard predicate. In the const Program report, gather
the six actual read candidates, and only if all genuinely
eligible, same actual caller numeric identity, body pointer and
facts pointer, call a bounded batch that owns one validated graph
inside its lexical function. No graph escapes; changed/different
identity or ineligible rows keep the scalar independent route.
All six tag compare/SSA, branch polarity, dominance and independent
edge-avoidance read checks remain per read; never reuse a previous
guard outcome. Duplicate/read caller mismatch refuses the batch.
Existing scalar callers still build a fresh exact graph.

Actual counters graphBuilds, guardChecks, reuse in each unit report,
counted at actual graph construction/read invocation and only valid
context reuse, not expected constants. Expected matching positive
one build, six individual checks, five context reuses. Context is
discarded before the driver optimize_unit mutation. No persistent
receipt/JSON authority, generalized ownership or new admission.

Host two synthetic same graph/six distinct reads shapes and seven
independent identity/mutation controls; new matching genuine
Program metadata via cx strict observe and true control if needed.
Keep existing v2 registry/status, no target replay. No claimed
wall time speedup before measurement. Actual matching gate completed.

Measured CP120 actual matching 1 CXX + link16.008778160s,
compiler37411000B/stamps3 unchanged; selected SDK151 files,
38155593B .920698160s. Actual host two six-distinct-read shapes
and seven identity/mutation controls PASS compile/link1.628064899s,
image1335856B target0 .003129894s.
Actual retained CP119 Native CX strict observe against matching
new CXC positive compiler rc0, CLI pending rc3 1.374772975s,
one actual compile+two discovery actions, Program156995B/ELF4600B.
Provider unit graph0/check0/reuse0, consumer actual one graph
build/six separate guard checks/five reuses (1/6/5). All six
nested actual normalGuardEdge rows identical to prior result:
observed true/failure null, branch5,19,32,32,53,53, compares4,18,
remaining null, actual CFG19 blocks/24 edges. Formal scope five
observed/five pending, finalAdmission false. Actual fresh unguarded
control compiler rc0, CLI pending rc3 3.940117456s, one compile+
two discovery, Program86927B/ELF4264B, both units graph0/check0/
reuse0, reads empty, not-applicable, finalAdmission false.
Raw work/cp120-strict-guard-graph-reuse-native/receipts and
work/cp120-strict-guard-graph-reuse-negative-native/receipts.
This is actual bounded repeated validation work removed, not a
general cache or wall-clock speed claim. No target/Strict/runtime
admission, no prior target replay.
