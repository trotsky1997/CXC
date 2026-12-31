# S40 G1 cx strict v2: actual typed CXC rule registry (draft)

Public CLI is cx strict, not cx formal. CXC internal formal observation
names remain technical names. This additive actual producer graph
does not change Native Strict admission, introduce a solver, or treat
receipt JSON as proof. Rules are metadata over existing in-memory
predicate outcomes, not independent certificates or assertions.

Actual CXC scope native.expected.normal-caller.v1 retains the same
ten stable obligation IDs. formalProof.ruleGraph schema
cxc.native-formal-rule-graph.v2, registryRevision 1, ordered rules
with id, implementation active/pending, prerequisites (direct stable
IDs), requirements (typed evidence labels), invalidatedBy (revision
labels), diagnostics (applicable actual diagnostic categories).
First five are actual predicates; last five pending planned
requirements, not established facts. Diagnostic categories are the
existing CXN0001 unsupported (required checked scope/proof unavailable)
and CXN1003 possibly-uninitialized-read (actual existing possibly
uninitialized scalar read finding, not unsupported). Listing these
categories does not emit either finding in an ordinary scope.

Dependency order: source normal handoff/effects -> preopt caller ABI
-> selected caller ABI -> physical caller; normal scalar control
depends on preopt and physical. Pending provider machine needs source
closure, selected ABI, physical and normal scalar path; pending layout
ELF needs provider plus actual typed query/data/roundtrip evidence.
Exceptional control/lifetime requires separate CFG/cleanup/init and
ownership evidence (normal paths never imply exception safety).
General ABI requires selected/physical/provider/layout ELF plus
actual target ABI boundaries. Final Strict admission remains the
actual separate compiler validation, not inferred from the DAG.

Reuse only actual typed evidence inside a live immutable CXC Program
revision. Ordered source closure (source/include/module revisions),
actual compiler/SDK/options/target and semantic graph changes invalidate
dependent declarations; actual LowIR or CFG/SSA/region change
invalidates corresponding analysis and downstream; MIR selection,
placed object ranges/relocations/bytes and serialization changes
invalidate corresponding physical/ELF evidence. Exception/lifetime
and Strict policy revisions separately invalidate their requirements.
IDs are local to the actual live Program, not persistent pointer or
JSON authority. Historical receipts are view/provenance only;
cx strict inspect/compare/rules may present producer metadata but
cannot consume a historical observation as proof or infer absent edges.

Host one typed registry catalog +13 structural rejection mutations;
matching actual selected producer report and genuine CLI graph
inspection/controls before promotion. Earlier v1 proof and raw
receipts remain immutable historical evidence. No target replay or
new proof admission. Actual matching checks completed.

Measured CP119 actual compiler: 1 CXX + link12.614561002s,
compiler37381176B, three build stamps unchanged; matching SDK151
files/38125769B .937194691s. Host actual catalog and 13 structural
refusals PASS (14/14), compile/link1.259720159s image51752B,
target0 .002529956s. Raw native-strict-v2-rule-registry-cp119.
No existing proof-kernel or target replay.

Fresh actual Native cx strict v2 integration cumulative23/23 PASS.
Positive ordinary CXC rc0 .683077978s ELF4600B actual Program
report156866B, CLI pending rc3 1.169370760s; actual exact
formalProof.ruleGraph schema cxc.native-formal-rule-graph.v2,
scope native.expected.normal-caller.v1 registryRevision1,
ten exact active/pending rules, all direct prerequisite edges,
typed evidence/revision labels and distinct two diagnostic
categories reconciled from actual producer report to receipt and
historical rules view. Actual five observed/null and five pending,
finalAdmission false, generic Program complete false.
Genuine unguarded ordinary CXC rc0 .665553853s ELF4264B
report86793B CLI pending rc3 1.168945160s; actual identical
registry metadata (not proof), status not-applicable, five
not-run/five pending, no ready frontier. Historical positive
frontier ordinals5 and7 only (planned review, not authorization).
Actual named CLI inspect/compare/rules and other exact controls
part of cumulative23/23, no prior target execution or full
Strict/self-host admission. Raw archived
native-cx-strict-v2-integration-cp119/{observe-positive,observe-unguarded}-task/
program.json, program.o, receipt.json and actual action ledger.
