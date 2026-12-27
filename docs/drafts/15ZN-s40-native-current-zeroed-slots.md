# S40 G1 fixed zeroed semantic hash-slot owner

Actual original cppgm CP161 crossed iostream but refused lookup.h:352:43,
variable of incomplete type. The exact source is std::vector<Slot,
ZeroedAllocator<Slot>>, and the selected Native vector has only its
default allocator specialization; the generic allocator-bearing
template stays incomplete. No standard vector widening or compatibility
allocator interface.

The entire actual old allocator usage consists of three NameLookup
slot arrays (key, overload, member) and one TypeTable interning array,
and four corresponding grow scratch arrays. Existing ownership is
sized calloc, indexed/range-scanned and swapped; no resize or container
algorithms. Replace those exact declarations and scratch allocations
with a fixed-count private ZeroedSlots owner, retiring the now unused
allocator header. Preserve all growth masks, order, insertion logic
and actual source count limits. Growth extent uses checked doubled_size.

The owner requires actual trivial/copyable/destructible implicit-
lifetime T and fundamental allocation alignment, bounded ptrdiff
and checked count, checked actual returned address alignment, typed
allocation failure, no copy, sole-owner move/swap/free and bounds-
checked indices. calloc starts suitable implicit lifetimes under
C++20; no nontrivial construction is skipped. Each source-local slot
explicitly lists every value-initialized scalar field (including
LookupResult nested pointer, bool, enum/integer identities) and checks
its actual representation byte by byte, excluding aggregate padding;
only the real all-zero representation is admitted, rather than assuming
arbitrary null pointer or all-zero class representations. Empty owner
has null begin/end with no null arithmetic or allocation. Allocation
failure changes no existing live owner; successful swap retains old
storage until actual reinsert finishes and releases exactly once.

The focused host fixture covers the same production owner on the
four exact representative slot shapes. Actual selected Native fixture
requires real strong main, actual calloc/free imports and selected
dependency identity, then real internal link and target42. Checks
fresh owners zero, preserve data/addresses through swap/grow move and
self-move, replace previous owner, empty owner and const bounds.
Four actual refusals cover count overflow, wrong zero contract and
empty/end access. Six actual owner pointer/extent rows correlate each
logical allocation to its exact actual anonymous mapping and subsequent
release, rather than inventing allocation counters. No ordinary source
table behavior or generic Strict claim from the fixture. A separate
causal actual original cppgm compile is required after this scoped
fixture passes, no previous accepted fixture replay. Actual focused host compile/link accepted 1.884119059 s (35,656-byte
image), target42 0.002371014 s, six pointer/extent rows, no stderr.
Selected CP144 Native compile rc0 2.127608877 s, 65,360-byte ELF,
50 identities / 121,157 input bytes, actual strong main, calloc/free
imports. Selected internal link rc0 2.639313672 s, 65,920-byte image.
Actual target42 0.026284140 s, six pointer/extent rows 165 bytes, no
stderr, four actual refusals and zero/move/swap tests all passed.

Each six real logical allocation was matched to the actual mapping
and exactly one later successful release: 16,384 / 32,768 / 8,192 /
4,096 / 8,192 / 12,288 logical bytes = 81,920 total. Actual mapping
lengths 16,423 / 32,807 / 8,231 / 4,135 / 8,231 / 12,327;
all returned user pointers were 32 bytes into their respective mappings.
Replacement owner release immediately followed the third mapping
(trace lines3/4); first original map preserved until trace line26,
second until25, later three released24/23/22. Whole trace 13 actual
mappings/13 successful releases. This proves actual bounded owner
operations, not the complete semantic lookup tables. Raw
work/cp162-current-zeroed-slots-native/receipts. One separate actual original cppgm causal compile using the same
current CP144 selected producer reached semantic_unit.h:298:40, use
of a deleted function, after crossing the old incomplete allocator-
vector declaration. Actual compiler rc1, 5.272525587 s; stderr340
bytes, no object, link or replay. Raw
work/cp162-current-original-cppgm-zeroed-slots-native/receipts.
No inference about the precise deleted operation until source/typed
cause is checked.
