# S40 CP46: selected native counted char-view set searches

Actual original cxfmt_module_imports.cpp ordinary compile 2.223288463 s rc1,
complete semantic no member at 23:16-28, actual find_first_of. Original source
7631 B and real current manifest, one actual Native compile, no host/link/target
or object. Raw /evidence/S40/receipts/cxfmt-module-imports-original-ordinary.
Same source lines38/41 use find_last_of and find_first_not_of with literal sets.
Selected finite native_string_view.hpp lacked these methods, while the broad
unselected string_view.hpp already has corresponding forward/reverse search
algorithms and broad dependencies. Keep finite selected char-only type and
reuse actual char_traits_core::find membership kernel and matching existing
counted algorithm shape; no generic ranges, facade or hosted fallback.

Primary [string.view.find] https://eel.is/c++draft/string.view.find:
for these three operations the required result is the first eligible index
matching any byte, the last eligible matching index, or the first eligible
index matching none. Forward starts at pos; reverse clamps pos to size-1
only for nonempty view. Out-of-range forward, no match and empty hay return
npos; empty membership set returns npos for matching searches and the start
for nonmatching when within hay. Character and terminated/counted pointer
overloads delegate to the same counted view route. No use of null+0,
out-of-bounds read, reverse unsigned underflow, hidden owning copy or allocation.
Valid readable byte extents remain caller-owned preconditions. Null terminated
input and count exceeding existing PTRDIFF_MAX guard fail-stop, not standard
exception claims. No new substr/find/rfind or unrelated operation.

Actual fixture 18 constexpr assertions and real runtime 256 byte values,
1536 individual scalar and explicit-count search results, embedded NUL/high
bytes and formatter's three literal searches, explicit start/reverse bounds,
empty/null+zero view/sets, all-match and no-match, unchanged caller data and
three same owner view identities. Actual internal link and target42,
zero mmap/munmap/brk on actual target trace; invalid null set and oversized
counted extent fail-stop, same-source Strict rejection retains missing general
borrowed/lifetime proof. Selected wrapper/dependency identities and ordinary
typed facts checked; no generic Strict admission. Matching installed positive
only after actual direct proof and selected header refresh; no header count
change. No original formatter retry before actual matching SDK prerequisite.
Source/test/observer/doc isolated only, not yet actual execution.

## Actual selected source gate

First actual direct 6/6 on final CP45 matching Native CXC
installed-g1-cp45-expected-alternative-observer-runtime. Raw
/evidence/S40/receipts/view-set-search-source, with physical source overlay
only. Actual compile 0.904905917 s, ordinary typed accepted, 14224 B ELF,
11 actual input identities, 7943 B selected header, 18 constexpr assertions.
Actual internal link 1.056544077 s rc0, 2 objects/107 relocations,
29 checked input sections/50 input symbols, validated 12288 B executable.
No optional archive member selected. Target42 0.013878066 s: actual 256
byte values and 1536 byte search results, 3 same owner views, unchanged
caller bytes, zero mmap/munmap/brk on target trace. Invalid null set actual
SIGILL -4 in 0.057173923 s; oversized counted extent actual SIGILL -4 in
0.054191795 s. Same-source Strict refusal rc1 1.016561865 s, no object.
No generic borrow or Strict proof. Matching installed positive only after
actual joint producer; then sole original formatter causal probe. No repeats.

## Matching actual installed positive

Actual installed-g1-cp46-writer-view-assign-tags-runtime selected header
positive 3/3. Raw /evidence/S40/receipts/view-set-search-installed. Existing
installed header byte-identical 7943 B, actual compile 0.756011660 s,
14224 B ELF, 11 inputs, 18 assertions. Internal link 1.073071648 s,
2 objects/107 relocations, validated 12288 B executable. Target42 in
0.016820343 s, same all256 bytes/1536 actual results, 3 owner identities and
zero mmap/munmap/brk. No direct negative repetitions or speed ratio claim.
Await sole causal original formatter result; no full Native leaf yet.

One actual independent original cxfmt_module_imports.cpp causal retry with
matching installed CP46 selected SDK crossed the former line23 find_first_of
refusal to line40:27-32 gap.substr (no member of that name). Actual ordinary
compile 2.217753611 s rc1, no object/link/target. Raw
/evidence/S40/receipts/cxfmt-module-imports-original-selected-search.
This is only genuine original-source frontier advancement, not accepted
ordinary body or a self-bootstrap generation. No repeat.
