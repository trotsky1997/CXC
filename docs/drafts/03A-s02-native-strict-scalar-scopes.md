# Native Strict scalar scope admission (current S02 structural slice)

Native typed semantic data, not the spelling of a source identifier, is the
basis of this admission. The checked function definitions are recorded by
FunctionEntity identity. A direct call must resolve to a checked definition
in the same translation unit; external/indirect calls and recursion without
a proof are rejected as unsupported. The bounded tree walk retains the
actual statement and expression source points and stops fail-closed if its
node budget is exhausted.

The current admitted subset uses ordinary int, unsigned int and bool values,
scalar parameters and automatic scalar storage, structured conditions,
comparisons/logical expressions, simple local assignment and direct checked
calls. Unknown types, conversions, effects and potentially undefined
arithmetic do not acquire safety merely from a successful C++ parse.
The independent LowIR initialization obligation is required for scalar
reads, including paths that start with an uninitialized local declaration.
This structural check never treats that declaration alone as proof of UB or
as proof of initialization.

The readonly direct const reference to an existing immutable automatic scalar
is the only admitted local reference binding in this slice. Actual return
type, native reference conversion and resolved object identity distinguish
a by-value read from returning a reference. Direct local/parameter values,
local alias origins and temporary reference materializations that escape by
return are rejected with CX2004 at the actual return operand. An unresolved
reference origin, reference parameter contract, external object or later
unsupported expression stays unsupported, not a falsely safe result.
No raw pointers, calls with unknown effects, or unproven general reference
propagation are admitted. Ordinary C++ remains separate.

The direct typed AST unit invokes native parser and semantic analysis on
independent actual C++ source files. The public-driver fixture invokes native
backend CPU and Strict with its own structured policy report. Ordinary
native and Strict positives really link and execute ELF; every lifetime,
unknown scope, unsupported arithmetic/call and uninitialized negative
remains compile-only with exact source diagnostics and no output executable.
The report identifies this as native-scalar-scope-v1 and fullStrict:false.
No Hosted compiler or external compiler safety report is used as evidence
for this Native scope.

The structural admission also requires a sufficient terminal return proof
for nonvoid functions other than the actual global C++ main. A compound's
last statement must return, or all live branches of its last selection must
return. More complex paths are conservatively unsupported rather than
silently allowing a nonvoid fall-through; a separate negative exercises
that actual gap. Implicit scalar conversions in the admitted set are
limited to identity, integral promotion and arithmetic-to-bool, without
guessing that arbitrary signed/unsigned value conversions are safe.

The first actual native driver admission revealed compiler-generated builtin
prelude declarations in the same parsed unit. Their immutable physical
source-manager builtin_begin/builtin_end range identifies exactly that
compiler-owned image; the scope walk excludes only declarations within that
range, not text with a special filename or all system headers. A real
negative #line names the user's global declaration "<built-in>"; because
its location remains outside the physical range it must still be rejected.

## Actual current native result

The exact native typed parser/semantic direct unit passed all 13 independent
real sources. The public native driver accepted the same-unit namespace-alias
call and local scalar scope positive, emitted an ELF object under Strict, and
used the internal native linker to execute it with exit 0. Its actual
policy is native-scalar-scope-v1, fullStrict false; the summary reports
two checked and initialized functions, two initialization partitions, and
zero errors or unsafe operations. The test uses the supported one-source
Strict compile-only admission followed by an ordinary native object-only
link; the initial combined source-to-executable attempt was explicitly
rejected by the driver and retained.

Four actual native typed escapes (direct automatic, local const alias,
temporary reference materialization and by-value parameter) produce CX2004
at the return operands (4:12, 5:12, 3:12, 3:12). Unknown reference results,
arithmetic, external and recursive calls, nonvoid fallthrough, and the
user #line builtin-name spoof are independently rejected with CXN0001.
The actual uninitialized read produces CXN1003 at 4:12 through the separate
LowIR initialization proof. Negative sources are compiled only and do
not produce an executable. Both ordinary safe scalar programs really run
native ELF, including the readonly-local reference source. The latter
passes the typed AST scope, but Strict still fails closed at 4:5 because
the independent LowIR initialization coverage cannot establish address-taken
alias effects. This is retained as a current coverage gap, not a second
Strict success. Public fixtures cover one genuine Strict success and
twelve genuine rejection/unsupported outcomes; no aggregate, template
library, arbitrary aliases or whole Native Strict acceptance is asserted.
