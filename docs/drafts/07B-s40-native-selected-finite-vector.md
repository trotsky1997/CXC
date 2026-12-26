# S40 actual selected finite Native vector

The actual CXC root entry after real selected char string now
stops at dev/cxc_platform.h:17:2 missing vector. The actual
production platform declares Strings=std::vector<std::string>
(line 35); the driver constructs Strings(argv,argv+argc)
from actual C-string pointer range, Strings(1,engine), appends
options, inserts ranges at end and one element at a position,
erases single/range arguments, copies Strings storage(cmd), and
builds std::vector<char*> with a final null pointer borrowing the
live string owner (1645–49). The interpreter has the same actual
argv pattern. Other actual direct types are std::vector<size_t>
for json_positions and std::vector<unsigned char> for binary
storage in platform/interpreter. DeviceObservation and other
general element types remain actual unsupported dependencies.

The runtime-only finite-vector component owns three actual headers:
vector enters the real existing cx/vector.hpp scoped selected
branch, which includes native_vector.hpp. The actual admitted
types are precisely std::string, char*, size_t (Native LP64 u64)
and unsigned char (u8), each with a real selected C allocator;
other types and custom allocator forms are unavailable. It shares
the already-selected real string and actual inline lifetime
placement tag from the functional component, no duplicate header
or new archive. Existing broader generic vector/view/atomic and
allocator-dependent source is not silently accepted as this
selected profile.

The constrained internal owner has real contiguous malloc storage,
bounded count*sizeof(T) with a conservative PTRDIFF_MAX extent
and the actual provider's own overhead guard. Placement construction
begins each real element lifetime in the C++ allocated-array
storage; only the live prefix is destroyed. String elements are
never copied as raw representations: the actual char specialization
gives a private fallible storage-copy access, preserving the
public string behavior, and vector uses actual per-element
nothrow move construction/destruction. Fallible clones of a range
are staged before growth or shifting; an appended partial
non-growth range rolls back the constructed suffix. Growth
preserves old data on allocation failure, lvalue alias push and
range insertion copy before invalidation, rvalue alias tracks
the relocated source, and backward/forward shifts construct into
actual vacated slots and destroy source lifetime. Valid same-array
source iterator ranges are an ordinary caller precondition;
destination position uses membership equality rather than
subtraction of unrelated pointers. No arbitrary pointer Strict
proof or broader container/observer/exception semantics.
The standard-facing finite wrapper supplies real count/range/
copy/move construction, size/capacity/data/index/iteration,
reserve/resize/assign/push/pop, single/range insert/erase and
clear; its fallible core preserves state and its standard-facing
invalid/allocation operation traps under the current selected
runtime convention, not full standard throwing/constexpr behavior.

The genuine installed-only fixture exercises the exact C-string
argv range construction, real owned string count/copy/move,
lvalue/rvalue alias growth, range/middle/self insertion and
single/range erase; frozen live Strings storage copied to actual
null-terminated char* argv as in the production driver, no pointer
retained beyond its owner's lifetime. Actual size_t positions,
u8 binary buffer and null pointer vectors are also exercised.
The direct fallible core exercises invalid null C-string range
rollback including a partially cloned suffix, staged insertion
and assignment, exact count overflow refusal and empty range.
Four compile-time assertions and 28 runtime groups, actual
selected char allocator and exact owned bytes output to the real
Native output API; physical allocator mappings and releases,
typed/dependency/ELF and selected runtime proof required, with
target status42. Actual arbitrary DeviceObservation and bool
vector controls must reject with no object; identical Strict
source must refuse unsupported generic heap/pointer effects.
The private string copy access is an actual affected source
change with no public behavior change; the prior selected char
string fixture runs once as the affected regression. Separate
actual SDK/profile/source-entry gates coordinated with packaging
owner, no repeated previous unrelated owners. S40 full dual Native
Strict bootstrap remains blocked.

## Actual installed acceptance

The actual current combined runtime install was 39,395,960 bytes.
The finite vector header-only component comprised exactly three
38,946-byte total physical headers. The default SDK inspection
opened no vector/header payload; selected inspection confirmed
the vector scope and 3 files with zero payload bytes read, using
108 path probes compared with the default 28 (manifest 5,229 bytes).

The first real eight-action audited gate passed (5.658203245 s
outer, 5.565478530 s inner). Actual ordinary compiler action
1.260394005 s emitted a 152,088-byte object; 53 instantiated
templates, 479 direct calls, 5,689 walked nodes, 30 dependency
identities, 117,123 actual input bytes and 158 probes. Internal
link took 0.581071016 s, validated 13 objects, 6 archives, 11 of
18 decoded members, and 1,948 relocations, publishing a
69,792-byte image. Actual selected member counts were base 2/2,
functional 0/1, output 1/1, cstdlib 1/3, stdio 6/10 and errno
1/1 (selected/decoded). Target returned 42 in 0.252203022 s,
after four static and 28 runtime check groups. The real trace
observed 69 allocation mappings and 69 matching releases.
Actual bytes were hex 617c637c627c640a00ff802a07.

The driver-shaped fixture copies the owned string vector, creates
the separate char-pointer vector from live string data in order,
appends the null sentinel, checks its size, pointer identities
and byte contents, and consumes the live strings through those
entries in the actual output calls. This checks the exercised
ownership/order/sentinel pattern, not a distinct execution of
cxc_native_main or a full self-host.

Unsupported DeviceObservation and bool element types each
exited 1 after genuine semantic static assertion failures
(native_vector.hpp:331:5, inclusive written-token range 5–17),
taking 0.646232467 and 0.595608942 s respectively. Same-source
Strict refused with 64 complete diagnostics in 1.929273023 s.
All controls published no objects. Each of eight actions was
audited, with one observed executable per action and no
alternate compiler or external connection. The affected string
friend regression also passed actual eight-action acceptance
(4.829253224 s), recorded separately in its draft. No unrelated
gate repeated and no full Native Strict product claim.

### Distinct actual driver-shaped argv handoff

The exact production final driver shape copies the live owned
Strings, gathers char pointers into a separate vector, adds
null, and calls a separate function with argc and argv.data().
There is no shared production handoff helper. A separate narrow
two-TU fixture directly exercises that same ABI and ownership
shape: five ordered arguments (including spaces and empty
argument), six contiguous pointer entries, pointer identity,
terminal null, actual callee validation with only argc and
char**, then unchanged owner/table identity and contents after
call. Actual selected SDK compile each TU, typed/dependency
facts, genuine internal link with both physical objects, target
42 and allocator trace conservation required. This is not the
actual cxc_native_main body; no full driver invocation or Strict
heap claim. Prior eight-action vector and string gates are not
repeated.

The separate actual handoff passed first 4/4 audited actions,
outer 36.609936375 s/inner 35.340195698 s (actual execution
timing; no comparison or normalized speed claim). Caller object
51,168 bytes compiled in 29.631753681 s: 8 template instances,
274 direct calls, 4,550 walked nodes, 20 input identities,
103,455 actual input bytes, 113 probes. The independent callee
object 1,576 bytes compiled in 1.727457028 s, zero header
dependencies, one input identity and 597 source bytes; actual
99 walked nodes. Actual internal link 2.472854485 s, validated
7 objects including selected runtime material, 6 archives,
4 of 18 decoded members, 407 relocations, image 20,480 bytes.
Target returned 42 in 0.093308511 s after exactly five live
ordered argument strings and six table entries including null;
the actual cross-TU callee verified each byte through argc and
char** and the caller checked unchanged owner/table after call.
The actual trace observed 12 allocator mappings and 12 matching
unmaps with no outstanding mapping. Each of the four actions
had one observed execve, no alternate tool or connection. No
previous comprehensive vector/char-string gate repeated.

### Actual finite vector list initialization dependency

Real current production sources require the compiler's concrete
const initializer-list backing rather than interpreting a
braced count as count construction. The existing toolchain.cpp
validation paths at 3601/3866/3980 construct vectors of owned
output path strings; module_probe.cpp:33 creates the string
spelling pair; return_tables.cpp:561 and lowir_interprocedural_
effects.cpp:157 create single initial size_t elements. This
finite vector now consumes the actual selected initializer_list
header from the genuine existing freestanding-headers component.
The constructor and assignment share exactly the same checked
transactional range owner, copying each actual const element
before publishing; no retention of the backing descriptor, no
raw string copy, no new allocator or new arbitrary element
types. The ordinary selected vector remains limited to string,
size_t, unsigned char and char*. List assignment uses the same
copy transaction; the actual pre-existing count constructor
remains independently distinct.

A distinct actual fixture checks the real output paths and
spelling construction shapes, independent owned strings after
the list dies or the input owner changes, alias-safe replacement
and empty assignment, existing size_t singleton versus count,
and the selected byte/pointer types with null sentinel.
Actual narrowing of an out-of-range byte brace must refuse
rather than reinterpret it as count, and identical source
Strict must not confer unproved heap or pointer safety. Actual
source dependency facts must include the exact selected
initializer_list, string and vector implementation headers.
No duplicate broad vector/argv gate or full bootstrap claim.

Actual first pass 5/5, outer 4.624397956 s / inner
4.516913974 s, on installed-signed-platform-list-runtime.
Exact selected vector closure 3 files, 39,463 bytes; genuine
freestanding headers now 9 files, 15,597 bytes, including the
actual initializer_list dependency. Ordinary compile
1.049818156 s, 103,872-byte object, 23 template instances,
318 direct calls, 4,849 walked nodes, 21 input identities,
106,309 bytes and 122 actual probes. Internal link
0.618158231 s, 6 validated objects, 7 archives, actual 4 of
19 members selected and 1,060 relocations, produced 32,768-byte
image. Actual target 42 in 0.106702644 s after all 14 check
groups, 41 allocation mappings and 41 matching releases.
Real byte narrowing exited 1 in 0.773026112 s: one complete
semantic diagnostic "narrowing conversion in list-initialization"
at the actual source 3:47, no object, not an alternate count
construction. Same source Strict exited 1 in 1.800314562 s,
64 complete diagnostics, no object. Five audited actions,
one actual executable each, no alternate compiler or external
connection. No broad previous vector or argv gate repeated.

### Original CXC production next dependency

The actual selected limits/array/counter full original CXC
attempt reached the finite vector static assertion in
native_vector.hpp:311:5–17 through actual cxc_platform.h:17
and cxc.cpp:3. Its diagnostic has no instantiation trace
and no false concrete identity is inferred. The earliest
actual unsupported declaration in the original include
sequence is cxc_interpret_input_plan.h:20 vector<InputLowering>,
with the actual InputLowering containing two owned strings
and a vector<string>. The original header has only
supported string/size_t vectors in its other visible uses.
A focused actual original-header isolated compile with the
same installed selected Native C++29 Strict context checks
this real source boundary, no replaced aggregate or full
driver duplicate, before considering genuine generalized
element lifetime and allocation.

Actual original-header isolated compile returned 1 with
the same complete selected semantic static assertion
native_vector.hpp:311:5–17, 1.243240019 s compiler,
1.344010228 s outer. No object, link or target.
This independently confirms the production header
dependency rather than guessing a type from the original
driver diagnostic. The header itself declares the
InputLowering vector above; its actual subsequent body
copies nested owned strings and vector arguments. No
duplicate original full driver attempted.
