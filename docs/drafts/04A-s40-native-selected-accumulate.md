# S40 selected ordered accumulation

Actual CP21 CX root reached missing <numeric> at vendor
nlohmann/json.hpp:6460:2 after cassert. Existing owned
numeric.hpp already implements the two genuine ordered
accumulate overloads. Extract unchanged bodies to the one
shared native_accumulate.hpp, included by existing full
numeric.hpp and the finite selected numeric wrapper. No
other numeric APIs, reduce, scans, parallel/reassociation,
or Hosted fallback advertised by this selected header.

C++ draft [accumulate] https://eel.is/c++draft/accumulate:
initial value determines accumulator and result type; update
from moved accumulator and one dereferenced input per element
in iteration order; input range untouched by callback.
Copy/assignment and iterator validity remain caller
requirements, not a blanket lifetime proof.

Actual vendor uses two string folds at 4589 (reverse token
order) and 14574 (forward JSON-pointer order), then size_t
callback at 16862 (array index increments) and 17012 (object
entry fold). CX runner.cpp:519 uses double initial timing
sum. Direct Native fixture exercises existing selected string
vector and map, actual custom reverse cursor on valid range
(not a claim std::vector::rbegin/reverse_iterator has been
implemented), forward owning string fold, size_t captured
index/entry counts, exact non-associative order, empty same
init, initial double vs int, rvalue accumulator callback,
throw at third position and no later callback/input change.
Real emitted work markers, physical provenance, internal
link and allocator matching with separate EH arena.
Negative reduce and dynamic iterator Strict remain failclosed;
no complete JSON/BSON or Strict dynamic ownership claim.
Actual direct gate pending.

Actual direct 5/5 first pass 7.453719969 s, raw
accumulate-source. Native ordinary compile 2.587267937 s,
internal link .931041621 s, target42 .075730642 s:
74704-byte ELF object, 58 actual input identities;
17 linked objects, 1790 relocations, 57504-byte executable,
memory and output archives each selected1, actual EH2.
Actual emitted work exactly fold:1234 calls:4 reverse:/leaf/root
index:4 fields:2 stop:3 (plus verified forward2/reverse2,
empty no added call, input unchanged, initial type distinctions,
rvalue callback and caught throw). Physical 10 mappings,
9 matched owned releases, only exact 1048576-byte EH arena
remains. Unsupported reduce rc1 .928039962 s, actual
unsupported_reduce.cpp:2:33 undeclared name, no object.
Strict rc1 2.417274455 s, first actual CXN0001
type_traits_core.hpp:9:19 unsupported template parameter;
no object or dynamic iterator proof. Strict error count
51, accepted=false, validatedObject=false.
No compiler subprocess/no external networking, no fake
complete numeric or JSON. Exact +2 selected header closure
only; follow-up installed positive compile/link/target.

Matching CP22 actual installed positive 3/3 PASS
3.064611207 s, raw accumulate-installed; compile
2.117904255 s, internal link .745948099 s, target42
.029331003 s. Same real 74704-byte ELF object /58 input
identities including exact installed numeric/owned header,
17 linked objects/1790 relocations/57504-byte executable,
actual output/memory1 and EH2. Actual identical emitted
checks and physical 10 mappings/9 exact releases + the
separate 1 MiB EH arena. No direct semantic/Strict repeat.
Canonical original CX root then crossed numeric to
nlohmann/json.hpp:6467:6 <istream> (vendor JSON_NO_IO
guard), actual compile 2.322051096 s, no object/link;
raw cx-entry-selected-g1-cp22-target-output-numeric.
The actual program uses streams elsewhere; no broad stream
implementation or removal implied by this header gate.
