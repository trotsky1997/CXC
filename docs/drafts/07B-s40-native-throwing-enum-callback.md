# S40 finite potentially-throwing parser callback prerequisite

The actual CX source src/cps_load.cpp:32--53 throws a typed ParseLimit
on JSON node/depth/duplicate-key failure, catches outside Json::parse
and returns the precise CPS error. Native SDK and module report parser
callbacks also capture live duplicate-detection containers by reference:
allocation and JSON conversion may throw. The vendor parser passes
its enum event and context reference through an owning callback, copying
a const callback into the SAX parser. Neither a noexcept terminating
thunk nor swallowing the exception preserves that actual semantics.

Pre-change evidence, exact current selected CXC: 1.166181098 s total.
Existing finite noexcept enum callback rejected the throwing target:
rc1 / 302.906437 ms, actual semantic static assertion failure at
copyable_enum_callback.hpp:115:9 (source throwing_control.cpp:6),
no object. Separate real ordinary Course control compiled in
541.987228 ms (4352-byte object), internal link in 159.560793 ms
(3 objects/162 relocations/12288-byte validated image, 7 runtime
members built, 2 EH and 1 RTTI member), target returned 42 in
18.794092 ms. It propagated a typed limit value through the actual
indirect thunk, unwound a live Guard, and preserved the rejected
call's prior output. Raw /evidence/S40/receipts/throwing-callback-initial.
This is explicit Native ordinary proof of the needed control, not
proof of the full original JSON body or arbitrary Strict exceptions.

Retain the exact existing finite inline ownership and enum ABI;
only the explicitly selected throwing variant has a potentially
throwing invocation pointer and thunk. No catch/swallow, no noexcept
termination. Failed invocation leaves the result unassigned; effects
performed by the caller's target before throwing remain visible.
Copy/move/construction/destruction requirements remain the previous
nonthrowing inline-storage ones; no arbitrary heap targets,
generic signature, member-pointer call or complete std::function.
Nullable/default, const copy, destructive move, vacant-only copy and
idempotent reset remain controlled by the actual shared owner.

Focused actual ordinary fixture validates empty/copy/move/const call,
raised typed parser limit caught outside the thunk, actual stack
cleanup plus owner destruction during unwinding, result unchanged,
successful recovery and exact ownership/call counts. Same actual
source must refuse unproved Strict dynamic ownership/EH; original
default noexcept owner still refuses throwing targets and the actual
previous nonthrowing source must retain its behavior. No hosted
fallback, no compiler build, no full S40 completion claim.

Final first actual gate: 8/8 observations in 2.480148543 s, exact
current mark-once Core CXC and ordinary Course object route. New owner
compile 418.638685 ms, dependency facts accepted complete, 10 input
identities/27457 bytes/16 probes, 25592-byte physical object. Typed
facts: 1303 walk nodes, 29 direct calls, 12 template instances and
actual call/copy/move/destroy thunks. Internal link 178.731087 ms:
3 objects, 391 relocations, 1 SDK archive (2 members decoded/0
selected), 7 runtime members built including 2 EH and 1 RTTI,
16384-byte validated image. Target 42 in 13.070156 ms verifies
two typed exception paths and exact copy2/move2/destroy5/release3/
live0/calls4, Guard cleanups4 and nodes2, original output unchanged
on both throws, and successful recovery. This is real ordinary
exception propagation, not general Strict callback proof.

The original actual nonthrowing owner regression also returned 42:
compile 441.291904 ms, object18848 bytes, internal link169.906027 ms
(3 objs/264 relocations/12288-byte validated executable), target
14.395345 ms. Its original default still refuses throwing target
rc1 in257.274069 ms at copyable_enum_callback.hpp:116:9 actual
static assertion; no object. Same new source Strict refusal rc1
757.419568 ms, 64 CXN0001 errors/3 source functions checked and
zero physical object/ABI/LowIR/machine proof. First actual points
are type_traits_core.hpp:8:19 and :15:10 unsupported template
parameters, :16:1/:17:1 unsupported type aliases. All 8 actual
trace observations executed only the specified CXC or linked target,
no external compiler fallback. Raw
/evidence/S40/receipts/throwing-callback-final. Full vendored parser
and S40 own-source closure remain blocked.
