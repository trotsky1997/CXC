# S40 actual scoped Native fail-stop assertion

Actual CP20 original CX root Native Strict source crossed
<exception> then refused <cassert> at owned vendor
nlohmann/json.hpp:2570:6. Its real default JSON_ASSERT(x)
expands to assert(x), including scalar/pointer/iterator state
tests and explicit false invariants. No override of vendor
JSON_ASSERT, no host include or fake enabled no-op.

The current C++ draft [assertions.assert]
https://eel.is/c++draft/assertions.assert differentiates NDEBUG
inclusion, one contextual bool evaluation, void result, stderr
diagnostic containing expression/file/line/function, then ISO
abort; and constant true or disabled assertions. The selected
Native profile deliberately limits enabled macro to the vendor's
one expression argument (parenthesized comma expression allowed;
not general C++26 macro/token conformance). NDEBUG expands to
void without evaluating or semantically parsing the expression.
Header redefines macro on every include (no include guard or
pragma once for the actual macro wrapper). Enabled contextual
bool exactly once; true path no output or failure effect.
Failure uses the existing actual selected OutputStream standard
error provider to write the expression, source file, line and
function and flush. Then genuine Native nonreturn trap, even
if diagnostic output fails. Existing SDK termination.cpp's
abort is itself a trap but not selected in this runtime.
We do not expose fake abort, claim ISO abort/SIGABRT, configurable
handler, unwinding or fallback; tested fail-stop is actual
Linux-x64 trap SIGILL. No new provider/archive build.

Actual fixture includes enabled assertion, true constant path,
contextual explicit bool with side effects exactly once,
parenthesized comma expression, reinclude NDEBUG disables even
undeclared tokens and re-enable restores evaluation. Separate
actual NDEBUG-only ordinary source tests zero evaluation
with no output header/archive member selected. The standard
void-valued disabled expression is outside current Strict
scalar proof (also static_assert declaration); no replacement
with a different expression result type or proof waiver. Actual failure
source check function prints one actual marker, returns false,
must emit exact original file/line/function/expression diagnostic
only once, trap with actual signal and no continuation; isolated
target with core files disabled. Invalid nonboolean and false
constant expression must reject before object, enabled Strict
output/diagnostic call outside proven scope must refuse. Three
actual positive behavior targets (enabled, disabled, expected
fail-stop) each real compile/internal link/execute. Direct
negative semantic/constexpr and Strict controls; installed
follow-up positive behavior only. Actual selected output
archive must verify the failure route, no alternate compiler/
network/host provider. Actual remaining controls pending.
Two actual combined output-component header additions only,
full original JSON and S40 self-bootstrap remain blocked.

Initial actual CP20-candidate direct attempt (CP21) executed
enabled ordinary compile 1.126745650 s, internal link
.988856230 s and target42 .018405848 s; the enabled fixture
passed its actual constant/contextual conversion/reinclude
checks. NDEBUG-only Strict compile .771636389 s refused
CXN0001 at disabled.cpp:8:1 (declaration outside native
scalar scope) and 5:5,11:5,12:5 (proved direct scalar
operand required); safety errors4, accepted=false,
validatedObject=false, objectBytes0, no object/link/target.
Initial outer 3.130797908 s; raw assert-source retained.
The disabled macro has the deliberate void result, not a
scalar result; ordinary NDEBUG control remains unchanged,
and Strict refusal remains an actual negative, not a fake
proof. Resume missing ordinary disabled, fail-stop and
remaining rejection actions; no repetition of accepted
enabled actions. Installed consumer behavior is ordinary.

Actual resumed direct remaining gate passed 9/9 in
5.727887683 s, raw assert-source-resume, retaining the first
enabled and rejected Strict-disabled receipts without
re-execution. Ordinary disabled compile .473817545 s,
internal link .928538629 s, target42 .025672759 s: 840-byte
ELF object, two actual input identities (source + wrapper),
2 linked objects/10 relocations/4096-byte executable,
output archive decoded1/selected0, no output; invalid tokens
and side-effect expressions were not evaluated. Enabled
ordinary actual 4024-byte object, 11 input identities,
10 linked objects/358 relocations/28832-byte executable,
output member selected1, target42/no diagnostic.
Failure ordinary compile 1.067459178 s, link .788321004 s,
target actual -4 (SIGILL) .069358879 s: 3384-byte ELF object,
11 input identities, 10 linked objects/353 relocations/
28832-byte image, output archive decoded1/selected1
and actual stdio6/errno1 members, no EH. Actual stdout
exactly one assert-check-once marker; stderr expression
check_once(), original absolute failure.cpp:9, function
fail_case, exactly one diagnostic line. No continuation.
Negative invalid expression .490659885 s (invalid explicit
conversion), false constant .493895659 s (nonconstexpr
function call), enabled Strict .990822787 s (errors6,
accepted=false, validatedObject=false, objectBytes0);
all rc1/no object. No compiler subprocess/host provider.
Actual Strict disabled refusal remains unproved as above,
not claimed by the ordinary positive. All three actual
ordinary behaviors and negative controls are evidenced;
full Native Strict original CX source/self-host still blocked.
Exact selected output header closure adds only cassert and
cx/native_assert.hpp to the existing output helper, actual
archive unchanged; installed follow-up verifies the three
ordinary behaviors (9 actions) with no project overlay.

Matching CP21 installed output-component assertion consumer
actual 9/9 passed in 5.048345511 s, raw assert-installed,
using actual installed-g1-cp21-assert-stack-record-runtime
and no overlay. Enabled compile .687756542 s, link
.883938172 s, target42 .020270969 s (4024-byte object,
10 objects/358 relocations/28832-byte executable,
output selected1). Disabled ordinary compile .318219103 s,
link 1.062964160 s, target42 .017961200 s (840-byte object,
2 objects/10 relocations/4096-byte executable, output selected0).
Expected failure compile .575568257 s, link .796343694 s,
actual SIGILL -4 .340414749 s (3384-byte object,
10 objects/353 relocations/28832-byte executable,
output selected1). Exact diagnostic and single stdout marker,
no continuation; no repeated direct rejection controls.
Original actual canonical CX main then crossed cassert and
stopped at owned nlohmann/json.hpp:6460:2, missing <numeric>
(accumulate), actual compile 2.236684602 s, raw
cx-entry-selected-g1-cp21-assert-stack-record, no object/link.
Strict remains unproved in both enabled and disabled forms;
header availability is not full source acceptance.
