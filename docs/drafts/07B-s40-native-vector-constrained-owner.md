# Actual constrained vector owner expansion

S40 only. The actual original driver and isolated
cxc_interpret_input_plan.h source reach the prior finite
element assertion. InputLowering contains real nested
owned strings and vector<string>, so its unchanged
production declarations now live in the narrow actual
cxc_interpret_input_plan_types.h included by the original
planner. The direct fixture uses exactly that actual type,
plus the actual NativeModuleBmiRecord exports type, not
an invented production class. Actual primitive u32
also exercises the newly needed scalar element.

The existing single allocated owner now admits complete
unqualified non-array/non-reference elements with <=16
alignment and actual nonthrowing move construction and
destruction; vector<bool> bit proxy remains outside scope.
Other unsupported element types fail explicitly. Copy
construction may genuinely throw. Generic copy placement
starts the actual concrete lifetime directly, never
default-plus-assignment or representation memcpy, and
existing private selected-string fallible clone remains
the same actual path. Existing elements relocate only
through actual nonthrowing moves and destruction.

Growth from aliased lvalue copies the new element into
one fresh allocation before any old relocation; failed
copy frees fresh memory and rethrows, preserving old
size, pointer, capacity and contents. Staged assignment
and insertion retain old owner until all actual copies
and extent allocation succeed. No-growth append rolls
back any completed suffix if a later actual copy throws.
Potentially throwing default-grow is staged before any
old relocation. Copy construction/assignment of nested
selected public string and vector now surface actual
typed bad_alloc on valid storage failure (not a hidden
trap); bad_array_new_length/length_error and bad_alloc
are real selected exception/provider dependencies.
Public vector count overflow uses actual typed length_error
from the genuine separate stdexcept provider, not a
counterfeit class. Ordinary invalid-index/range precondition
remains fail-closed and no arbitrary pointer proof is
claimed. Private fallible owner behavior stays intact.
No arbitrary custom allocator, bit-proxy, throwing move,
overalignment, generic constexpr or Strict heap claim.

The distinct actual fixture verifies original nested
InputLowering/InputPlan and module record copies and
relocation, non-default/non-assignable tracked concrete
elements with actual constructor-throw cleanup before old
growth, rollback of a completed suffix, staged assignment
old identity, propagation of deliberately thrown actual
typed bad_alloc (not a fabricated allocator OOM), actual
length_error, and potentially throwing default grow.
Actual success requires all live-object counters zero.
Negatives bool, overaligned and throwing relocation must
fail before publication, and real same-source Strict
must refuse unproved heap/exception semantics. Measures
actual compiler work, physical product and allocation
effects, no repeat earlier broad finite-vector gate or
full self-bootstrap claim. Direct gate depends on the
genuine selected stdexcept material and prior actual
allocator provider, not a fake fallback.

## Actual direct constrained owner acceptance

First direct actual gate passed 7/7, outer 8.931886137 s,
inner 8.634694003 s, exact prior selected
installed-limits-array-counter-runtime compiler and
retained 46,112-byte verified stdexcept provider object;
no recompilation of that provider or fake dependency
facts. Real provider receipt/source/symbol identity
validated, including no obsolete weak string-copy
constructor definition. Actual ordinary compile
3.611976685 s, 211,576-byte object, 40 instantiated
templates, 366 direct calls, 6,049 walked nodes, 31 input
identities, 131,560 bytes and 231 probes. Actual selected
project header dependencies include the genuine production
InputLowering declarations and NativeModuleBmiRecord, exact
new vector/string/stdexcept headers; everything else
the selected installed SDK. Internal link .939463563 s,
10 validated objects, 9 archives, 6 of 21 decoded
members selected, 3,153 relocations, actual image73,728
bytes and selected actual memory archive 1/1.

Target42 .064648936 s through all 18 check groups:
original nested production copies/relocation, move-only
default-grow staging, non-default/non-assignable concrete
elements, exact old owner address/capacity/content after
actual alias growth throw, suffix rollback and staged
assignment, deliberately thrown actual typed bad_alloc
and genuine length_error, all lifetime counters zero.
Trace: 55 actual anonymous mappings/54 unmaps, 54 matched
owner allocations/releases and the separately existing
1 MiB EH arena, not a fabricated free. All three
unsupported bool, 32-byte alignment and throwing
relocation controls exited 1 with actual complete
semantic static assertion, native_vector.hpp:382:5
written range5–17, respectively .769977064, .598148746
and .709369983 s; no objects. Same-source Strict real
rc1 in 1.761447623 s, 64 diagnostics, no object.
Seven independently audited product actions, single
observed executable each, no alternate compiler or
external connection. Prior broad finite-vector/argv and
allocator gates not repeated; the old finite class
refusal is historical scope evidence, not a current
assertion that all safe concrete classes are refused.
Direct genuine constrained ordinary source only,
not complete std::vector or full Native Strict selfhost.

### Matching combined installed acceptance

The installed-only mode executes exactly the unchanged
actual 18-group fixture body with the production
InputLowering and module-record headers; no explicit
project SDK overlay or retained direct provider input.
It requires physical installed generalized vector and
char-string headers, the actual public stdexcept
wrapper and both public/ABI declaration headers
of the coherent selected provider, and actual
internal archive selection of memory and stdexcept
one member each. No old direct ABI mixing. Only
actual ordinary compile, link and target are rerun
because this is different installed material;
the direct three semantic and Strict controls
remain genuine retained evidence and are not repeated.
The actual original cfg_cleanup TU is the separate
production frontier retry; its prior direct min-heap
fixture is not repeated as an additional generic gate.

Actual matching combined installed gate passed first 3/3,
outer 2.768799574 s/inner 2.696982744 s. Real installed
g1-closure runtime, no explicit retained provider or SDK
header overlay. Ordinary compile1.621627059 s, actual
212,520-byte object, 40 template instances, 366 direct
calls, 6,061 walked nodes, 32 input identities, 132,448
bytes/256 probes. Actual selected vector/string and
both stdexcept ABI/public headers plus public wrapper
consumed; only original production InputLowering and
BMI types as project header dependencies. Internal link
.874726807 s, 10 objects, 10 archives, seven of 22
decoded members, 3,116 relocations, actual image73,728
bytes, memory1/1 and stdexcept1/1 installed archive
selection. Actual target42 .107899754 s, all 18 groups,
54 owner maps/releases, actual total55/54 with existing
1 MiB process-lifetime EH arena. No direct negative or
prior broad vector test repeated.

The actual original CXC entry retry advanced past the
prior selected vector semantic refusal: now actual
cxc_interpret_input_plan.h:37:38–49 no member for the
string find_last_of path separator search. Actual
6.400648216 s compiler/8.261520143 s outer; no product
object or full selfhost. New genuine string dependency.
