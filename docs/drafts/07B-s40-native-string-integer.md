# Selected Native char string: integer decimal conversion

S40 only, actual original CXC input plan frontier:
dev/cxc_interpret_input_plan.h:98:26–28, undeclared std::to_string
for std::size_t n (program-N.lowir). Required original compiler
sources also use integer diagnostics and labels with signed
int/unsigned int, long and long long forms. C++23 N4950
[string.conversions] https://timsong-cpp.github.io/cppwp/n4950/string.conversions
and the current draft https://eel.is/c++draft/string.conversions
describe the six integer forms and their decimal representations
(the newer draft uses format but integers retain decimal semantics).
This is exact selected Linux x64 runtime-only integer scope, not
floating conversions, locale, wide strings or constexpr standard
string conformance.

The existing decimal_integer_chars.cpp real kernel requires
unselected concepts/limits/expected; the selected Native output
provider already uses the same 21-byte reverse-fill strategy.
The new dependency-free counted tail is ready for reuse without
a provider change now. Exactly one stack extent of 21 characters;
one division/remainder per decimal digit, optional sign, no NUL
inside the temporary extent, no host formatting or temporary
owned string. Converting negative signed values to unsigned then
subtracting from unsigned zero avoids negating any signed minimum.
The final selected owner copies the exact suffix and installs its
own terminator, one allocation for nonempty output. If allocation
fails, actual typed std::bad_alloc is thrown through the existing
selected memory ABI, not falsely reported as success or trapped
by an unrelated old public assign contract. Allocation failure
is specified by this checked source branch, not claimed injected
by the fixture.

The actual original plan expression is extracted unchanged into
the production path helper and called by the original planner.
The direct fixture validates all six overloads and LP64 extrema,
zero, negative boundaries, integer promotions, nineteen decimal
power boundaries and adjacent unsigned values with independently
constructed expected character patterns, eighteen negative
powers, counted result and terminator, six exact original
LowIR path cases, actual typed/dependency/physical proof and
the no-fallback native target exit 42. Unsupported floating
conversion and same-source Strict are real negative controls.
Prior reverse-set gates retained, no broad string rerun and no
full product acceptance claim.

The shared char_traits declaration extraction is independently
owned by lane5 and actual direct fixture tracks that exact
source identity alongside the two new string/decimal headers.
Installed matching mode requires actual selected header identities,
no overlay, only positive actions; direct negatives are retained.

Measured actual direct first gate: 5/5 passed, outer 5.108128010 s,
inner 5.008201981 s. Ordinary compile 1.356532757 s, actual internal
link 1.003719612 s, target42 229.123616 ms. Nine validated groups,
96 direct conversions and six actual production path cases (102 decimal
calls total). Actual typed work 3,408 walk nodes, 6,253 type requests /
265 rows, 1,654 entity requests / 605 rows, 343 direct calls, three
template instances. Actual dependencies 76,203 input bytes, 22
identities, 129 probes; 54,496-byte object, 32,768-byte image,
nine linked objects, 10 archive inputs, 22 decoded / six selected
archive members and 1,072 relocations. Physical allocation trace
120 owner mappings / 120 releases including path concatenations.
Floating input rejected with one complete actual semantic
ambiguous-call diagnostic (unsupported.cpp:3:36–38) in 712.199667 ms;
same-source Strict rejected 64 complete diagnostics (first CXN0001 at
selected char_traits_core.hpp:12:1) in 1.570947663 s. Neither negative
produced an object. Each action executed only the actual selected
compiler or resulting local target. Raw
/evidence/S40/receipts/string-integer. No direct repeat or full
self-bootstrap claim. Matching installed positive gate remains separate.

First matching installed attempt failed before acceptance because the
current shared char traits migration left the old quoted include
in owned_char_storage.hpp:5:2. Actual first compile 662.780016 ms
rejected missing include; raw /evidence/S40/receipts/string-integer-installed.
The precise source-only correction used the canonical shared include
<cx/char_traits_core.hpp>; same compiler, fresh corrected selected SDK,
no producer rebuild. Corrected actual installed-positive first 3/3
2.152571301 s outer / 2.086023834 s inner, compile 1.017473430 s,
internal link 832.592580 ms, target42 143.051911 ms; same 102 decimal
calls and 120 matched actual owner mappings/releases. Actual typed
3,413 walk nodes, 6,255 type requests / 265 rows,
1,655 entity requests / 606 rows, 343 calls, three templates.
76,617 dependency bytes / 22 identities / 120 probes, same 54,496-byte
object and 32,768-byte image. Neither earlier direct negative repeated.
Raw /evidence/S40/receipts/string-integer-installed-canonical.

The next original CXC entry crossed the to_string frontier and
failed at actual dev/../sdk/runtime/include/cx/base64_bytes_core.hpp:8:1–9,
semantic redefinition of a function, included from dev/cxc.cpp:6.
One original actual Strict compile 7.639601666 s, outer 9.497210565 s,
no accepted object/link; no dependency-facts file was emitted.
Raw /evidence/S40/receipts/cxc-full-selected-g1-enum-traits-tuple-view-arena.
No full self-bootstrap claim.
