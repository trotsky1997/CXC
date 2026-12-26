# S40: actual skipped conditional stack without bit proxy

CP18 original lex/post_tokenizer's real selected compile reached
native_vector.hpp:382:5–17, the exact current selected element
lifetime static_assert. The diagnostic does not expose T, so do
not claim it is uniquely caused by this migration. The actual
included preprocessor.h:477 declares std::vector<bool>
skipped_sections_. Existing selected owner explicitly rejects
bool, with prior actual bool negative gate. Source inspection
found exactly clear() in preprocessor_directives.cpp:255,
the alias reference at 280, and that function's actual push(false),
empty(), back() Boolean guard/else assignment and pop_back().
No bit proxy identity, borrow, or arbitrary element operation.

The real declaration and exact local alias now use the same
source-owned SkippedSectionStack = std::vector<uint8_t>. Built
from the existing actual byte-vector owner; each actual assignment
from bool stores 0/1; no generic vector<bool> facade, no extra
container or changed error text/skip logic. The stack still
owns its actual conditional nesting state and checks empty before
back or pop. One byte per level rather than a packed proxy.
Focused direct actual unit calls that production alias, checks
0 and 1, actual nested back/pop/clear logic, 256 nested levels
with alternating bool state verified on reverse pop. Existing
actual selected owner and per-element lifetime unchanged.
Actual direct compile/internal link/target and physical counts,
no redundant old generic vector negative. Original actual lex
row must be retried once when matching source/SDK is ready;
its next precise diagnostic remains unknown.

Actual CP19 source alias first gate passed 3/3 on the current
CP18 installed compiler, outer 2.425287456 s / inner
2.345995748 s. Actual compile 1.333630606 s, internal link
862.539553 ms, target42 33.882130 ms. Ten validated target
groups, 256 nested levels, 259 actual pushes / 258 pops /
one clear. Actual seven owner mappings / seven releases;
typed work 5,458 walk nodes, 6,286 type requests / 367 rows,
1,801 entity requests / 847 rows, 297 direct calls, 10
template instances. Actual dependency facts 126,614 bytes /
32 identities / 279 probes, 34,056 object bytes, 32,768
image bytes, 10 objects / 10 archives / 22 decoded / seven
selected members, 1,177 relocations. Each actual action ran
only its expected compiler or local target. Raw
/evidence/S40/receipts/skipped-section-stack. No repeated
generic vector negative or claim that the actual original lex
TU now accepts; next matching original row is the frontier gate.


Actual new distinct original lex compiler crossed the byte stack
and reaches Strict64 complete source proof diagnostics, first
char_traits_core.hpp12:1 class scope. Actual7.075162589 s rc1,
no object/link. Raw
/evidence/S40/receipts/cxc-distinct-required-tu-g1-cp19-alias-compare-transaction.
No full Strict original acceptance.
