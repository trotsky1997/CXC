# S40 actual selected fixed aggregate array prerequisite

Actual original CX first self-bootstrap source crossed selected memory
then refused its real vendor nlohmann/json.hpp:172:2 <array>. The vendor
uses real fixed aggregates: uchar[9/400] tables, integer[4] UTF-8
units, char[3/4/5/9/64/512] buffers, cached-power aggregate[79], nested
char[2][100], and brace-pack array construction. Existing owned
sdk/runtime/include/cx/array.hpp already stores actual element arrays
and a zero-size specialization with no T lifetime. The selected wrapper
uses that same actual owning aggregate and basic members; it does not
duplicate storage, depend on <compare>, use include_next or pretend
unimplemented helpers are present. Existing broader freestanding
array branch retains comparison, reverse, tuple and conversion APIs.
The selected profile exposes actual size/empty/max_size, null empty
data and begin/end, contiguous raw mutable/const data and iterators,
index/front/back (existing checked trap on invalid indexing, not a
throwing at), and fill. No empty pointer arithmetic, no artificial
construction of T for zero size. Unsupported throwing at, reverse,
tuple/get and comparison remain absent, rather than faked.
C++ draft [array.overview] https://eel.is/c++draft/array.overview
and [array.zero] https://eel.is/c++draft/array.zero specify the
aggregate storage and zero-size properties. This is a finite
selected subset, not general standard conformance.

The actual source gate uses separate provider/consumer translation
units with value/return and const/mutable-reference ABI, vendor-sized
raw/nested/aggregate arrays, zero length nondefaultable T, real
class construction, reverse destruction and partial construction
unwind with typed exception. It tests exact ownership and independent
mutable storage plus pointer iteration. It rejects absent at/get/
reverse/comparison, too many initializers and same-source Strict
unproved wrapper/dynamic pointer operation before a published object.
Actual project-owned overlay only before installer proof, same
currently selected compiler, actual internal Native linker and
target; no external compiler or new producer build. Actual results
will be appended only after the shared gate. Full S40 still blocked.

### First actual nested aggregate refusal and source correction

First direct actual gate stopped in 1.293242705 s overall: provider
compiled in 643.442590 ms, main failed in 451.581141 ms at exact
main.cpp:35:60, too many initializers for the aggregate. No link or
target ran. The nested fixture uses the original vendor's valid
two-brace array form, and remains unchanged. The old owning source
introduced one extra aggregate member layer: array contained a
storage struct which itself had sole array member. In a nested
explicit initializer, the second intended array element therefore
became an excess initializer of that storage struct. Correct the
shared owning source to select the type of the one actual public
member directly: T[N] for N>0 and unsigned-char placeholder for
zero. Actual data returns the raw member, generic to_array's
construction adjusts accordingly, and no lifetime, capacity,
index checking or zero property changes. This preserves standard
aggregate brace shape, not a fixture workaround; actual both TUs
and physical link remain required on the same compiler.
Raw first attempt /evidence/S40/receipts/array-source.

### Corrected actual direct gate

Actual unchanged vendor-valid nested fixture passed 10/10 on the
existing installed-wait-process-memory-runtime Native compiler,
5.431646855 s overall. Separate provider and main compiled in
513.838088 ms and 639.173297 ms to actual 2336 and 19888-byte objects.
Each had seven actual input identities/nine candidate probe attempts,
10484 and 12627 input bytes, respectively. Provider actual three
template instances/four typed direct calls; main 29 instances/48
calls, 405 expressions/332 conversions. Internal link accepted
validated inputs/image in 777.832216 ms: four actual objects,
nine archives/21 decoded/zero selected, 303 checked input relocations
and 300 image relocations, 12288-byte executable, 17 runtime member
requests/10 hits/seven built, two EH/one RTTI. Actual target returned
42 in 18.699675 ms, verifying ordinary value, return and reference
ABI, independent copy, actual 400/512-byte storage, nested 200-byte
array, 79 aggregate elements, zero nondefaultable T, mutable/const
iteration/fill and byte edges. Real class element scope counted
three constructions and reverse destruction order 321, partial
throwing construction counted one additional construction and
destruction (order 4), zero live elements, exact typed catch.

Five distinct invalid actions returned 1/no object: at at 3:48 no
member, get at 3:46 undeclared name, reverse at 3:49 no member,
comparison at 3:55 invalid operands, excess initializer at 3:32
too many initializers for the array. Same-source Strict refused
five actual errors, accepted=false/validatedObject=false; first
CXN0001 at selected array header 17:19, template parameter outside
native basic type substitution. No external compiler or network
process; actual CXC and actual target only in scoped traces. No
compiler or SDK producer rebuilt. Selected installed gate pending,
exact two header additions; full S40 is not self-hosted.
Raw /evidence/S40/receipts/array-source-direct-member.

### Actual selected installed gate

The updated genuine installed-limits-array-counter-runtime SDK
passed all ten observations on first installed attempt, 4.727142767 s
outer, without project-owned overlay. Provider compile 610.370735 ms
and main 571.708063 ms to actual 2336/19888-byte objects; actual
installed wrapper and same owned header consumed, seven input
identities each, 10484/12627 actual input bytes and 12 candidate
probe attempts each, three/29 template instances, four/48 typed
direct calls. Internal link 849.719608 ms accepted and validated
inputs/image, four objects, nine archives/21 decoded/zero selected,
303 input relocations checked, 300 final relocations, 12288-byte
executable, 17 runtime requests/10 hits/seven built, two EH/one
RTTI. Actual target42 in 17.161730 ms, same nested fixture, exact
element lifetime/typed unwind and zero live elements. Five distinct
semantic negatives again rejected without object and Strict again
five errors, accepted=false and validatedObject=false. Actual raw
/evidence/S40/receipts/array-installed. Earlier true aggregate
refusal and source-only correction retained. This verifies selected
fixed ownership subset only; no general comparison/tuple/reverse/
throwing at operations, no Strict array-wrapper claim, no full JSON
or S40 self-bootstrap.
