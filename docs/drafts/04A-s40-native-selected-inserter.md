# S40 CP53 selected positional insertion adapter

Actual original CX main CP52 crossed enum serialization and stopped
nlohmann/json.hpp:5084:20 std::inserter(ret,end(ret)), 3.969475100 s rc1,
no object/link/target. Raw /evidence/S40/receipts/cx-entry-selected-g1-cp52-enum-traits.
Actual additional array and object conversion uses at 5104/5179.
Primary [insert.iter.ops], [inserter]:
https://eel.is/c++draft/insert.iter.ops
https://eel.is/c++draft/inserter

Existing selected <iterator> adds exactly insert_iterator and inserter.
They borrow a live same-container cursor; assignment invokes actual
position insert with lvalue or moved value and updates to the returned
iterator plus one, not the stale iterator. Both increments and dereference
return the same adapter (postincrement reference matters for *out++=v).
No arbitrary cursor validation, unsupported generic ranges/output-iterator
traits, owner invalidation or Strict proof. Actual selected vector is the
provable provider; existing map/set positional hints are absent, and are
explicit negative assignments, not paired-insert aliases/simulated hints.
No new package/header count, vendor or container source edits.

Actual int vector from empty end, 33 successive insertions with at least
two growth events, middle/front and actual transform+returned cursor,
41 final integer values checked (order/positions and full initial sequence),
owned string lvalue/rvalue/temporary and 3 real stored values. Deterministic
real typed std::bad_alloc from actual user-element copy before vector
publication validates unchanged owner bytes/size/capacity/live count and
the same adapter position on successful retry. This is a real throwing
copy control, not kernel OOM or fabricated allocator-failure claim.
Physical target mapping/release observer separates only already-proven
1MiB EH process-lifetime arena if present, otherwise all mappings released.
Actual map/set missing hint refusal and same-source Strict refusal; target42
ordinary Native internal link, typed and dependency identity. No full
JSON or general standard iterator conformance. Matching installed positive
only later and sole actual original main causal probe.

Isolated before CP52 exact immutable and both remote pushes; no compile
or target yet.

## Actual selected source gate

Final CP52 matching ordinary Native first direct 6/6, raw
/evidence/S40/receipts/selected-inserter-source. Compile 0.909922163 s,
110632 B ELF object/47 genuine dependency inputs/2722 B actual wrapper.
Internal link 0.279278746 s, 10 objects/2035 relocations/53360 B validated
image, 29 archive members decoded/7 selected. Target42 0.052353896 s:
41 final integer values, 3 owned strings, at least 2 actual growths,
one caught typed copy failure and two successful cursor retries.
Actual anonymous mappings13/unmaps13, all matched, no outstanding arena.
Actual map hint refusal rc1 0.622676043 s, set hint refusal rc1
0.647355064 s, both actual selected iterator position insert call diagnostic,
same-source Strict refusal rc1 1.498075079 s; no negative objects.
No general hinted insertion, kernel allocation-failure or Strict claim.
Matching installed positive only later, no direct repeats.

## Matching installed and original CX frontier

Actual matching CP53 installed 3/3, raw
/evidence/S40/receipts/selected-inserter-installed. Compile 1.467262456 s,
110632 B ELF object/47 actual inputs/2722 B installed wrapper. Internal
link 0.259700504 s, 10 objects/2035 relocations/53360 B validated image,
29 archive members decoded/7 selected. Target42 0.047283456 s, same 41
integer/3 string values, growths and one typed failure/two retries,
13 exact mappings/release pairs, zero outstanding. No negative replay.
Actual original CX main advanced JSON5084 to nlohmann/json.hpp:5334:22
undeclared std::u8string_view in actual filesystem path conversion,
3.946506682 s rc1, no object/link/target/fallback. Raw
/evidence/S40/receipts/cx-entry-selected-g1-cp53-inserter.
