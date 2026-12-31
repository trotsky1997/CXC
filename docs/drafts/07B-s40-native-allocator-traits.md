# Actual selected raw allocator and allocator_traits prerequisite

S40 only; dependent on the real selected ordinary typed
allocation provider gate. No fake generic std or Strict heap.

The current vendor JSON uses allocator_traits pointer and
const-pointer aliases while defining the model, and later
allocates one complete object, constructs it through a
forwarded argument pack and destroys/deallocates only live
objects. The exception-safe create helper separately owns its
raw allocation with a unique_ptr custom deallocate-only
guard pending construction; that guard is another real
dependency, not simulated here.

The selected native_allocator.hpp implements one actual raw
allocator<T> for cv-unqualified nonvoid non-reference elements:
incomplete types can instantiate pointer/const-pointer,
value_type and rebind aliases without layout; allocate requires
complete actual element with at most 16-byte alignment.
Check count against SIZE_MAX/sizeof(T) before multiplication and
throw the real std::bad_array_new_length on excess. Representable
but impossible byte extents and OS allocation failure go
through the real selected strong scalar operator new provider
and its typed std::bad_alloc; no trap-disguised allocation
failure, no impossible physical allocation attempt in the
negative fixture. Deallocation uses the same actual provider.
Only the scoped raw allocator_traits specialization is
implemented, with actual forwarding construct by the shared
proven unique placement_address overload and actual
destruction. Caller retains allocation ownership until
successful construction; no destruction of a failed object.
Placement and aliasing are ordinary C++ caller obligations,
not a pointer safety proof. No arbitrary allocator/fancy
pointer, generic over-alignment, new-handler or shared owner.

The existing finite char string and vector public allocator
types now use this same genuine raw allocator implementation,
not their previous independent trap-based allocator methods.
The internal checked/fallible owners, supported string/vector
element scopes, storage placement and allocation rollback
remain unchanged. There is no generic vector widening.

The actual fixture requires incomplete aliases and rebind,
real 16-aligned raw two-object construction/destruction,
exact forward arguments and typed constructor failure
(no destructor of failed object; actual deallocation), typed
invalid count failure and distinct real provider bad_alloc,
selected string/vector public allocator use and scalar
construction/destruction, and complete use of previously
incomplete element alias. Actual over-aligned allocation must
refuse at compile, same source Strict must refuse unsupported
heap/exception effects. Actual selected source/dependency
proof, object/link/target42 and allocation trace required.
Affected existing char string and vector tests only where
the public allocator source changed, coordinated one actual
SDK candidate after the real provider gate. No product
self-bootstrap, no full standard <memory> claim.

The existing allocator-provider direct actual gate passed
and retained its genuine object. The distinct allocator
gate uses that object as an explicit real input (no repeat
provider compile) and the exact selected existing runtime.
The only four explicit project-owned header paths are the
new allocator, changed actual native_char_string/native_vector,
and the provider's actual native_exception_base. A fresh
Linux-internal directory links only those four written
paths, with real physical dependency identities checked
against the task source; all other consumed headers remain
the actual installed selected SDK. This is a direct source
gate, not an assertion that memory packaging already exists.
The affected public string char allocation and vector
std::string raw allocation shapes from the older fixtures
are included in the narrow new fixture, with actual
std::string construction/destruction and allocator size_t
use. The previous broad vector/string behavior and argv
acceptance remain retained and are not repeated.

## Actual direct gate

Initial actual ordinary compile, internal link and target42
all succeeded (outer 5.471832480 s). The initial observer
then reported one remaining anonymous 1,048,576-byte mapping.
The exact trace and original runtime source establish its
provenance: actual map71/unmap71 for two 16-byte objects
plus the real 39-byte host allocation overhead; map55 for
one raw Item; first actual intentional constructor throw
then map1048576 followed by owner unmap55. In actual
dev/src/native/link/runtime_support.cpp the selected
linker-generated __cppgm_allocate refill maps kChunkBytes
(1,048,576); __cxa_allocate_exception calls that allocator,
and free returns small/medium blocks to the runtime freelist.
Only large standalone blocks explicitly munmap. Actual
linked proof has one generated support object, two EH members;
actual witness ELF references __cxa_allocate_exception,
__cxa_end_catch and the selected strong operator-new ABI.
The observer now requires this exact trace sequence and
source/link/physical identity, all other addresses and
extents paired, and exactly one remaining process-lifetime
EH arena. It records 16 actual maps, 15 actual unmaps;
15 owner maps/15 owner releases, one runtime arena map
of 1 MiB with zero explicit unmaps (not a fabricated free).
No general heap leak or simultaneous process-lifetime
reclamation is inferred beyond this exact observed run.

The actual retained source object 80,000 bytes, 36 template
instances, 291 direct calls and 5,056 walked nodes; 23 actual
input identities, 112,738 bytes and 149 probes. Selected
runtime and exact retained provider object 10,688 bytes
were linked, 9 objects, 7 archives, 5 of 19 decoded members,
979 relocations, 28,672-byte image. The real target passed
14 runtime groups and returned 42. All affected public
allocator shapes, actual typed extent and count failures,
construction rollback and real destruction succeeded;
prior broad string/vector gates were not repeated.

After corrected observer replay of the three prior actual
actions, both remaining negatives passed (outer 7.327773945 s,
inner 7.126908385 s). Real alignment control exited 1 after
1.484563835 s, one complete semantic static assertion at
actual native_allocator.hpp:23:5, written range 5–17; no
object. Same-source Strict refused in 4.934588207 s,
64 complete diagnostics, no object. Initial per-action
timings were not published and remain null; neither the
three retained actions nor provider compilation was repeated.
All five actual product actions have a single observed
executable and no alternate compiler or connection. This
direct source+selected-runtime proof does not claim already
installed full memory header or Native Strict self-bootstrap.

### Installed material acceptance (affected narrow source)

After the actual selected memory assembly is available, the
installed mode executes the same fourteen genuine allocator
check groups under the actual public memory wrapper. It
requires the physical installed allocator/unique declaration
and changed char-string/vector headers, exact selected
exception/placement dependency, no project header overlay or
retained explicit provider object, and actual internal link
selection of the single memory archive member. The only
non-SDK included file is the existing fixture body, so direct
source results remain unchanged. It runs only actual ordinary
compile, link and target, measuring the same real owner and
process-lifetime arena behavior. The direct over-align and
Strict refusals remain genuine prior evidence (not repeated
or relabeled installed observations); old broad string/vector
and argv acceptance likewise remains retained.

Actual installed acceptance passed first 3/3: outer
5.591469197 s, inner 5.449345003 s. The real combined
installed-wait-process-memory-runtime public memory,
allocator, unique declaration, string/vector and shared
exception headers were all physically consumed with no
project SDK header overlay; the only additional project
include was the exact unchanged main fixture body. Actual
ordinary compile 3.372672233 s, 80,000-byte object, 36
template instances, 291 direct calls, 5,322 walked nodes,
26 input identities, 119,873 bytes and 212 probes. Actual
internal link 1.700263437 s verifies 9 objects, 9 archives,
6 of 21 decoded members selected, 979 relocations; selected
memory archive exactly 1/1 with no explicit retained
provider object, actual 28,672-byte executable.
Target42 0.151894801 s, all 14 check groups and 15 owner
mappings/releases. Actual total anonymous 16 maps/15
unmaps with the exact separately proven 1 MiB process
lifetime EH arena (one map, zero explicit unmaps).
All three actual actions have a single observed executable;
no alternate compiler/external connection. No direct
negative, provider compilation, or prior broad string/vector
test repeated. The actual affected public char/string/size_t
allocator paths are proved through installed material only,
not complete standard memory, arbitrary ownership or Strict.
