# S40 actual shared selected unordered map/set owner

Actual original CX root Native Strict source crossed tuple and
refused nlohmann/json.hpp:182:2 <unordered_map>. Actual vendor
from_json at5302 clears and emplaces each parsed key/value pair.
Root production uses string->string hash maps for input digest/
guard and generator lookup, real reserve/find/emplace/duplicate
checking, and pointer-valued maps. Two distinct actual CXC
required TUs refused <unordered_set> at preprocess/preprocessor.h:8:2:
actual once_files_ unordered_set<FileIdentity,FileIdentityHash>
inserts/counts physical identities, dependency_headers() uses
unordered_set<string> seen.insert(path).second. SourceFiles also
maps real FileIdentity to SourceFile pointer. Existing private
BoundedHashOwner is a true compiler owner but has no erase/
iteration/copy or standard pair contract; it is not wrapped or
marketed as std container.

Existing actual SDK unordered_table.hpp has real separate chain
buckets/stable typed nodes, cached digest, global iteration list,
unlink and rehash. The selected map/set wrappers use that same
one underlying table algorithm, same node linking/unlink/
iteration/rehash ownership and actual linked allocator guard,
with broader existing branch preserved. Selected fixed half-load
power-of-two capacity, max 1048576 entries/2097152 buckets,
checks actual size/probe bounds; rehash allocates replacement
slots then relinks cached digest only, no hashing/equality or
relocation of values. Selected typed length_error for resource
cap (existing actual selected stdexcept provider), real
ctor/allocator exception no publication, staged copy and
nonthrowing hash/equality assignment, actual move preserves
element pointers. No separate fake shared lifetime: ordinary
raw cursor on actual node+owner, valid-use preconditions; no
stale iterator checking claim, rehash/erase/owner operations
invalidate as appropriate. Real stable value references across
rehash, keys const for map/set. Actual map/set exact allocator,
stateful hashing/equality and true pair or key storage. Exposed
empty/size/max_size, find/contains/count, const and mutable
where allowed forward iteration, reserve/rehash/bucket_count,
key/hash access, map emplace(key,value)/try_emplace(default or
one value)/[]/pair insert/range, set insert/emplace one key,
erase key/iterator/range, clear, copy/move/initializer. No
node-handle/extract, broad ranges, throwing at (real
out_of_range not yet selected), arbitrary policy, global
iterator lifetime proof or universal standard claim.
Selected finite hash<int32_t>/hash<uint32_t> reuse the real
already selected 64-bit scalar hash conversion with exact
widening, no alternate hash algorithm; actual string hash
unchanged. FileIdentity/FileIdentityHash declaration extracted
unchanged from original source_files.h into actual production
file_identity.h; original source includes it, preserving CRLF
and all source semantics. Full original SourceFile closure uses
unproved vector<unique_ptr<SourceFile>>, so exact type dependency
can now be directly consumed rather than a fixture imitation.
No extra compiler build; next joint source candidate only.

Official C++ draft [unord.req] https://eel.is/c++draft/unord.req
describes real hash/equality ownership and iterator/reference
invalidations. Finite selected actual ordinary scope only.

Actual combined gate uses stateful hash and equal forcing eight
digest groups over64 distinct keys, actual224 initial collision
comparisons and64 hash calls; real reserve/rehash with zero extra
hash/equality calls, stable pointers, ordered-independent
iteration/erase including range, typed over-limit refusal,
actual move and key identities. Actual FileIdentity hash collision
distinct keys, pragma-once insert/count and pointer-valued map
pattern, string seen dedup and string digest/guard map semantics,
staged mapped-value constructor/copy throw preserves previous
destination and source, nine actual class constructions/destructions.
Target itself emits measured hash/equality work using real selected
Native output. Physical expected 108 exact owned allocations/
releases (actual nodes, buckets, key/value strings, and one
length_error message storage), one known 1MiB process-lifetime
EH arena allowed remain. Five semantic negatives foreign allocator,
const map key, const set key, absent extract/at; same-source
Strict dynamic owner must reject without object. Direct overlay
actual changed headers only and explicit existing immutable
neighbor headers from pinned current selected functional, actual
production FileIdentity source included. Actual installed test
later positive-only, no source header overlay. Full CX/CXC
self-bootstrap remains blocked.

## Actual combined direct gate

First real combined map/set passed 9/9 in 16.655981185 s outer
on installed-g1-enum-traits-tuple-view-arena-runtime-canonical
with exact owned changed source headers and pinned neighboring
selected functional headers. Actual production FileIdentity
definition from shared source header consumed directly, not
simulated. Ordinary compile 2.773331545 s, 287464-byte object,
56 physical input identities/179672 input bytes/444 probe attempts,
61 template instances/414 typed direct calls,1021 declarations,
2442 expressions/1889 conversions. Internal link 772.106092 ms,
accepted validated inputs/image,17 objects,ten archives/22 members
decoded/14 selected, exact selected memory one decoded/selected,
stdexcept one decoded/selected;3316 input relocations checked/
3280 final,94368-byte executable,18 runtime requests/11 hits/
seven built,two EH/one RTTI. Actual target42 in119.762530 ms.
Genuine target stdout from selected output:
UNORDERED_WORK hash=154 equal=685 collisions=224 rehash_no_hash=2 constructed=9 destroyed=9.
Actual ascending 64 insert controlled collisions224, two real
reserve/rehash operations no extra hash/equality, actual stable
value pointer, iterator/erase and custom state, FileIdentity
equal digest/different physical identities, exact pragma-once/
dependency dedup and pointer map patterns, actual string keys/
values, typed length-error rollback and failed raw/node/copy
construction preserving old collection, nine live element
constructions/destructions total and no remaining live elements.
Physical109 mappings,108 exact owner releases by extent/address
(including actual typed length_error message storage), sole known
1048576-byte process-lifetime EH arena remained. Five separate
negative sources rc1/no object: foreign allocator static assertion
at unordered_table.hpp:22:5; immutable map key4:57 and set key4:50
not modifiable lvalue; unavailable at4:51/extract4:44 no member.
Actual same-source Strict rc1,64 errors, accepted=false and
validatedObject=false. Raw /evidence/S40/receipts/unordered-source.
No compiler or provider rebuild, no fake shared iterator state or
general STL/Strict heap claim. Installed positive-only three actions:
actual selected compile/internal link/target, exact dependencies
and ownership receipts; direct negative controls retained.
Selected five real new combined memory headers; shared linked and
functional header updates, no added runtime archive.

## Actual selected installed gate

CP18 matching installed-g1-cp18-unordered-optional-concepts-runtime
passed3/3 first positive-only installed in4.264630230 s outer,
no header overlay. Ordinary compile3.094012141 s, object287464
bytes,56 actual input identities/176311 input bytes/459 probe
attempts,61 template instances/414 direct calls. Internal link
870.711709 ms accepted validated inputs/image,17 objects,ten
archives/22 decoded/14 selected, selected memory and stdexcept
both one decoded/selected,3316 input relocations checked/3280
final,94368-byte image,18 runtime requests/11 hits/seven built,
two EH/one RTTI. Actual target42 in130.457019 ms, native emitted
same hash154/equal685/collision224/two cached rehash without hash
or equality/nine constructed and destroyed. Physical109 mapping
events/108 exact owner releases, only verified process-lifetime
EH arena remains. Exact original FileIdentity header and installed
unordered map/set and functional selected header identities proven.
Direct negatives retained, not repeated. Raw
/evidence/S40/receipts/unordered-installed. Original CX main
crossed actual unordered_map to <valarray> nlohmann/json.hpp184:2.
Full S40 remains blocked.
