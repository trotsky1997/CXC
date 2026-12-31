# S40 selected Native initializer-list header (draft)

Actual original CX root main with the installed combined functional/
vector SDK crossed the previous nlohmann/json.hpp:23:2 <functional>
blocker. Its next real preprocessor failure was missing
<initializer_list> at nlohmann/json.hpp:24:2, compile 886.602117 ms /
outer 1.023294174 s, no object/link. Raw
/evidence/S40/receipts/cx-entry-selected-functional-vector.
The actual vendor uses list parameters in char range checks, json_ref,
ordered_map, and basic_json list construction (lines 7240,15531,
19768,20191,20924 et al.); this is a real required header, not a
replacement parser.

C++ draft [support.initlist] and [dcl.init.list]
(https://eel.is/c++draft/support.initlist and
https://eel.is/c++draft/dcl.init.list) specify the const backing
elements, descriptor copy without element copies, begin/end and
count, default empty and lifetime rules. The actual CXC analyzer
analyzer_initializer_lists.cpp creates the specialization and const
E[N], checks element conversions, and initializer_list_lowering.cpp
materializes the backing storage with original owner's scope or full-
expression lifetime, constructs/destroys real class elements, and
stores the first two physical members (pointer and element count).
The old course forward-only builtin isn't a public size/iteration
header; earlier hosted SDK probes don't count as Native evidence.

One owned header extends the actual selected freestanding-headers
component. It defines private const element pointer followed by
size_t count, constexpr default empty and constant-time standard
view access (size/begin/end and aliases, data/empty), free begin/end
overload, no public arbitrary pointer/count construction, no heap,
no copied backing elements, no include_next or external compiler.
Compiler-owned backing array and actual lifetime remain authoritative;
copying a descriptor does not extend the original backing lifetime.
No generic Strict pointer/view/lifetime claim. The controlled ordinary
Native by-value two-TU fixture exercises physical list ABI, const
element iteration, default/empty, actual deduced list, shared backing
identity of copied descriptor, separately scoped local/temporary
nontrivial objects with exact destruction order/copy counts, and
partial backing-array construction unwind and typed catch. Actual
narrowing, raw constructor and const-element mutation refusals
produce no object; the same actual Strict caller must refuse its
unproved dynamic list/class lifetime. Real internal CXC link/target
and dependency facts only; no Hosted fallback.

Direct source header gate first on the existing current actual Native
compiler, then selected installed component check when coordinated.
No producer rebuild unless an actual compiler defect is found.
Full JSON parser, arbitrary initializer lifetime proof and S40
full self-bootstrap remain unproved.

Direct actual project-owned header gate first PASS 8/8 in
2.147001837 s on the unchanged current CXC. Provider compile
336.465463 ms, physical4000-byte object, accepted complete six
input identities/5540 bytes/eight probes, typed243 walk nodes,
seven selected calls/seven template instances. Main compile
309.795719 ms, physical11384-byte object, accepted complete six
identities/7439 bytes/eight probes, typed535 nodes/27 direct calls/
eight template instances. Both actual physical dependency receipts
identify the genuine same header. Internal link197.466488 ms:
four objects,272 relocations, one SDK archive (two decoded/zero
selected), seven runtime members built including two EH/one RTTI,
16384-byte validated executable. Actual target42 in15.052587 ms:
cross-TU real pointer/count ABI, empty/default and deduced list,
copied identical live backing, no nontrivial element copies,
local/full-expression destruction in21/43 order, partial backing
construction attempts2/made1/live0/destruction1/order5 and exact
typed catch. Actual narrowing rc1 at narrowing.cpp:3:42 "narrowing
conversion in list-initialization"; raw-pointer construction rc1 at
raw_pointer.cpp:3:48 "no viable function for the call"; const element
write rc1 at mutable_element.cpp:3:46 "assignment to something that
is not a modifiable lvalue"; no objects. Same-source Strict rc1
497.255280 ms, 45 errors (44 CXN0001/one CX1003), one checked source
function and no accepted ABI/LowIR/machine/object proof. First actual
unsupported template/class declarations initializer_list:9:1,
:28:1/:29:1 and shared.hpp:14:1. Only the specified actual CXC and
linked target ran. Raw /evidence/S40/receipts/initializer-list-source.
Selected installation and original root entry retry pending combined
candidate; no generic dynamic lifetime proof.

Installed selected same-source gate first PASS8/8 in3.598725149 s
on actual signed-platform-list combined runtime (current driver
39438773 bytes, freestanding-headers exact9/15597 bytes). Provider
391.737934 ms/object4000 bytes, main383.835035 ms/object11384 bytes,
both accepted complete genuine selected installed
freestanding-headers/include/initializer_list input, six identities
and eight probes each, respective5540/7439 input bytes; same actual
typed selected7/27 calls and7/8 template instances. Internal link
713.911381 ms: four objects,272 relocations, seven selected
runtime archives with19 decoded members/zero selected, seven
runtime members built (2 EH/1 RTTI),16384-byte validated image;
target42 in29.329911 ms. All same exact local/copied/temporary
backing identity, zero independent copies, reverse cleanup and
partial typed construction unwind controls passed. Three same
actual semantic source points rc1 (narrowing:3:42,raw_pointer:3:48,
mutable_element:3:46) and same-source Strict rc1 in772.445271 ms,
45 errors (44 CXN0001/1 CX1003), no object/ABI/LowIR/machine proof.
Strict first source points now physically installed header9:1,
28:1/29:1. Actual raw /evidence/S40/receipts/initializer-list-installed.
Neither selected header nor these ordinary proofs claim arbitrary
Strict list lifetime or complete parser/own-source bootstrap.
