# Native LP64 strong-count prerequisite

S40 only, before genuine concurrent shared-owner acceptance.
The actual vendor JSON output adapter shares a polymorphic
output_adapter_protocol among concrete make_shared adapters,
so a real strong reference count is required. Existing
cx/memory.hpp's broader hosted ownership implementation has
a runtime atomic count alongside weak/constexpr machinery;
the selected scoped prerequisite does not admit unproved
weak, arbitrary custom deleter or aliasing ownership.

The aligned 8-byte LP64 strong_count uses actual Native
__atomic_load_n relaxed observations, nonzero bounded
compare-exchange acquire retain, and acquire-release
fetch-sub on exactly one existing owner's release. A
successful release returns the previous count; previous one
alone designates the last owner. Invalid zero release is a
lifetime precondition violation; retaining zero or saturated
LONG_MAX refuses without mutation. There is no plain
integer concurrent counter or hidden external libatomic.

The direct real ordinary fixture exercises 1024 retains and
subsequent releases of one owner, exactly one final release,
saturation edge and both zero refusals, and measures actual
typed/dependency work, physical x86-64 LOCK cmpxchg and
LOCK xadd in the produced object with no undefined atomic
library symbols, internal link and real target42. Same
source Strict must reject unsupported atomic/lifetime
proof. This is a single-thread atomic machine/effect gate,
not a multi-thread shared-owner claim. Before publishing
selected std::shared_ptr, a genuine distinct-owner
multi-thread gate and actual typed one-allocation
derived-to-base ownership/destruction and exception rollback
are separately required.

Actual first atomic gate passed 4/4, outer 1.576466564 s,
inner 1.512254657 s, on installed-wait-process-memory-runtime.
Ordinary compiler 0.291613132 s, object3,184 bytes, actual
315 walked nodes/21 direct calls, two input identities,
3,443 bytes and one probe. Actual physical x86-64 states:
f0 4c 0f b1 07 lock cmpxchg %r8,(%rdi) and
f0 4c 0f c1 07 lock xadd %r8,(%rdi), the REX.W register
and memory operations at 64-bit width. No undefined
atomic library symbol. Internal linker 0.651897775 s
validated two objects, nine archives, zero of 21 decoded
members selected, 32 relocations; real executable4,096 bytes.
Target42 in 0.017479870 s, two static/ten runtime groups,
1,025 successful retains, 1,026 releases including original
owner and three refusals. Same source actual Strict exited
1 in 0.376098307 s with 41 diagnostics and no object.
Four actual observed product executions, no external tool
dependency or connection. No rerun, no concurrent strong
owner claim yet.
