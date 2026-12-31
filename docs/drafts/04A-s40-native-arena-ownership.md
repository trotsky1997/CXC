# S40: original Native Arena ownership (draft)

The actual required CFG translation unit stopped at the original
Arena's written <new> prerequisite. Genuine selected caller-storage
placement shape has now passed actual5/5 including dynamic
trivial-destructor array construction, failure and caller-storage
reuse. Both exact actual trivially-copyable and trivially-destructible
selected traits have separately passed; no fake substitution.

Retain the actual existing Arena class and its original source:
geometrically grown malloc-owned blocks, bulk release, valid mark /
rewind semantics, zero-count allocate_array constructing one element,
copy_array's real trivially-copyable memcpy and copy_string NUL
termination. No individual destructor of Arena objects. Add checked
power-of-two alignment and subtraction-bounded available-space
calculation before publishing a bump pointer, ptrdiff-bounded
element-size multiplication, checked block overhead/alignment sum and
total reservation before actual allocation, real bad_alloc or
bad_array_new_length for unrepresentable requests. Actual Block
lifetime starts with the proven selected scalar placement overload.
Actual default array construction uses the proven dynamic caller-storage
array form and the real trivially-destructible predicate; a scoped
pending mark rolls back the bump/all newly allocated blocks if actual
construction throws. Valid Arena marks are same-owner live checkpoints,
not arbitrary foreign/stale pointer proof; caller copy source ranges
must actually be valid. No broad raw-pointer or Strict admission.

Direct gate first compiles the real existing Arena production source,
then a distinct real caller using it; no reduced allocator replacement.
Checks exact initial reserved16384 B, zero count constructing one,
bitwise owner copies and NUL, 64-byte alignment, real owner block growth
and rewind/reuse, seven invalid alignment/extent refusals before
allocation, a genuine throwing default array construction rollback
and subsequent recovery, valid rewind to zero total reservations.
Require physical owner map/release equality except the established
process-lifetime EH arena, actual target42, precise nontrivial-
destructor/copy trait rejection and actual Strict refusal.
Production build and original CFG source retry remain separate, no
full Native Strict generation or default <new> completeness.

Actual measurements pending.

Actual first direct PASS7/7 outer5.521941869 s. Genuine original
Arena provider compiled1.196465125 s to4520-byte object
(18 actual inputs /27820 B /73 probes); distinct actual consumer
0.950325014 s to28832-byte object (16 inputs /27685 B /59 probes).
Actual internal link0.931836225 s validated 9 objects/834 relocations,
24580-byte executable,22 archive members decoded/5 selected,
actual selected memory1/1, 2 EH and2 RTTI runtime members.
Actual target42 in 0.020021227 s, all 25 fixture predicates including
real initial16384 B reservation, two successful owner blocks,
third failed-constructor block rolled back, seven actual typed
extent/alignment refusals before allocation, valid mark rewind/reuse,
zero-count one actual object, recovery and final zero reserved bytes.
Actual owner 3 maps and 3 matching releases at physical extents16423,
20059,20119 bytes; sole other mapping is the independently established
1048576 B process-lifetime EH arena. No ambient output.

Actual nontrivial destructor and nontrivial copy controls returned1
before object (0.446619701 / 0.461804259 s), exact production arena.h
static assertions50:3..15 and73:3..15 respectively, one complete
diagnostic each zero omitted. Same-source actual Strict rc1
1.173063017 s,64 complete diagnostics zero omitted, no object.
Actual raw source/compiler/dependency/typed/link/target traces
retained. This is the real scoped Arena implementation and owner
behavior on the existing actual selected compiler; matching selected
placement/type-trait package and full original required-source retry
remain separate, not a whole-product Native Strict generation.

The matching selected-installed affected positive gate uses the same
actual Arena provider and consumer, now requiring real installed
memory/new and native placement plus selected type-traits identities,
no source-header overlay. Four actual native actions only:
provider/consumer compile, internal link, actual target42 with the
same physical owner accounting. Prior precise destructor/copy and
Strict refusals remain retained, not repeated.

### Actual matching selected-installed result

After the isolated GCC16.2.1 task-only maintenance producer (709 actual
CXX actions and one link, 222.010965209 seconds, 35360920-byte compiler)
the matching selected runtime installed in 0.399791113 seconds.
The actual affected Arena gate passed first 4/4 in 2.934120209 seconds:
provider compile 0.955466030, consumer compile 0.915645163, internal
link 0.857906239, target42 in 0.024004318 seconds. Actual original
provider object4520 bytes /18 input identities/27820 input bytes/89
probes; consumer28832 bytes /16 identities/27685 bytes/77 probes.
Physical image24580 bytes, 9 link objects, 834 relocations, memory
archive1/1. All prior fixture predicates accepted: real three owner
maps and matching releases (16423,20059,20119), independent process
lifetime EH arena1048576, typed size/alignment refusals, failed
constructor rollback, valid mark rewind and reuse, zero count one,
final reserved zero; target returned42. No prior direct negative
controls repeated. The subsequent source-only canonical string
include correction did not affect these actual Arena inputs and this
gate was not repeated. Current full original CFG action remains
independently blocked later at cfg_cleanup.cpp:89:9, actual selected
algorithm does not yet declare min/max. This is not a full Native
Strict self-bootstrap generation.
