# S40: shared exact unsigned ELF contents / CFG endpoints

CP20 original actual ELF writer crossed uint64 sort/unique and
reached elf_object_writer.cpp:898:48, undeclared std::max at
max(at, strings[s].offset). Actual 3.613580262 s compile, no
object/link. Raw /evidence/S40/receipts/cxc-distinct-required-tu-g1-cp20-exception-boundary.
The same actual AssemblyWriter::contents selects a minimum
definition/section limit and nested four-way minimum of
definition/end/fragment/label. Every operand is uint64_t
(the actual missing-record sentinel is UINT64_MAX); no signed
conversion or reference lifetime requirement.

The verified actual CFG switch range already had precisely
unsigned 64-bit scalar min/max value operations. Extract its
existing two comparison expressions into one shared
source-owned scalar_u64_order.h, preserving same-width values /
one compare and original operand preference on equality.
The current CFG domain names delegate to that same implementation
(no change to CFG source traversal or selected SDK facade).
The actual ELF expressions call source-owned domain bounds
on the exact original operands, including the three comparisons
for the four-way limit. No arithmetic, widening, pointer lifetime,
allocation, generic std facade or changed surrounding byte
length checks. Original min/max reference-return and value use
are consistent here (all results copied to uint64); primary
C++ draft [alg.min.max] https://eel.is/c++draft/alg.min.max.

The new direct fixture covers both actual ELF domain helpers
and the only affected CFG wrappers, all 64 pairs of eight unsigned
boundary values and 4096 four-way selections, against independent
sorted boundary indices; exact old CFG range initialization
and eight transitions, four explicit ELF contents limit
cases. 256 pair-helper calls, 12,288 actual scalar comparisons
in four-way limits, 16 CFG transition calls; no container
allocation, actual internal link/target42 and precise
same-source Strict refusal. No duplicate broad prior CFG test
or new std min/max façade. Original ELF row retry only after
matching new candidate, no complete Native self-bootstrap claim.

First actual ordinary compile succeeded and emitted retained
2,936-byte object, accepted complete dependency facts and typed
source identities. The observer then rejected strict equality
of written dependency paths (outer 563.394892 ms, before
link/target). Actual compiler preserved both legitimate
written spellings of scalar_u64_order.h: direct support path
and native/object/../../support/scalar_u64_order.h. Both
actual dependency rows identify the very same physical
device35/inode6588941/388-byte file; the canonical input sets
agree exactly. The observer correction requires every raw
typed spelling present in dependency facts, verifies each raw
input's actual stat identity and extent, allows extra spelling
only if it is samefile of that exact raw typed input, and
retains full canonical required-source/selected SDK provenance
equality. No blanket removal of path checks, no product change.
The one successful ordinary object and trace are retained;
resume executes only missing link, target and Strict.
Raw /evidence/S40/receipts/elf-contents-bounds.

Actual retained-object continuation passed the missing 3/3
actions, outer 1.738092979 s / inner 1.600659961 s. The earlier
ordinary compile remained physically retained (actual rc0,
no second compile and individual timing unavailable).
Internal link 945.111668 ms, target42 13.163727 ms, actual
same-source Strict reject 562.623563 ms, 17 complete diagnostics
(first CXN0001 at fixture main.cpp:10:5, fixed scalar local
array lifetime/initializer), no strict object. Four groups,
64 boundary pairs / 256 pair-helper calls, 4,096 four-way
queries / 12,288 scalar comparisons, eight transitions /
16 CFG range calls and four real ELF context checks. Zero
owner mapping/release and zero selected archive members.
Actual typed 398 walk nodes, 773 type requests / 15 rows,
186 entity requests / 65 rows, 18 direct calls, no templates.
Eight raw dependency paths, seven raw typed / seven canonical
identities, actual 10,080 bytes / seven input identities /
12 probes. Retained 2,936-byte object, 8,192-byte image,
two objects / 10 archive inputs / 22 decoded / zero selected
members, 32 relocations. Prior observer refusal retained;
no contaminated single-suite timing claimed. Raw same
/evidence/S40/receipts/elf-contents-bounds.
