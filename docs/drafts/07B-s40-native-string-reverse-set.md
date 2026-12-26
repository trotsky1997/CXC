# Actual selected char-string reverse membership search

S40 only. The original CXC entry reached actual
cxc_interpret_input_plan.h:37:38–49, missing string
find_last_of for path separators. Real driver and
platform users require the set and character forms.
Actual support/archive.cpp:10/37/57/93 and
asm/module_conditions.cpp:9 also require its inverse
membership for padding/whitespace, using the same
genuine reverse byte kernel, not an unrelated façade.

Primary semantics: C++ working draft [string.find]
https://eel.is/c++draft/string.find and [string.view.find]
https://eel.is/c++draft/string.view.find. For reverse
membership the greatest valid index is bounded by the
specified inclusive position and existing source length,
and the code unit matches any set element (or none for
the complementary operation). If none satisfies this,
return npos. The counted overload includes every byte;
the NUL-terminated form uses the existing actual length,
owned-string form its exact counted length and char form
one byte. This selected runtime char-only implementation
does not invent generic string_view conversions or a
full constexpr standard string.

One actual checked reverse scan in native_char_string.hpp
serves both operations, with empty source/set and
position clamp before subtracting, explicit stop at
index zero (no unsigned underflow), exact char traits
membership including embedded NUL/high bits, no source
mutation or allocation. The current actual path-language
detector is moved unchanged from cxc_interpret_input_plan.h
to its narrow real production header, included by the
original planner, so the direct fixture uses its genuine
C/C++/separator/extension choices without rewriting
future unrelated numeric conversion.

The narrow actual fixture covers separator and dot path
search, positional clamp/no match and empty, counted
and owned sets with high bytes and embedded NUL versus
C strings, archive padding and whitespace trim, pointer/
size/capacity unchanged, 1,022 one-byte/position queries
over all 256 byte values plus full-byte-set operations,
and exact original path-language cases. Actual typed
and dependency work, object/internal link/target42,
allocation trace; unrelated overload and same-source
Strict rejects unsupported scope. No repeated previous
broad string/vector test or Native Strict product claim.

Measured first actual direct gate (existing selected G1 compiler, explicit
one-header source overlay): 5/5 passed, 3.620551692 s outer / 3.522847778 s
inner. Actual ordinary compile 792.593827 ms, internal link 767.644892 ms,
target exit 42 in 36.497053 ms. The target validates 17 groups, all 256 byte
values, 1,022 exhaustive position queries and eight real language-path
cases. Actual typed work: 3,386 walk nodes, 6,288 type requests / 250 rows,
1,666 entity requests / 585 rows, 331 direct calls and three template
instances. Dependency facts: 74,709 input bytes, 20 identities, 121 probes.
Object 50,040 bytes; internal image 28,672 bytes, seven objects, 10 archive
inputs, 22 decoded / four selected members, 790 checked relocations;
25 actual owner mappings / 25 unmaps. Unsupported unrelated set type
rejected in 521.250079 ms, one complete semantic diagnostic, written
token at unsupported.cpp:4:57, no viable function for the call; Strict
rejected in 1,267.752348 ms with 64 complete diagnostic rows (first
CXN0001 at the actual selected char_traits_core.hpp:12:1), neither
negative produced an object. Each of the five actions executed exactly
its own expected actual compiler or target, with no extra executions.
Raw first receipt: /evidence/S40/receipts/string-reverse-set.
No duplicate direct run, no installed-candidate or self-bootstrap claim:
the next original CXC entry retry requires the matching selected install.

Matching selected installation gate: the runner's explicit installed mode
uses no source include overlay, requires the actual installed
freestanding-string header identity, retains the original production
path-language header and exact fixture, and requires all other dependencies
to be physically within the selected SDK. Only ordinary compile, internal
link and real target are executed; previous direct unsupported/Strict
controls remain retained and are explicitly not executed in this mode.

The matching selected installed narrow gate passed first 3/3,
2.103601099 s outer / 2.032781556 s inner. Actual compile 1.001845520 s,
internal link 0.910061532 s, target42 43.263874 ms. The very same
17 groups, 1,022 queries and eight actual source-language cases
passed; identical typed work, 74,709 input bytes / 20 identities and
103 actual probes (18 fewer than source overlay), 50,040-byte object,
28,672-byte image, 790 relocations, 25 mappings / 25 releases.
No negative rerun or source string include overlay. Raw
/evidence/S40/receipts/string-reverse-set-installed.

The following exact original CXC entry crossed the reverse search
and reached actual missing std::to_string in
dev/cxc_interpret_input_plan.h:98:26–28 (undeclared name).
Compiler 8.127624996 s, outer 10.055424313 s, no accepted object.
Raw /evidence/S40/receipts/cxc-full-selected-g1-span-map-math.
This is a real new frontier, not accepted original product.
