# S40 genuine selected ordered node-owned map prerequisite

Actual original root CX Native Strict compile crossed forward_list
and refused <map> in owned vendor nlohmann/json.hpp:175:2. This is
not just a declaration: ObjectType=std::map (line3527) and
object_t (20350) uses StringType, incomplete recursive basic_json,
transparent less<> and allocator<pair<const StringType,basic_json>>.
Actual object paths use real emplace(key,nullptr) and iterator/bool
(22173), ordered and reverse iteration, stable key/value references,
find/contains/count, size/empty/max_size/clear, erase and range insert.
CX production directly uses std::map<string,string> environment/CPS
metadata and std::map<string,Json> catalog. Existing SDK owns
flat_map with vector split storage and proxy references; that is not
a node-owned map, and no alias is used.

The selected actual map owns one AVL tree of real typed nodes with
const-key pair value, parent/left/right links and true stored subtree
heights. An inline sentinel holds actual root; mutable/const
bidirectional iterator points to actual node/sentinel. Rotations
only relink nodes, erase two-child case transplants actual successor
instead of replacing immutable keys. Actual find/insertion/erase
walk bounded 128-link checks: representable node capacity and
balanced AVL height are far below that; iterative clear releases
each actual node without recursion or auxiliary allocation. Actual
typed node uses shared verified linked allocator guard and actual
selected allocation runtime, never an external allocator or fake
pointer. Exact selected std::allocator<value_type>, complete
supported allocation alignment and nonthrowing node destruction,
no general allocator policy. Constructor/copy uses staged owner;
raw storage guard handles throwing element construction; no link
publication before full lifetime. Move transfers node addresses.
Comparator assignment nonthrowing for selected copy/move assignment.
Find/contains/count, emplace two actual values, pair insert/range,
initializer_list, [] default mapped construction on missing key,
ordered begin/end, erase key/iterator/range, clear, size, max_size,
key_comp/get_allocator. No generalized piecewise/heterogeneous
insertion overload claims, node handles, merge, at/throwing
out_of_range, standard full comparison or arbitrary allocator.
Incomplete recursively typed map aliases are tested as actual
semantic instantiation, not a promise. Mixed char/string comparisons
use two exact existing compare overloads (no temporary key). The
existing genuine string owner is unchanged otherwise, and the
shared linked allocation helper retains existing forward_list branch.

Official C++ draft [associative.reqmts] https://eel.is/c++draft/associative.reqmts
and [map.overview] https://eel.is/c++draft/map.overview require
ordered unique keys, stable references, actual value representation
and logarithmic lookup. This is a deliberately finite selected
ordinary profile, not universal STL or Strict dynamic ownership.

Actual fixture inserts 64 ascending keys and checks comparison
bound <=16 on 162 actual measured selected actions; all values
and ordered/reverse iteration, duplicate insertion, node address
stability after rotations and actual two-child erase, independent
copy/address-preserving move, range erase and initializer/range
insert, actual char string keys with nonallocating mixed comparator,
actual recursive mapped declaration and use, typed throwing
construction/copy rollback preserves previous destination and
recovery, nine real class constructions/destructions with zero live.
Target itself emits measured action totals and peak through actual
selected Native output; no estimates. 112 node allocations plus
five owned key strings expected matched by actual physical address
and extent, with only the verified process-lifetime 1MiB EH arena
remaining. Distinct invalid allocator, const key mutation,
unsupported extract and at, and same-source Strict dynamic owner
refused before new object. Direct gate uses current genuine selected
runtime/memory archive with bounded overlay of only new/changed
headers; no producer build or host fallback. Actual results pending.
Full JSON and S40 full Native Strict self-bootstrap are not claimed.

## Actual direct gate

First actual direct run passed 8/8 in 9.924004766 s outer on
installed-g1-closure-runtime, genuine selected memory archive and
only four owned project headers overlaid. Ordinary compile
1.838543461 s to 193464-byte object, 46 physical input identities,
132561 observed input bytes, 299 candidate probes, 60 template
instances, 428 typed direct calls, 814 declarations, 2572
expressions, 1946 conversions. Actual internal link 827.733202 ms
accepted inputs/image: 16 objects, ten archives/22 decoded and
13 selected, exact memory one decoded/selected, 2293 input relocs
checked and 2270 output relocs, 73888-byte executable. 18 runtime
requests/11 hits/seven built, two EH/one RTTI. Actual target42 in
118.211525 ms, stdout from actual Native output:
MAP_WORK actions=162 comparisons=1455 peak=14 constructed=9 destroyed=9.
This is the measured comparison work on the 162 controlled
ascending/lookup/duplicate/erase actions, not an estimated
complexity claim. Actual ordered/reverse iteration, stable
const-key node address under rotations and deletion, actual
initializer/range insertion, recursive mapped type with true
selected string keys, copy/move and staged typed rollback passed.
Physical trace matched 117 releases with exact mapping addresses
and extents, 118 actual maps total: sole remaining mapping precisely
1048576-byte known process-lifetime EH arena, no owned map/key leak.
Actual invalid allocator static assertion in native_map.hpp:101:5;
const_key.cpp:3:47 assignment not modifiable lvalue; unavailable
extract 3:34 and at 3:41 no member. All returned 1/no object.
Same-source Strict returned 1 in 2.558132642 s/64 actual errors,
accepted=false/validatedObject=false. Actual trace only selected
CXC and produced target, no network/external compiler. Raw
/evidence/S40/receipts/map-source. No producer build, no claim
full JSON/standard map/Strict heap or full Native self-bootstrap.
Actual selected installed package must contain two new real map
headers under combined memory, existing shared linked header and
actual mixed string comparison update; then repeat only installed
gate and original real main diagnostic frontier.

The installed follow-up re-executes only actual compile/link/target with
selected dependency identity and ownership trace. The already executed
direct invalid-source and Strict controls remain authoritative; no
unnecessary repeated negatives and no source overlay in installed mode.

## Actual selected installed gate

Current matching installed-g1-span-map-math-runtime passed actual
positive-only 3/3 first in 3.141447820 s outer; no project overlay.
Actual compile 1.957233209 s, object 193464 bytes, 46 selected
input identities, 132561 actual input bytes, 273 attempts, 60
template instances/428 direct calls. Actual installed map/shared
linked/char-string headers proven by dependency receipts. Actual
selected memory archive one decoded and selected; internal link
884.648555 ms, accepted inputs/image, 16 objects, ten archives/22
decoded/13 selected, 2293 input relocations checked/2270 final,
73888-byte executable, 18 runtime requests/11 hits/seven built,
two EH/one RTTI. Actual target42 145.956535 ms emitted
162 actions, 1455 comparisons, peak14 and nine constructions/
nine destructions; 117 exact physical owner releases across 118
maps, one verified process-lifetime 1MiB EH arena. Same direct
negative controls retained without repeat. Raw
/evidence/S40/receipts/map-installed. After selected gate the
actual original CX main crossed <map> and next refused <tuple>
nlohmann/json.hpp:180:2, one real source compile only. Full S40
still blocked, no broader scope claim.
