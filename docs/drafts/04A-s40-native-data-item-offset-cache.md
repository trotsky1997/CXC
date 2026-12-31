# S40: Native LowIR immutable initializer offset cache (draft)

Actual original CFG cleanup reached the required LowIR program's written
`<unordered_map>` at `lowir/program.h:5:2`. Inspection of the genuine
production uses shows only `Program::data_item_offsets` (mutable,
single owner, Program noncopyable) and `seek_data_item` in
`opt/function_ir.cpp`. The cache key is the exact pair of immutable
initializer first-item ID and item count, and the real stride64 sparse
byte positions are only materialized for spans larger than4096.

Use the real shared `cxc::support::BoundedHashOwner<uint64_t,
std::vector<uint64_t>>`, through the narrow
`support/data_item_offset_cache.h` owner. No fake standard map wrapper.
Preserve the original actual DataItem placement calculation as a
callback: zero item adds its written amount; nonzero chooses the
actual pointer/item type, placement alignment and storage size exactly
as before. Sparse positions are computed once, privately staged and
only published once complete, with existing accepted rows untouched
if actual evaluation or allocation fails. The selected finite owner
bounds new entries, while cached vectors remain separately owned.
Binary search selects the last sparse position <= requested byte
offset, including equal positions caused by zero-sized items, just
as the original upper_bound(want)-1. No change to the actual small-span
path or downstream DataItem interpretation.

The direct actual Native fixture exercises that real cache helper,
distinct first/count identities, same-row zero-work hits, equal
positions, maximum offset, first failing layout callback and exact
retry, deterministic bounded owner refusal and prior-row preservation.
The fixture uses known layout values to isolate cache identity and
upper-bound behavior; it is not a replacement for actual LowIR
DataItem execution. Actual work predicates check 4 entries, 20,617
layout calls across misses/failure/refusal, the failed 131-call trace,
no call for a small span, and zero recalculation on retained hits.
The actual direct Native compile/dependency/typed/internal-link/target
and same-source Strict refusal are recorded separately, with no
success claim for whole CFG source, whole optimizer or either full
selfhost generation. Actual shared production member and sole caller
are migrated; original required CFG source is retried only after the
matching producer/package is available. No duplicate hash-owner test.

Actual measurements pending.

Actual first direct PASS4/4, outer4.152321052 s. One actual ordinary
Native compile1.336179688 s (39 physical input identities / 155069 B
/ 358 actual probes, 58224-byte ELF), one validated internal native
link0.737218383 s (10 objects / 1408 relocations / 36864-byte executable,
22 archive members decoded / 7 selected, specifically selected memory
and stdexcept each decoded1/selected1, 2 EH and 2 RTTI runtime members).
Actual target42 in 0.038630889 s, zero ambient output and all 21
in-process work/failure predicates above passed; exact 4 published
cache rows / 20617 layout callback actions, 131-call staged evaluation
failure and successful retry, real deterministic length_error capacity
refusal and prior rows unchanged. Same-source actual Strict returned1
in 1.872591711 s, 64 complete actual diagnostics, zero omitted and
no object. No other executable or network attempt.

The retained actual target trace was also observed read-only after
the first pass: exactly 13 anonymous mappings, 12 matching physical
address/extent releases, with sole remaining 1048576-byte
process-lifetime Native EH allocator arena (actual EH members and
intentional throw path, as independently established earlier); all
12 scoped owner maps released. No target repetition: separate
mapping-observation.json holds exact actual read-only result, and the
observer now requires that same physical accounting. The original
required CFG source remains a distinct later actual gate on the
matching producer, not an accepted full Strict unit or generation.
