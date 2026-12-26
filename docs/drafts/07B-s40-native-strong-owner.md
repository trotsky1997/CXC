# Selected strong-only make_shared prerequisite (not yet admitted)

Current actual vendor output_adapter_t is shared_ptr of an
abstract protocol, with make_shared of concrete string/vector/
stream output adapters. Returned and copied handles preserve
one real reference-counted allocated object; the protocol view
can require derived-to-base address adjustment. Its raw-owner,
weak/aliasing or arbitrary allocator forms are not required
by this current source path and are not implemented here.

Prepared private Native strong-only ownership header uses the
actual aligned atomic strong count, actual verified typed
allocator and one complete aligned block per concrete object.
The block retains the exact returned placement pointer and
the typed concrete disposal thunk, storing a separately
implicitly adjusted view in each compatible handle. Copy
retains with atomic count, move transfers and clears source,
reset/last uses actual acq_rel previous-one and only that
owner destroys the concrete object and then the block.
Construction throw before publication deallocates raw block
through its actual provider; it never runs the destructor
of an object whose lifetime did not complete. Abstract base
view, null, copy/move/reset, use_count and implicit compatible
pointer conversion are scoped; no raw pointer/custom owner,
array, weak or aliasing owner, enable_shared_from_this,
generic std or Strict heap claim. Public <memory> is not
yet expanded by this file.

Prepared actual ordinary fixture models the current vendor
string adapter with actual selected string owner and a second
polymorphic prefix to require a nonzero base view adjustment.
It verifies concrete/abstract pointer identities, virtual
counted output including embedded NUL, copy/move/count/reset,
last concrete destruction and constructor-throw rollback.
Separate actual array/raw ownership refusals and same-source
Strict negative required. This typed fixture alone will not
admit std::shared_ptr: actual separate concurrent distinct
handles using genuinely proved Native task thread launch/join
and real atomic code are additionally necessary. Do not
substitute a fake worker, process-local loop or non-atomic
counter if the thread closure remains blocked.

Prepared distinct concurrent fixture uses the actual existing
cxcrt_launch/cxcrt_join ABI, no simulated threads. Two live
workers own separate moved and copied handles, publish ready
via actual atomic release, and hold all four worker handles
until parent observes the five total owners. Parent releases
its owner before the barrier opens. Both workers perform
4096 actual copy/move/read/release groups on distinct handles,
without mutating the same handle or borrowed string, and
the final worker must destroy the concrete object exactly
once after parent release. Genuine join completion and
per-worker results, atomic destruction count and resource
release are required. The actual existing worker source
threads.cpp requires real TLS layout/startup and tls.cpp/
tls_storage.cpp closure; this fixture remains unexecuted
until that closure is genuinely proved, never a fake worker.

## Actual private single-thread typed source gate

First real six-action gate passed, outer 4.762068864 s,
inner 4.682304062 s. Ordinary compile 1.012082716 s,
57,352-byte object; 18 actual template instances, 296
direct calls, 3,551 walked nodes, 22 input identities,
80,232 bytes and 109 actual probes. Physical locked
64-bit cmpxchg and xadd instructions are present in the
owner object; the 32-bit destruction counter also uses
actual locked xadd. The existing actual selected memory
archive 1/1 was selected in the internal link, which
took 0.664396227 s, 9 objects, 9 archives, 6 of 21 decoded
members selected, 846 relocations, real 24,576-byte image.
Target42 in 0.023440680 s, all 15 actual check groups:
nonzero derived-to-protocol pointer adjustment, virtual
embedded-NUL output, counted copy/move/reset/last and
actual two completed concrete lifetimes plus one throwing
construction. Trace shows one buffer allocation and one
103-byte map per make_shared attempt (three actual maps
including failed construction), four owner maps/unmaps
matched; the separate existing 1 MiB EH process-lifetime
arena is not a leaked owner or fabricated release.

Actual array case exited 1 in 0.400343390 s, complete
semantic static assertion at native_shared_ptr.hpp:61:5
written range 5–17; raw-pointer ownership exited 1 in
0.410638428 s, complete real no viable function at
raw.cpp:3:46 range46–55. Same source Strict rejected
in 1.840664056 s, 64 diagnostics, no object. All six
actions independently audited, one actual executable
each, no alternate compiler or connection.

The selected memory wrapper is unchanged: the private
owner is not exposed or counted as concurrent support.
The prepared genuine concurrent fixture still awaits
verified Native worker/TLS runtime closure; this
single-thread typed proof is necessary but not sufficient.

### Genuine existing thread source frontier

The current worker ABI is actual sdk/runtime/threads.cpp:
cxcrt_launch allocates a Worker, mmaps a guarded stack, uses
cxcrt_make_tls, cxcrt_stack_bounds and cxcrt_clone with
CLONE_THREAD/VM/SETTLS/PARENT_SETTID/CHILD_CLEARTID.
Its original global assembly trampoline pivots RSP, enters
a fresh worker and exits the worker only. cxcrt_join waits
on the kernel's CHILD_CLEARTID shared futex, observes the
actual finished state and only then releases TLS, stack
and Worker. Worker completion runs cxcabi_finish_tls from
existing tls.cpp, not a stub. tls_storage.cpp is the actual
provider of make/free_tls, stack_bounds and initial
cxcrt_init_tls(original initial stack). Its Layout is
initialized by existing sdk/runtime/startup.cpp; the current
selected Native generated initial TLS path is distinct and
must genuinely supply the required worker layout before any
runtime admission. kernel.hpp has real inline syscall
assembly, which must compile as required actual source
or receive an exact supported Native adaptation.

The focused source-first probe executes exactly one
original required threads.cpp compile using the actual
selected Native runtime compiler, actual structured
diagnostic and dependency-facts flags, records actual
physical object and undefined symbols only if accepted.
A refusal is an honest measured blocker, and even an
accepted worker object is not a proved launch/join runtime.
The probe explicitly executes no link or worker. Actual
TLS startup/closure and worker source admission must be
established before the prepared two-worker fixture is
linked or run.

Actual source-first probe accepted the original required
threads.cpp on the then-selected runtime, rc0 with zero
diagnostics, .306239653 s actual compiler/.449964539 s outer,
5,568-byte physical object. Actual unresolved symbols
include cxcrt_make_tls, cxcrt_free_tls, cxcrt_stack_bounds,
cxcabi_finish_tls, cxcrt_allocate/deallocate, memcpy and
actual EH symbols. This establishes real worker source
admission only. The genuine original TLS storage/setup
and current Native startup layout remain required.
No link or worker executed; no concurrent owner claim.
