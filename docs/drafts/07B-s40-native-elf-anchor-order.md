# S40: exact AssemblyWriter owned ELF anchor ordering

CP19 original actual ELF writer crossed stable symbol order and
reached elf_object_writer.cpp:752:3, std::sort on the actual
offsets vector. Compiler 3.430255505 s, no object/link;
raw /evidence/S40/receipts/cxc-distinct-required-tu-g1-cp19-alias-compare-transaction.
The real immediately following unique/erase eliminates equal
physical uint64 offsets (relocations and symbol ends), so the
two operations are one exact source-owned transformation.

Primary C++ draft [sort] https://eel.is/c++draft/sort and
[alg.unique] https://eel.is/c++draft/alg.unique describe
O(N log N) comparison ordering and adjacent equality compaction
with exactly N-1 predicates for nonempty input. Here no generic
standard facade is required, just the actual owned vector<uint64>
anchor range. In-place max-heap uses a hole carried in a scalar,
checked child indexes (root<count/2, child+1<count), one build
heap pass and one extraction per remaining element; no recursion
or additional storage. Ascending order then linear compaction,
only writes changed destination indexes, shrinking existing
owner without allocation. Empty/singleton no mutation,
all arithmetic on checked range extents. Actual code called
from AssemblyWriter, not a separate dead-end example.
Instrumentation is compile-time opt-in; no production counter
writes. No dynamic pointer/owner Strict claim.

Focused fixture validates mixed high unsigned values/zero/
maximum/duplicates exact expected order, all equal, empty and
singleton, 1024 descending distinct and 1024 colliding values
with all 257 expected unique outputs. Exact independent expected
operation counts asserted (heap comparisons/writes/extractions/
sifts plus unique comparisons/writes/removals); original data
address and capacity unchanged during each actual sort/unique.
Actual ordinary Native compile/internal link/target42 and
owner mappings; same-source Strict exact negative only for this
new scope, no previous algorithm replay. Actual original ELF
source retry follows matching gate; no full bootstrap claim.

Actual CP20 source-owned first gate passed 4/4, outer
4.738146380 s / inner 4.673994708 s. Actual ordinary compile
1.564791696 s, internal link 850.201163 ms, target42
43.835549 ms. Nine validated groups, original address/capacity
unchanged across each sort/unique. Exact target checked work:
mixed 27 heap comparisons / 29 writes / seven extractions /
11 sifts / seven unique comparisons / four writes / three
removed; equal 18 / 14 / 7 / 11 / 7 / 0 / 7;
reverse1024 16,407 / 9,565 / 1,023 / 1,535 / 1,023 / 0 / 0;
duplicates1024 17,292 / 10,680 / 1,023 / 1,535 / 1,023 /
256 / 767, leaving 257 exact expected values. Actual fixture
four mappings / four releases. Typed work 5,997 walk nodes,
7,025 type requests / 380 rows, 1,952 entity requests /
889 rows, 320 direct calls, 13 templates. Dependencies
130,700 bytes / 33 identities / 284 probes; 48,984-byte object,
36,864-byte image, 10 linked objects / 10 archive inputs /
22 decoded / seven selected members, 1,301 relocations.
Same-source Strict actual reject 2.111888656 s, 64 complete
diagnostics (first CXN0001 selected char_traits_core.hpp:12:1),
no object. Each action executed only its expected actual
compiler or local target. Raw /evidence/S40/receipts/elf-anchor-order.
No duplicate gate and no full original ELF TU acceptance claim.


CP20 actual matching original ELF writer crossed sort and unique
and reaches elf_object_writer.cpp898:48 missing std::max,
actual3.613580262 s rc1/no object/link. Raw
/evidence/S40/receipts/cxc-distinct-required-tu-g1-cp20-exception-boundary.
