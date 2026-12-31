# S40 G1 actual selected overflow_error

CP76 original formatter core matching CP75 crossed counted appends to
source120:19-21 undeclared std::overflow_error. One ordinary Native
compile2.745756683 s rc1, no object/link/target. Raw
/evidence/S40/receipts/cxfmt-core-original-apply-edits-counted.
Actual map_offset checked add throws this exact type and message when
b > max(size_t)-a; real existing cxfmt_offset_mapping_overflow.cpp
catches std::overflow_error twice at max bounds. No removed guard,
runtime_error substitution or trap.

Add exact selected std::overflow_error publicly derived from actual
std::runtime_error per C++ [overflow.error] (https://eel.is/c++draft/overflow.error).
Reuse actual existing immutable message_owner and inherited what;
const char* and selected string constructors, noexcept copy/assignment/
destruction, rvalue ordinary copy semantics consistent with existing
class family. No duplicated message allocation/owner, new generic
exception family or constexpr/full stdexcept claim. Exact provider
ABI and public adapter/definition, no changed archive/header count.

Actual two-TU direct control uses true provider, C-string/embedded NUL
message ownership/copy sharing/move copy semantics/self-assignment,
destruction/release, exact named/unnamed and runtime_error/exception
super catches, wrong logic_error/out_of_range siblings, real max offset
guard and exact throw message. Actual selected dependency/typed/ELF
provider and consumers, readelf physical RTTI/vtable/groups/relocations,
internal native link/target42, exact observed mmap/munmap addresses/
extents (no unmatched mapping waiver). Rvalue catch and same-source Strict
refusal separate. Actual package validator owner lane2 receives real
physical provider inventory and fixes only exact verified material;
no broad archive relaxation. Matching installed positive consumes exact
three selected physical headers and one selected stdexcept member
without direct overlay/provider or repeated negative controls. One
actual original core causal only after matching package and authorization.
No full formatter or self-bootstrap claim. Measurements pending.


Actual direct provider and two-TU selected Native gate PASS eight
actions matching immutable CP76 SDK. Actual provider compile
1.222969417 s, ELF41488 B/24 inputs; readelf physical 0.023901980 s.
Eight strong overflow_error functions in section22: C1/C2 char and
copy (159 B each), assignment26 B, D2/D1 155 B each, D0 305 B.
Physical weak name19 B section43 and typeinfo24 B section44,
strong vtable40 B section30. Exact physical groups/relocations/imports
in provider-elf.stdout, lane2 handles selected archive validator only.
Actual thrower compile2.107934155 s/17624 B/39 inputs, consumer
2.080779625 s/38712 B/40 inputs, ordinary typed accepted.
Internal native link1.277827110 s, 11 objects/1698 relocations/41072 B
validated image, prior selected stdexcept decoded1 selected0 because
actual explicit current provider. Target42 0.031383315 s exact typed
catch/base/sibling/owned message and max guard controls; 18 successful
maps/18 exact address/extent releases, 1310 requested mapped bytes,
no outstanding, no brk/stdout/stderr. Actual invalid rvalue catch rc1
0.946656410 s and Strict rc1 2.298349822 s, no objects.
Raw /evidence/S40/receipts/overflow-error-source.
No archive admission yet: matching selected install awaits exact
physical validator. Installed positive and original core causal only
after actual selected proof; no direct replay/full formatter or
Strict/self-bootstrap claim.

Matching CP77 selected archive PASS eight exact physical controls,
44952 B archive, unchanged selected component count. Actual installed
positive four actions on final CP77: thrower1.666648032 s/17624 B,
consumer1.755461514 s/38712 B, selected three physical header byte
identities; internal link1.171002827 s, 14 objects/2431 relocations,
57496 B validated image, actual stdexcept decoded1 selected1 (no
explicit direct provider). Target42 .030961596 s, 18 exact maps and
releases, no outstanding, no stdout/stderr/brk. Raw
/evidence/S40/receipts/overflow-error-installed. Direct tests and
negative controls not replayed.
One original cxfmt.cpp ordinary compile, current15142 B real canonical
plan, matching CP77, crossed overflow_error source120 to source133:5-10
no viable assignment operator for the class object; rc1 2.632042864 s,
no object/link/target. Raw
/evidence/S40/receipts/cxfmt-core-original-selected-overflow-error.
No full formatter, Strict or self-bootstrap claim.
