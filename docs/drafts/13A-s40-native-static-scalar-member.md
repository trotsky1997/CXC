# S40 CP27: actual no-this static scalar member proof

CP26 original outer first real char_traits_core.hpp12:1 static class
declaration and type_traits_core9/16/17; actual Strict 11.349604168 s,
complete64. Character traits pointer-taking operations are really
demanded by owned_char_storage reserve/assign/move/fill and actual
selected string compare/find/length; no inert declaration waiver or
deletion of needed owner behavior.

The primary C++ working draft [char.traits.require]
https://eel.is/c++draft/char.traits.require distinguishes constant work
of integer equality/EOF/not_eof from counted compare/find/copy/move
and NUL-terminated length; counted copy/move have different overlap
contracts. [class.static.mfct] https://eel.is/c++draft/class.static.mfct
states static member functions have no implicit this. Extract the
three exact existing int-only method bodies into actual
char_int_traits_core.hpp; existing char_traits_core inherits the same
methods, no duplicate implementation. All dynamic character/pointer,
overlap, size and owner behavior stays unchanged. Actual selected
standard char_traits specialization still inherits the genuine core,
not a fake class. New header only one exact selected family dependency.

New bounded Strict proof for named namespace-owned public static-only
non-template struct: exact ClassEntity/tag owner, no base, instance
field, object, template or virtual method; actual one named member
binding per method, no overload/default argument, scalar-only
ordinary function signature and no implicit object. A class shape
adds no class_shapes_ entry or layout/lifetime authority. Actual
same-TU selected direct member call uses existing real function body,
scalar/noexcept/CFG/range/ABI rules, not assumed body; unused
declarations do not create runtime bodies, actual member demand
without a checked direct body refuses. Separate source class/method/
body/demand/runtime-call counts. Actual typed body and function ABI
counts reconcile with emitted/constant-only identities; one bounded
LowIR instruction pass only when this exact new proof is active
reconciles caller/callee direct-symbol call multiset, not just counts.
No ordinary object/member pointer, instance dispatch, virtual call,
dynamic char or pointer extent proof, or module-summary admission.

Matching actual selected positive: direct integer traits header only,
real runtime same-TU calls, physical three static functions plus
main, actual relocation/symbol identities and machine proof, zero
object memory/layout/lifetime, internal linker/target42. Ordinary
actual selected std::char_traits<char> inherited scalar behavior for
all 256 byte values, EOF/non-EOF, no generic ownership claim.
Seven negative controls for object/member expression, pointer
parameter, virtual method, static address/indirect call, member
pointer, unknown nested class scope, and full real pointer-bearing
char_traits_core. Measure actual calls/LowIR work/instructions and
link/object bytes, do not infer a successful full Strict source
or bootstrap generation. Type_traits NTTP semantics remain separate.

First coherent CP27 actual selected Strict attempt refused, outer
0.782759235 s, raw /evidence/S40/receipts/static-scalar-member.
Actual one static-only class/three declarations, zero registered
bodies or runtime calls, one actual member demand, seven unsupported
CXN0001 findings at strict.cpp5:13,7:9,8:8,9:8,10:8,11:8 and
demand audit, no object/link/target. Actual analyzer source explains
the narrow mismatch: definition_demanded is the template-instantiation
flag (analyzer_expressions.cpp require_function_definition, called
for instantiated functions), whereas ordinary non-template members
record actual DemandList nodes with selected FunctionEntity and call
boolean. Analyzer::function_body uses per-inline-member demands;
always-emitted bodies use graph root demands. Correct only this
condition to use exact actual caller-selected demand list, cached
once root/member with work-budget steps, require call=true and
same entity on every checked direct call, retain exact body pointer
and scope requirements and actual LowIR/ABI reconciliation. Address-
only actual member demand still refuses. No ordinary gate previously
executed or broad support change.

Corrected matching CP27 actual PASS15/15 first after the precise
demand correction: outer5.085801275 s, observer5.020066800 s.
Corrected affected maintenance producer only 1 CXX + link
12.034206129 s, 35,002,072 B, all three config stamps unchanged;
matching selected install1.695182707 s, 35,519,001 B, shared
header38 files/77,960 B. The maintenance artifact is not a
Native self-bootstrap generation. Actual raw
/evidence/S40/receipts/static-scalar-member-demand/observation.json.

Strict actual compile0.448092544 s, object4384 B, exactly two
physical inputs (actual selected char_int_traits_core and fixture).
Source report 1 class/3 declarations/3 bodies/4 demand checks,
7 runtime calls exactly reconciled with 7 actual LowIR calls,
70 inspected LowIR instructions, 3 static member ABI checks/
0 constant-only, 4 source/runtime/machine functions, 412 type
and 22 lookup checks, 79 machine instructions/250 code bytes,
7 actual ABI calls/10 ABI parameter checks; zero unsafe,
object layout/lifetime/memory regions. All LowIR, ABI, machine,
object validated. Physical nm0.278354772 s exactly main plus
three weak real Itanium static function symbols; no object or
virtual storage. Physical relocations0.080825028 s: exactly
seven R_X86_64_PLT32 text call edges (two eof, two eq_int_type,
three not_eof), not debug-only reference evidence. Actual
internal link0.798560354 s, 2 objects/13 relocations/4096 B
image/zero selected archive members, actual target42
0.027999852 s.

Actual selected ordinary traits all256 passed: compile0.492609824 s,
obj2160 B/9 physical inputs, internal link0.782418871 s,
2 objects/16 relocations/4096 B image, actual rc42 0.025834592 s.
Seven actual Strict negative controls refused rc1 with no object:
object/instance expression0.266941856 s (object lifetime, target
and demand refusal), pointer signature0.251365059 s and virtual
0.245154298 s (class boundary), static address/indirect call
0.265904543 s (local scalar, target and demand refusal), member
pointer0.233109906 s, unknown nested class0.255325426 s, full
real char_traits0.347432228 s (all class boundary plus appropriate
local/target evidence). First raw failed demand attempt retained;
no pointer, object, virtual, dynamic character/owner or complete
Strict self-bootstrap claim. No redundant actual test.

Corrected coherent CP27 actual original CXC outer remains blocked
at the broader real char/pointer-bearing char_traits_core.hpp13:1
class (previous line12, shifted by genuine scalar header split),
then type_traits_core.hpp9:19 non-type template parameter.
Inventory709/14,136,432 B; one original compile attempted,
zero accepted, actual7.785944019 s, outer8.022768918 s, no
object/link/target/generation2. Raw
/evidence/S40/receipts/cxc-full-selected-g1-cp27-editor-static-traits-demand.
The exact new scalar static member scope is genuinely proven but
does not resolve the remaining actual owning char/pointer/extent
or NTTP class semantics. No original source acceptance claimed.
