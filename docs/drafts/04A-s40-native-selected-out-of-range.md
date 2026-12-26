# S40 CP29 selected out_of_range actual class

CP28 real original CX main stops at nlohmann/json.hpp:21887:25,
JSON_CATCH (std::out_of_range&). The selected stdexcept ABI lacks
that type. Native already parses genuine abstract reference handlers
and the prior selected exception fixtures exercise unnamed catches.
No vendor spelling workaround or language parser relaxation.
Actual vendor ordered_map::at has four out_of_range throws; the two
basic_json::at handlers expect a genuine range failure from vector.
The separate vector owner scope handles actual at() semantics.

Extend the existing selected stdexcept provider by one real
std::out_of_range : logic_error. The actual counted immutable
message owner, allocation, atomic retained copies, noexcept
assignment and last-owner release are unchanged. Both C-string
and counted owned string constructors, inherited what, base
class and typed physical throw/catch; rvalue copy construction/
assignment retains rather than destructively moving the message.
No extra standard exception APIs, new runtime family or fake RTTI.
Exact archive physical vocabulary/RTTI/vtable additions need actual
provider object inventory and lane2 verifier, no broad acceptance.

One direct provider + two actual consumer TUs with physical
typed catch and ordinary Native internal link/target42. Unnamed
nonconst reference catch is the precise original source frontier;
named and const base-reference catches match real owned type.
Sibling mismatch, counted embedded NUL, copy/move/self assignment,
source lifetime and non-throwing traits. Trace actual maps/releases
and known process-lifetime EH arena only. Actual readelf verifies
provider symbols/groups, real accepted dependency/link facts.
Invalid rvalue-reference catch and unsupported Strict heap/EH path
must refuse with no object. Installed separate positive-only
consumer uses actual selected stdexcept archive/header identities.
No full Native JSON/product self-bootstrap claim.
Evidence pending.

Actual first direct ordinary provider, physical ELF and two consumer TUs,
internal link and target all passed before the original observer stopped on
a stale expected 1 MiB EH arena allocation. Raw out-of-range-source, outer
2.887054273 s. Provider 36712 B .347726931 s; physical readelf .077539144 s;
thrower 15896 B .452935436 s; consumer 33432 B .487966364 s; internal link
.923456651 s, 11 objects/1486 relocations/36976 B executable, runtime EH2
and RTTI1 with actual selected memory/functional allocations, target42
.112544171 s. Original physical trace records exactly 16 mappings and 16
matching releases, zero outstanding; no 1 MiB arena in the current runtime.
Observe actual exact address/extent multiplicities and zero outstanding
instead of stale earlier-runtime arena expectation. Retain original receipt
unchanged, re-read actual proof, execute only the previously unreached
negative controls (no provider, consumer, link or target repetition).

Actual resume PASS .803764743 s: read-only retained six prior
actions and address/extent trace (16 exact mappings/releases);
two newly executed negative compiles only. Invalid rvalue-reference
handler rc1 .107799401 s, exact invalid.cpp:4:27 diagnostic
"a handler of rvalue reference type (15.3p1)", no object.
Strict heap/EH selected source rc1 .446462838 s, accepted=false,
64 errors with CXN0001, 0 objectBytes, no validated LowIR/machine/
ABI, first actual refusal native_exception_base.hpp:6:1.
Raw out-of-range-source-resume. No prior provider/target rerun.

Primary semantic/ABI references: current WG21 draft
[out.of.range] https://eel.is/c++draft/out.of.range (logic_error
derived range exception, both diagnostic text constructors),
[sequence.reqmts] https://eel.is/c++draft/sequence.reqmts
(checked container at range failure), and Itanium C++ ABI
https://itanium-cxx-abi.github.io/cxx-abi/abi.html sections 2.5,
2.9, 4 and 5 (physical virtual table, RTTI, exception mechanism,
mangled class identity). This is an actual C++23 runtime subset,
not a claim of the latest draft's constexpr exception support.

Actual matching CP29 installed positive-only PASS first outer
1.913834390 s, raw out-of-range-installed. Actual selected
runtime root installed-g1-cp29-constant-exception-memory-runtime;
thrower .634696943 s /15896 B/30 actual input identities,
consumer .566823312 s /33432 B/31 actual input identities,
both complete accepted and exact three installed stdexcept
header paths. Internal link .324262832 s accepted/validated,
11 objects, 1486 relocations, 36976 B executable, runtime EH2
and RTTI1. Exact selected libcxrt-stdexcept.a decoded1/selected1,
no explicit project-owned provider, not the old direct overlay.
Target42 .126653394 s, all 16 mappings and exact matching
address/extent releases, zero outstanding. No previously
passed direct provider, target, or negative controls repeated
as part of the new installed witness.

Actual matching CP29 original CX main crossed the prior unnamed
std::out_of_range reference handler and reached the next physical
dependency in src/filesystem.hpp:2:2, #include <filesystem>.
Actual concurrent Native compile 14.740425904 s, outer
15.561813934 s; no object/link/target. Raw
cx-entry-selected-g1-cp29-constant-exception-memory.
This shows the original source frontier advanced, not successful
JSON body, CX filesystem, Strict or full self-bootstrap proof.
