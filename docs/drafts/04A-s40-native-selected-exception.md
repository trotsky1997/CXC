# S40 actual selected exception base prerequisite

Actual CP19 original root CX Native Strict source crossed selected
valarray and refused <exception> in owned vendor nlohmann/json.hpp
198:2. Actual vendor only std::exception usage is its real
exception class at4510, deriving publicly from std::exception,
with immutable integer id and owned std::runtime_error message,
virtual what() override delegating to message.what(). Concrete
derived parser exceptions then use that actual class hierarchy.
The project already owns the real selected exception ABI
declarations in cx/native_exception_base.hpp and the actual
functional archive's std::exception destructor/what/RTTI/vtable.
Selected stdexcept archive provides actual runtime_error and
message owner; selected memory provides its real new/delete.
The explicit <exception> wrapper exposes the exact same actual
owned header, no new class definition/provider/archive or
external include_next. It does not pretend to define other
exception APIs or runtime semantics.

Actual CX own production parallel.hpp, native.cpp, ready.hpp,
child.hpp and async/test/API paths later require exception_ptr,
current_exception and rethrow_exception with real retained
exception ownership and cross-thread semantics. Their actual
requirements are distinct and not satisfied by this wrapper.
No std::exception_ptr declaration or dummy null handle, no
current/rethrow/uncaught functions, terminate handler facade,
bad_exception provider or blanket runtime waiver. The actual
generic older runtime contains some other classes but they
are not selected. This is the real complete base class and
existing selected ABI leaf declarations only, not universal
ISO exception implementation. C++ draft [exception] and
[exception.ptr] have distinct responsibilities:
https://eel.is/c++draft/exception and
https://eel.is/c++draft/exception.ptr.

Actual witness uses two separate TUs and the same structural
dependency as vendor (own concrete derived exception with const
id, real runtime_error message, virtual what). Actual base
default/copy/assignment/slicing and virtual dispatch; actual
throw of a retained copied derived object and distinct new
derived exception, exact typed catches and base catch across
TUs. Reverse scope unwind markers 43 and then4321; actual
base exception direct throw/catch and recovery. Real message
retention after catch and independent source object lifetime,
physical exact two message block allocations/releases only
and separately verified 1MiB process-lifetime EH arena. The
actual current selected functional, memory and stdexcept
archives must each decode and select one real member. Six
semantic controls missing exception_ptr/current_exception/
rethrow_exception/uncaught_exceptions/terminate/bad_exception
and same-source Strict unsupported class proof, no object.
Direct overlay contains only new wrapper, actual base and
stdexcept headers pinned from current matching installed SDK.
No compiler/provider rebuild; actual link and target gate on
matching existing compiler following CP19 exact archival.
Installed positive-only four actions later; no repeated
negative controls. Full original vendor JSON and complete
S40 Native Strict self-bootstrap remain blocked.

## Actual direct CP20 prerequisite gate

First actual Native direct PASS11/11 in6.703762588 s outer
using matching CP19 installed-g1-cp19-alias-compare-
transaction-runtime compiler and only new <exception> wrapper
overlaid. Provider compile1.453341657 s and main1.216844995 s,
actual27152/36096-byte objects; provider28 input identities/
78870 bytes/220 probes,3 template instances/272 typed direct
calls; main30 identities/83698 bytes/242 probes,5 templates/
300 direct calls. Actual internal link864.249892 ms accepted
validated inputs/image,11 objects,10 archives/22 decoded/7
selected, actual memory/functional/stdexcept each one decoded
and one selected,1666 checked input relocations/1499 final,
36864-byte executable,19 runtime requests/12 hits/7 built,
two EH/one RTTI. Actual target42 in27.608734 ms; genuine
selected base copy/virtual what and slicing, copied/new derived
exact and base catches across TUs, message remains live after
copied exception catch, actual reverse two-scope unwind43 then
4321, direct base throw/catch. Physical3 maps/2 exact message
owner releases by address and extent, sole remaining known
1048576-byte EH process-lifetime arena. Six distinct semantic
negatives actual rc1/no object, precisely undeclared name
exception_ptr/bad_exception/rethrow_exception/terminate at
fixture3:12, current_exception/uncaught_exceptions at3:19.
Same-source Strict seven errors, first owned ABI header6:1
CXN0001 class declaration outside checked fixed scalar-field
object scope, accepted=false/validatedObject=false. Raw
/evidence/S40/receipts/exception-source. No compiler/provider
build, no broad runtime waiver. Exact one selected wrapper
addition to functional header closure, existing class ABI
and archive unchanged. Installed positive-only4 actions, direct
negatives retained; original main retry after installed actual.

## Actual CP20 installed selected gate

Matching installed-g1-cp20-exception-boundary-runtime first
positive-only PASS4/4 in3.094671635 s outer, no project
overlay. Provider compile1.057266929 s/main996.621644 ms,
actual27152/36096-byte objects; provider28 inputs/78870 bytes/
191 probe attempts,3 template instances/272 direct calls;
main30 inputs/83698 bytes/208 probes,5 templates/300 calls.
Internal link856.706002 ms accepted validated inputs/image,
11 objects,10 archives/22 decoded/7 selected, memory/functional/
stdexcept each one decoded and selected,1666 checked input
relocs/1499 final,36864-byte executable,19 runtime requests/
12 hits/7 built,two EH/one RTTI. Actual target42 in18.429504 ms,
same actual typed/base catches, copied message and reverse
unwind. Physical3 maps/2 precise message owner releases, sole
known 1048576-byte process-lifetime EH arena. Actual installed
exception wrapper and existing ABI headers consumed, no
new runtime provider or direct negative reruns. Raw
/evidence/S40/receipts/exception-installed. Actual original CX
main then crossed <exception> and refused default JSON_ASSERT's
<cassert> at owned vendor nlohmann/json.hpp:2570:6 (one actual
compile2.019097925 s, outer2.186245961 s, no object/link/target).
Full JSON and S40 self-bootstrap remain blocked.
