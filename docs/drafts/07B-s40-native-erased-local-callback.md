# S40 finite local erased callable prerequisite

The actual prior owned callable and aligned inline placement tests
proved ordinary Native move-only ownership, real typed direct
invocation, alignment, genuine construction, explicit destruction
and destructive slot transfer. The existing vendor parser callback
requires std::function<bool(int,parse_event_t,BasicJsonType&)>.
This step is a finite concrete signature prerequisite, with actual
runtime type erasure and genuine destructive ownership, not full
std::function (copyable general signature/allocator/heap support)
or actual vendor object model.

The shared inline_object_slot.hpp now factors its already-proved
bounded physical byte storage, actual placement construction and
destruction into one internal helper used both by the typed slot
and new erased_local_callback.hpp. No second placement algorithm or
raw lifetime emulation. The typed slot interface and all actual
preconditions remain unchanged; this intentional shared header
change requires the affected existing slot gate once.

The new erased local callback owns one explicit movable concrete
target with payload <=64 and alignment <=16, nonthrowing
construction/move/destruction, direct exact bool(int,int,Context&)
applicability and nonthrowing invocation. It retains the actual
pointer returned by the same genuine placement helper and exact
three typed function thunks (invoke, transfer, destroy). The
ordinary caller supplies a concrete target locally; no external
lookup or arbitrary execution is involved. Move construction of the
erased owner clears the source metadata, constructs the destination
via the actual typed move, destroys the source lifetime, and
publishes the exact new pointer. Reset likewise clears before actual
destruction; it is idempotent. Empty invocation preserves the caller
result and context, distinct from a real callback returning false.
Occupied replacement refuses without moving the new supplied target;
copy/assignment are deleted. There is no heap allocation, general
signature, dynamic arbitrary type admission or claim of proven
generic Strict effects.

Actual focused fixture uses two different concrete move-only local
target types through the same erased owner type; actual dynamic
dispatch mutates the real common Context and retains separate
counters/results. It checks empty and occupied states, rejected
replacement conservation, transfer empties source and destroys
prior lifetime; reusing source with a different concrete target,
false result versus empty refusal, explicit reset and automatic
scope destruction, moving empty owner, and exact 64-byte/16-aligned
payload. Two compile-time assertions and fourteen runtime case
groups validate three real local moves, five total target-object
destructions (including moved-from originals), two actual unique
logical resource releases and three local calls; the boundary
callback independently verifies stored actual data. Separate actual
oversize, non-bool result, potentially throwing call and deleted copy
controls fail without objects. The identical positive under Strict
must reject unsupported erased pointer/lifetime effects. The actual
ordinary Native compiler/dependency/typed facts and internal linker
must produce a physical executable returning 42. Only current
selected installed header SDK and task-owned source prerequisites,
no host fallback or new standard-facing installed material.
Previous actual slot receipt is separately retained. S40 full
dual Native Strict remains blocked.

## Actual focused result

The first eight-action gate passed (2.758699794 s outer /
2.683610961 s inner). Real ordinary Native compile (0.426881008 s)
emitted 22,216 object bytes and actual typed facts: ten instantiated
entities, 1,122 walk nodes, 1,439 type requests/133 rows, 332 entity
requests/157 rows, 140 declarations, 387 expressions, 306
conversions, 28 direct calls and seven dependencies; typed facts
contain the actual defined call_target, move_target and destroy_target
thunks. Physical source/header evidence observed 19,997 input
bytes, eight identities and ten probes. Real internal link
(0.234610860 s) validated three objects, one SDK archive (two
decoded/zero selected members), 57 sections, 138 symbols and 248
relocations, producing a 12,288-byte executable. Actual target
returned 42 (0.024926408 s), validating two compile-time assertions
and fourteen runtime groups, three actual local moves, five total
destructions, two owned releases and three typed local calls,
empty-state conservation, separate target dispatch, exact 64-byte/
16-aligned boundary and real value 42.

The identical positive source Strict compile exited 1
(0.695250301 s) with 64 complete CXN0001 diagnostics, zero omitted
and no object. Four other actual controls each exited 1 with
one complete semantic diagnostic/no object: oversize
0.280604435 s at shared inline slot header 27:5–17
(static assertion), non-bool result 0.294631974 s at erased
header 80:9–21 (static assertion), potentially throwing call
0.255787208 s at erased header 83:9–21 (static assertion), and
copy 0.242008865 s at own fixture 6:43–48 (deleted function).
Each of eight actual actions observed exactly one execve, no
alternate compiler/linker or connect. No completed action was
repeated. This is actual finite ordinary type erasure with
bounded payload and exact ownership transfer, not generic
std::function, heap, arbitrary signature, or Strict bootstrap proof.
