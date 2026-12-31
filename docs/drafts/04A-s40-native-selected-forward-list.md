# S40 actual selected singly linked owner prerequisite

The actual original CX root source now crosses <array> and refuses
nlohmann/json.hpp:173:2 <forward_list>. Its real specialization at
4955-4971 clears the destination and applies transform over reverse
input using std::front_inserter(l), so the actual selected dependency
must own live nodes, push each value once at front and preserve input
order, not just declare a type. Existing actual SDK forward_list.hpp
has its own sentinel, node object, count, cursor and linked allocation
guard. Selected wrapper retains that same actual source and owner,
with existing broader generic branch intact, and selects only the
verified allocator_traits construction/destruction/deallocation
substrate from real installed memory. The existing raw guard releases
allocated storage if actual Node construction throws. No publication
of new links before successful element construction; actual clear
releases nodes iteratively. The selected copy builds a staged list
in original order, then transfers; failed copy cleans partial actual
nodes and preserves old destination. Move transfers the live node
chain without allocation, leaves source empty. Only exact actual
std::allocator<T>, unqualified complete nonarray up-to-16 aligned
object with nonthrowing destruction. Ordinary iterator preconditions;
no generalized dynamic lifetime or Strict proof. Exposed operations:
front, empty, begin/end const and mutable, before_begin/cbefore_begin,
actual max_size/get_allocator, push_front/emplace_front, pop_front,
clear and copy/move where genuine. Position mutation, broad ranges,
splice/sort/merge/comparison etc not in selected scope. Invalid
iterator precondition explicitly traps, not fake exception.
C++ draft [forward.list.overview] https://eel.is/c++draft/forward.list.overview
and [front.insert.iterator] https://eel.is/c++draft/front.insert.iterator
describe the node owner and actual output adapter semantics.

The existing selected iterator header gains actual front_inserter
adapter storing the real caller-owned container address, every
dereference/assignment pushes one actual value, increment is no-op.
Uses the already-selected actual transform implementation, not a
second algorithm. Actual fixture reverses task-owned input then
transforms/front-inserts to recover original order; tests const
iteration, separate copy nodes and address-preserving move.
Actual nontrivial class counts construct/destroy/copy, throws
during emplace and staged copy, checks original destination/owner
preserved, recovery and final live=0. Physical map/unmap receipts
must match exactly 17 owned node allocations/releases (including
failed construction raw storage), only separately verified 1 MiB
process-lifetime EH arena allowed remain. Distinct semantic reject
foreign allocator, array, throwing destructor, absent sort and
arbitrary-position mutation, plus same-source Strict unknown heap
owner. Actual direct source overlay contains only changed owned
files; actual memory archive selected from current matching SDK,
no alternate compiler/host provider/network, physical internal
link and target required. Actual results pending shared run;
no full standard container conformance or S40 self-bootstrap.

### First actual source refusal

The first direct gate failed in 1.688602793 s overall (actual
compile 1.556400880 s), exact selected forward_list.hpp:54:27
undeclared name, in the existing cursor's conditional_t
reference alias. The selected linked header used actual cx::rt
traits through native allocator, but did not directly include
the public selected <type_traits> exporting the required std
aliases. Include that exact existing genuine selected header
explicitly; no type substitution, owner, constraint, iterator
or fixture changed. No object/link/target from the first attempt.
Raw /evidence/S40/receipts/forward-list-source. Corrected same
compiler actual gate is required, no producer rebuild.

### Corrected actual direct scope

First corrected genuine run passed 9/9 in 7.906817056 s outer,
using installed-limits-array-counter-runtime actual selected
memory archive, only four explicitly changed source headers
overlaid. Actual ordinary compiler 1.279811144 s, 67760-byte
object, 20 real input identities/60755 input bytes/147 probe
attempts, 21 typed template instances, 52 direct calls,
320 declarations, 402 expressions/292 conversions. Actual
internal link 795.957388 ms, accepted validated inputs and
image, eight objects, nine archives/21 decoded/five selected,
selected memory one decoded/selected, 966 checked input
relocs/943 output relocs, 28672-byte executable, 18 runtime
member requests/11 hits/seven built, two EH/one RTTI. Actual
target42 in 64.144858 ms, exact reverse input transform/front
order, copy independence and pointer-preserving move, actual
throw construction no live object, staged copy rollback leaves
prior destination, successful copy/move/recovery, eight real
element constructions and eight destructions, four copies,
zero live elements. Physical target map/unmap trace matched
17 owner node mappings by exact extent/address to 17 releases;
18 mappings total with just the known process-lifetime
1048576-byte EH arena remaining, not a node owner leak.
All five distinct invalid actions rc1/no output: foreign
allocator header 14:5 static assertion, array element 16:5
static assertion, throwing destructor 20:5 static assertion,
sort 3:39 no member, position mutation 3:37 inaccessible.
Same-source Strict rc1, 64 actual errors, no accepted/validated
object; no invented dynamic heap/iterator safety. Raw
/evidence/S40/receipts/forward-list-source-type-traits, the
initial actual missing type_traits refusal remains above.
No producer rebuilt. Installation must place three actual
headers under combined memory selection only, because owner
requires that actual runtime; standalone header-only profile
gets existing iterator adapter update but no forward_list.
Full S40 remains blocked.

### Actual selected installed gate

Actual matching installed-g1-closure-runtime first passed 9/9,
6.146358178 s outer. No project source overlay. Ordinary compile
984.162287 ms, actual 67760-byte object, 20 input identities/
60755 input bytes/149 probe attempts, 21 template instances/52
direct calls. Actual installed memory archive one decoded and
one selected, internal link 851.989966 ms, accepted validated
inputs/image, eight objects, ten archives/22 decoded/five selected,
966 input relocations checked/943 final, 28672-byte executable,
18 runtime requests/11 hits/seven built, two EH/one RTTI. Actual
target42 in 30.395418 ms; physical 18 mappings/17 exact owner
releases, sole known 1048576-byte EH arena remains. Same five
semantic negative sources rejected with no new object, Strict
64 errors/accepted=false/validatedObject=false. Raw
/evidence/S40/receipts/forward-list-installed. Original CX root
actual diagnostic crossed this header and now reaches <map>
at nlohmann/json.hpp:175:2, one real compile only, no product
object/link/target. No broader generic container or Strict claim.
