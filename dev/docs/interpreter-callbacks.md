# Typed callbacks and owned C++ allocation

Normal C and C++ source interpretation now supports indirect calls whose native
LowIR carries an explicit call-site signature. Function addresses remain the
existing symbolic identities: storing one in a pointer global, passing it as a
callback, or loading it from a function table does not materialize host code.
The resolved target must be an actual function symbol in that Program. Its
result, parameter types, passing modes and aggregate ABI facts must match the
stated signature. A noexcept call site cannot target a potentially throwing
function. No source spelling is used to guess a callee's type.

The same call loop executes the resolved local body or existing explicitly
implemented interpreter import. Call depth, instruction/cancellation limits,
argument ownership and C++ exception unwinding are shared with direct calls.
Resolving an imported symbol does not make an unavailable foreign function
callable. Null, data-object and non-base function addresses produce structured
errors. Arbitrary host addresses, foreign-library loading and native ABI calls
are not part of this interface.

This permits ordinary C callback tables and native-lowered virtual dispatch
whose table entry denotes an executable local function. It does not claim all
C++ ABI thunk, member-pointer or mandatory tail-transfer families. The normal
frontend still decides source-language semantics and emits real table/argument
facts; the interpreter does not reconstruct them from C++ text.

The basic replaceable new/delete roles emitted by the frontend now use
interpreter-owned heap allocations. A zero-byte basic new obtains a distinct
nonnull owned allocation. Basic deletion and the supported optional-size form
release the original allocation and invalidate stale pointers. User-supplied
replacement function definitions execute as ordinary bodies before an import
adapter can run. Budget exhaustion returns a structured execution limit;
`std::bad_alloc` and `new_handler` behavior are not implemented by this adapter.
Imported aligned/nothrow overloads are outside the basic subset and require an
actual supported definition. Program limits are execution failures, rather than
catchable C++ exceptions.

The ordinary SDK `cxc-interpreter-callbacks` member contains two C translation
units. `cxc-interpreter-function` selects the installed freestanding SDK's own
`<functional>` with exceptions/RTTI disabled. Its owning `std::function` example
uses real heap allocation and its actual invoke/clone/destroy function table;
copy, move, reset and destructor calls all enter the same typed interpreter.
These are normal application packages, not separate mock implementations.

Component test source is in `interpreter/call_target_unit.cpp` and
`interpreter/cpp_allocation_calls_unit.cpp`. The normal source fixtures cover C
callbacks, virtual calls, callback exceptions, new/delete lifetime, and the
SDK function owner. Both the CXC and CX CLI source suites include these paths.
The source lists and native interpreter package include the new components.
This delivery contains source and test source only; no build or test was run.
