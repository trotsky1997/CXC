# S40 genuine finite unique owner in selected Native memory (draft)

Actual CX original nlohmann/json.hpp:29:2 missing <memory> requires
actual allocator/traits and ownership, not an include-only facade.
The vendor create<T> at :20398--20408 allocates one raw slot, owns
it temporarily with unique_ptr<T,decltype(captured_deleter)>, calls
construct, and releases on success. Its deallocation-only lambda
captures the actual local allocator by reference and has no noexcept
spelling; genuine selected allocator deallocation is nonthrowing.
The owner must therefore deallocate on actual throwing construction
without destroying a nonexistent object, and release must transfer
without freeing a live object. Actual vendor/CX shared_ptr output
adapter/control/alias/conversion is a separate unproved requirement.

The actual selected allocator/traits direct gate and real selected
strong typed-failure allocation provider have passed distinct
Native ordinary controls. See their measured drafts. The unique
precursor uses that actual provider and traits, not host memory.hpp,
include_next, dummy handles or a second allocation layer.
C++ draft [unique.ptr.single] https://eel.is/c++draft/unique.ptr.single
identifies single-object ownership; [allocator.traits]
https://eel.is/c++draft/allocator.traits describes actual construction
and deallocation operations.

Selected memory now supplies actual raw-pointer helpers (addressof
bypasses overloaded &, raw pointer_traits and to_address) and a finite
raw single-object unique_ptr storing the actual pointer and live
deleter value. Deleter copy/move/destruction constraints are real
nonthrowing requirements; reference/fancy deleters, array owners,
copying owners, unproved move assignment and generic shared
ownership are outside scope. Actual captured C++ deleter invocation
has its ordinary nonthrowing disposal contract; the actual vendor
deallocation body satisfies it, no claim of proof for arbitrary
captured callables. Constructor binds the live deleter by copy or
move, actual move transfers pointer, null/default/reset/release do
not double free. Self-reset deliberately no-ops in this bounded
profile. Actual default_delete and finite make_unique use the
verified matching selected new/delete allocation ABI. No general
overaligned/nothrow, shared_ptr, weak_ptr, atomic control block,
fancy-pointer or full standard memory claim; shared owners have
declarations only and no fake factory.

Actual direct fixture uses captured allocator lifetime and guard
throwing construct/recipient release, zero destructor on raw rollback,
one real deallocation on each owned raw slot, move/reset+nullable,
default owner/make_unique constructor failure and recovery, actual
unoverloaded address helper semantics. Physical syscall trace
records actual new/free mapping lifetimes (only independently known
process-lifetime EH arena may remain). Distinct invalid copy,
reference/fancy/throwing-copy deleter, array and incomplete shared
owner refuse before object, same-source Strict heap/borrow remains
unproved and refused. Direct test links exact retained actual
allocation provider object with current selected SDK; no compiler
rebuild, no provider recompile. Final installed component after
actual direct pass and package validation. Full JSON parser and
S40 self-bootstrap remain blocked.

## Actual direct project-owned source gate

First actual direct run passed all 10/10 observations in 16.256298857 s
(overall wall; no compiler/provider rebuild). Evidence retained under
/evidence/S40/receipts/unique-source/ on the dedicated task environment.
The actual selected SDK compiler alone compiled the owned fixture
in 1.864422659 s to a 27792-byte object; typed facts reported 28
template instances, 47 direct calls, 201 declarations, 484 expressions,
357 conversions, 237 entity rows and 191 type rows. Actual dependency
facts recorded 11 input identities, 28998 observed input bytes and
29 candidate probes. The four-header task-owned overlay was explicit,
not an installed memory component. Actual previously retained
10688-byte allocation provider object was supplied to the internal
link (no provider rebuild); accepted validated input/image, eight
objects, seven archives with 19 decoded members and four selected,
625 input relocations checked, 602 output relocations, 20480-byte
executable, 19 runtime member requests/12 hits/seven built, two EH
members/one RTTI member. Actual internal link elapsed 1.525818316 s;
target exited 42 in 92.162714 ms. Process traces show only the selected
CXC and the produced target for the corresponding actions. Actual
target mapping trace matched six owner mappings to their releases
by address and extent; seven mappings total, remaining one precisely
1048576-byte process-lifetime EH arena (not an unreleased owner).
The executable asserted both the captured allocator cleanup on
throwing construction and transfer on success, including the real
default-owner constructor failure and cleanup, move/reset/recovery.

All six separate invalid source actions returned 1 with no object:
copy_owner.cpp 3:60 deleted function; reference, fancy pointer,
throwing-copy and array owners each hit actual selected header static
assertions at 51:5, 53:5, 74:9 and 48:5 respectively; shared_incomplete.cpp
3:33 variable of incomplete type. Same-source Strict returned 1,
64 actual safety errors, no validated LowIR, machine, ABI or object,
and accepted=false. This is an ordinary selected single-object guard,
not a Strict heap/lifetime proof, not a shared-control implementation
and not full std::memory or full JSON. The next installed selected
profile must prove the three actual physical headers and actual
allocation archive, without project overlay or retained provider.

## Actual selected installed gate

First actual installed gate passed 10/10 in 16.978505095 s outer,
using installed-wait-process-memory-runtime actual selected memory
headers and allocation archive (no project overlay, no separate
provider object). Ordinary compile 1.632900431 s, object 27792 bytes,
11 input identities, 28998 actual input bytes and 80 probe attempts;
28 actual template instances, 47 direct calls, 201 declarations,
484 expressions, 357 conversions. Actual internal link
3.666126800 s, accepted input/image, eight objects, nine archives
21 decoded/five selected, exact selected memory archive one decoded
and one selected member, 625 input relocations checked and 602 output,
20480-byte executable, 19 runtime requests/12 hits/seven built,
two EH/one RTTI. Actual target42 in 250.271836 ms. Physical trace
again seven mappings, six precise owner releases by address/extent,
remaining one known process-lifetime 1048576-byte EH arena.
All six invalid source cases again rejected without object,
including incomplete shared owner; same-source Strict rejected
without output (2.175285552 s). Raw /evidence/S40/receipts/unique-installed.
These are actual selected ordinary raw-owner and allocator rollback
semantics only. No shared control block, no general standard memory,
no full JSON and no complete S40 Native Strict self-bootstrap.
