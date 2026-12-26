# Actual CFG ready rank min-heap prerequisite

S40 only, actual original cfg_cleanup.cpp required <queue>.
Its real use is not FIFO: restore_definition_order stores
minimum original block rank with priority_queue<uint32_t,
vector<uint32_t>, greater<uint32_t>>, using push/top/pop/
empty. A FIFO or linear front erase changes order or
complexity. The actual production source now uses its
own genuine CfgReadyQueue in support/cfg_ready_queue.h,
an owned vector-backed binary min-heap for exactly u32
ranks. No fake standard queue facade, no unknown comparator
or generic adaptor. Push performs actual vector
allocation/typed failure before any sift mutation; the
sift then only compares and moves trivial scalar values.
Parent uses guarded (index-1)/2; child uses index<size/2
before 2*index+1, and right-child check is within size.
Push/pop O(log n), top O(1), deterministic original
minimum-rank order (including duplicates). No linear
erase, sort, hidden alternative queue.

Optional compile-time observation counts each actual
push/pop, comparison and sift write, peak live size;
counter saturation is explicit, production Observe=false
does not increment these counters. This counts actual
heap work, not underlying vector reallocations or all
machine instructions. Target fixture combines duplicate/
zero/max ranks, 1024 uniquely permuted ranks, exact sorted
order and conservative logarithmic operation bounds,
then actual default production type on a real fixed
definition-order DAG with newly ready smaller ranks.
It emits actual counters through selected Native FILE
output for external receipt. Actual generalized u32
vector/typed exception provider dependency must first
pass; only then real compiler/link/target and precise
Strict negative. The actual separate CFG reverse
reachability FIFO in lowir_control_dependence.cpp is not
this dependency and is not claimed. No full CXC selfhost.

The first direct observer attempt exposed a real test
environment mismatch before compilation of the heap
body: later stdexcept ABI-split source had replaced the
header reached through a mutable symlink in the prior
generalized-vector overlay, while that earlier provider
object and installed SDK remained unchanged. Actual
compiler rc1 missing native_stdexcept_abi.hpp, outer
1.028892122 s, raw initial evidence retained. The
corrected direct fixture creates a fresh isolated overlay
from the exact CP15 immutable archived source snapshot
matching the previously verified vector/stdexcept
provider, without updating any product source or mixing
ABI variants. It repeats only the previously blocked
heap gate, not the prior actual generalized vector.

Corrected coherent direct gate passed 4/4, outer
4.155053037 s, inner 4.077521297 s, actual same prior
selected limits-array-counter runtime and matching CP15
source snapshot/provider. Ordinary compile1.225075166 s,
45,248-byte object, 14 template instances, 271 direct
calls, 5,703 walked nodes, 36 input identities,
131,500 bytes and 227 probes. Native internal link
.721749947 s, 17 validated objects, 9 archives,
13 of 21 decoded members, 1,632 relocations, actual
53,408-byte image with memory/output members 1/1 each.
Actual target42 in .039620159 s, all eight check groups;
1,031 pushes, 1,031 pops, 17,546 actual heap comparisons,
10,238 sift writes, peak 1,024 ranks, no saturation.
The production default noninstrumented instance
emitted all eight DAG blocks with seven dependency
edges in exact minimum-ready-rank order; counters
remained zero in that default instance. Ten actual
owner allocation maps and ten matching unmaps,
no outstanding mapping. Same-source Strict refused
rc1 in 1.988463515 s, 64 diagnostics, no object.
All four actual product operations separately audited,
one executable each, no alternate tool or connection.
The original fixture ABI-mismatch failure remains
retained; no prior vector/provider rerun. Production
cfg_cleanup actual full original-source frontier
retry awaits the coherent combined selected SDK.
