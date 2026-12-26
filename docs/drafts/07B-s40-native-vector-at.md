# Selected Native vector checked access
S40 only, scoped ordinary Native ownership and typed exception path.
Actual nlohmann header uses vector array access and catches
std::out_of_range from the checked array operation; e.g. typed array
dimension checks and basic_json::at's translation of the container
exception (actual nlohmann/json.hpp21887 and21910). The selected vector previously delegated at to its hardened,
fail-stop operator[]. This is observably incorrect for a real caller
catching the checked bounds error.

Reference C++ working draft [sequence.reqmts]/125–127,
https://eel.is/c++draft/sequence.reqmts: result is the proper
const/nonconst reference, out_of_range when n>=size. Preserve the
actual fail-stop precondition checks on operator[], front, back,
rather than accidentally extending those operations with throwing
at semantics. One size comparison per checked access; success returns
the exact existing element, no mutation, extra allocation, or copy.
Failure does not dereference a slot, and uses the selected genuine
out_of_range provider (same immutable owned exception message and
logic_error hierarchy). It may allocate the actual exception/message;
owner and other elements remain unchanged. No duplicate exception
type, fake bounds behavior, fallback, vector broadening or generic
pointer/Strict proof.

Actual gate plan after matching out_of_range source provider is verified:
one fixture compiled with the genuine source-owned header overlay and
prior provider object, internal link and real Native run42; exact source
identities, ELF, true typed/base catch and preserve owner storage identity,
counted size/capacity/elements; mutable and const selected size_t/string
reference paths, at(size), at(SIZE_MAX), empty at(0), and post-failure
valid access. Separate child runs of the same target exercise original
fail-stop []/front/back on empty; disable core dumps only in those
task-owned children. Actual memory ownership trace conserves small
allocation maps/unmaps, requires no outstanding maps on the matching CP28 provider, whose
real out_of_range gate already released all 16 maps. Do not carry
forward the stale prior EH arena expectation; actual physical EH
imports still required. No duplicate
old generalized-vector or exception-provider test. Matching selected
header/archive positive-only after combined install if needed.

First actual direct gate PASS6/6, outer2.817873868 s,
inner2.604686423 s. Retained prior verified out_of_range provider
36712 B, no duplicate compilation. Actual ordinary Native consumer
compile1.234339444 s, 82760 B object; accepted Native internal
link0.990555822 s, 10 objects, 1877 relocations, 45168 B image;
actual target42 in 0.043922075 s. Five real typed boundary catches
and three owner preservation groups, 21 actual mappings and 21
releases with no outstanding mapping. The same executable's
three separate child controls all ended with actual SIGILL (-4):
index0.084743003 s, front0.080313350 s, back0.084464326 s,
no stderr or continuation. Child-only RLIMIT_CORE=0.
Actual typed observation 5639 walk nodes, 320 direct calls, 18
template instances; 33 physical dependency input identities,
124913 B, 250 probe attempts. Raw
/evidence/S40/receipts/vector-at-source/observation.json.
No new general Strict pointer/container proof or full self-bootstrap
claim. After matching selected package, only installed-positive
actual compile/link/target with the same source; no repeated trap
controls or prior provider fixture.

Matching installed-only actual positive PASS3/3, outer3.898319811 s,
inner3.768816321 s; actual compile1.928387813 s, internal
link1.345833708 s, target42 0.182168941 s. No prior source overlay
or explicit provider object, selected stdexcept archive exactly
1 decoded/1 selected. Same 82760 B object, 45168 B image, 10
objects/1877 relocations, five typed catches and three owner
preservation groups; 21 mappings/21 releases, outstanding0.
33 real input identities/124913 bytes/261 probes. The three
previous SIGILL controls and prior direct provider evidence remain
retained without rerun. Raw
/evidence/S40/receipts/vector-at-installed/observation.json.
