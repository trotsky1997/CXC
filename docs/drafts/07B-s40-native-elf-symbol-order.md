# S40: actual AssemblyWriter stable symbol ID order

The CP18 real ELF object writer crossed its preceding dependency
and reached dev/src/native/object/elf_object_writer.cpp:727
std::stable_sort. The actual AssemblyWriter collects a sequence
of uint32 symbol IDs per section in original insertion order;
the comparator reads the actual ObjectFile symbol.value (uint64
section offset). Equal-valued labels must keep the original ID
order for emitted assembly. No need for a falsely generic
standard stable_sort.

The concrete production helper uses actual Symbol and vector<uint32>
types, validates each input ID before any output mutation, rejects
owner/scratch alias, then reserves the full scratch extent through
the existing actual checked vector allocation before sorting.
One reusable scratch owner across all sections, no per-merge
allocation, bottom-up runs with checked width/end arithmetic
(n-first, n-middle, n-width), stable two-way merge (left on
equality), alternate input/scratch buffers, at most one final
copy back. O(n log n) comparisons/writes, O(n) scratch, no
recursion, quadratic insertion or host algorithm fallback.
The comparison reads actual validated Symbol values and scalar
writes cannot throw. Failed scratch allocation propagates typed
existing vector failure before output mutation (source guarantee,
not an injected allocation failure); invalid IDs and alias rejection
are actual preservation checks. Instrumentation is compile-time
opt-in, with no counter writes in the actual production call.

Focused fixture uses actual production Symbol and helper:
seven mixed/tied IDs exact expected stable order and actual
13 compares / 21 writes / 3 passes / 7 copy-back; invalid-ID
and alias unchanged, empty and singleton no scratch change;
1024 actual IDs with descending initial order and 23 colliding
symbol values, permutation, sorted values and original equal
order checked, actual 8,967 compares / 10,240 writes / 10
passes / zero copy-back; second smaller independent section
reuses actual scratch data address and capacity (5 compares /
8 writes / two passes / zero growth). One internal compile,
link and target42, actual typed/dependencies/ELF/allocation
trace, same-source Strict refusal is expected (ordinary dynamic
owner/pointer traversal, no broad safety claim).
No broad standard algorithm claim or full bootstrap.

Actual CP19 source-owned first gate passed 4/4 using the current
CP18 installed compiler, outer 4.987124485 s / inner 4.906822366 s.
Actual compile 1.485302668 s, internal link 875.399036 ms,
target42 30.476755 ms. All 11 target groups accepted, including
exact actual small 7 validated / 13 comparisons / 3 passes /
21 merge writes / 7 copy-back / 1 scratch growth; large 1024
validated / 8,967 comparisons / 10 passes / 10,240 writes /
0 copy-back / 1 scratch growth; reused 4 validated / 5 compares /
2 passes / 8 writes / 0 copy-back / 0 scratch growth.
Actual invalid ID and alias preserve output. Physical owner
9 maps / 9 releases. Typed work 6,778 walk nodes, 8,934 type
requests / 459 rows, 2,333 entity requests / 1,070 rows, 346
direct calls, 16 template instances. Actual dependency facts
145,639 input bytes / 34 identities / 294 probes. Object
65,256 bytes, internal image 40,960 bytes, 10 objects / 10
archive inputs / 22 decoded / 7 selected members, 1,417
relocations. Same-source Strict actual reject 2.390252855 s,
64 complete diagnostics (first CXN0001 actual target_model.h:52:1),
no object. Each of four actions had only its expected compiler
or target executable. Raw /evidence/S40/receipts/elf-symbol-order.
No actual full ELF original TU acceptance yet; no duplicate
gate or product rebuild.


Actual new original ELF writer crossed stable_sort to missing
std::sort of its actual offsets at elf_object_writer.cpp752:3,
compile3.430255505 s rc1/no object/link. Raw
/evidence/S40/receipts/cxc-distinct-required-tu-g1-cp19-alias-compare-transaction.
No complete original source acceptance.
