# S40: actual counted diagnostic record separator join

Coherent CP22 original outer entry crossed counted output and
rejected std::replace at cxc.cpp:836:4–6. Actual 8.654177613 s
original Strict compile, no object/link, raw
/evidence/S40/receipts/cxc-full-selected-g1-cp22-target-output-numeric.
The actual Compilation::collect has already passed
FactRecords::valid (complete newline-delimited records),
removes the final newline and replaces each remaining LF
with comma for the existing JSON diagnostics array.

Primary C++ draft [alg.replace] https://eel.is/c++draft/alg.replace:
one equality predicate per element, replace only matching
elements. The exact source-owned one-pass counted helper
replaces only literal LF with comma; no generic standard
algorithm facade, C-string truncation, allocation, locale or
mutation of any other byte. The real join helper removes the
validated trailing LF, then uses that same helper; empty is
unchanged and an invalid missing final separator refuses
without mutation. The caller's actual prevalidation/global
raw NUL rejection and diagnostic status remain intact.
Instrumented mode counts examined/replaced bytes; the actual
production specialization has no counter writes.

The direct target verifies all 256 byte values (256 examined,
one replacement) with same data address, capacity, length
and trailing NUL (interior NUL/high bits preserved); two
complete actual FactRecords records with exact final comma
join and retained escaped textual LF/UTF8; repeated separators,
empty and missing-final refusal with zero mutation. Actual
typed/dependency/ELF trace and owner maps/releases, ordinary
Native only, no full product claim or generic algorithm gate.

CP23 focused actual first PASS3/3, outer 2.392536647 s,
observer 2.289297133 s, one CXC compile 1.254442248 s,
one internal cxclinker link 0.928778291 s, real target rc42
0.029709889 s. Seven groups passed: exactly 256 examined,
one replaced, two joined records/one joined separator,
repeated run four examined/three replaced. Ten anonymous
owner maps and ten releases; no failure-mode action.
Actual object 46,920 B, image 28,672 B, nine link objects,
22 archive members decoded/six selected, 793 image
relocations. Typed facts: 4,685 walked nodes, 291 type
rows, 736 entity rows, 376 direct calls, six template
instances and 28 dependencies. Physical dependency work:
92,668 input bytes, 29 identities, 175 probes. Raw artifacts
/evidence/S40/receipts/diagnostic-record-join/observation.json
and action traces. No repeated actions or complete Strict
bootstrap claim; original product TU remains a separate gate.

Matching coherent CP23 original outer entry genuinely crossed
the std::replace frontier, now complete 64-error Strict CXN0001
receipt (first namespace constexpr globals at
native_descriptor_linux.hpp11:1 and 12:1, then actual stdio
type alias declarations). One actual compile 11.737062639 s,
outer 13.777550588 s, inventory 709 sources/14,074,231 B,
no object/link/target/G2. Raw
/evidence/S40/receipts/cxc-full-selected-g1-cp23-dump-byte-boundary.
This establishes dependency advancement, not an accepted
Strict full source or completed self-bootstrap generation.
