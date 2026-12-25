# S04 Native conversion and selected overload safety envelope (draft)

This stage extends the actual Native scalar Strict scope, retaining the
published S01 literal addition, S02 lexical readonly borrowing and CFG
initialization, and S03 canonical type and selected entity identity
proofs. It consumes the semantic frontend's selected `ExprFacts` and
`Conversion` records, not a reconstruction of written syntax or a second
overload candidate ranking. The current admitted value types remain
`int`, `unsigned int` and `bool`; arbitrary other types, pointers,
user-defined conversions, ellipsis, reference conversions beyond the
existing separate local readonly binding proof, and unknown sequences
are not admitted. No template/constexpr/aggregate feature is introduced.

A concrete standard scalar sequence must have the correct transformation
for its source category, unqualified actual target/result identity, the
expected conversion rank, and no hidden user-defined/ambiguous/object/
array/reference effects. Admitted conversions are identity (including
scalar top-level value qualification), bool-to-int promotion, integer to
bool, bool to unsigned (proven 0/1), and int/unsigned 32-bit conversion
only when the original Native typed literal value is representable in the
destination before conversion. The latter compares actual compiler value
facts against the target's width/range, without text parsing, host signed
arithmetic, wrapping or narrowing. Arbitrary runtime sign conversions,
negative-to-unsigned, unrepresentable constants, and unknown conversion
or arithmetic remain fail-closed CXN0001 rather than incorrectly claiming
all such ordinary C++ inputs are ill-formed.

Every actual scalar initializer, assignment and return must agree with
its destination type after the recorded conversion. A direct call uses
the actual selected concrete checked function definition, exactly matches
each argument's recorded converted value with the actual parameter type,
and requires the complete nonvariadic argument list. The actual operand
sequence is then checked once during traversal. Argument/return identity
is not permission for an unproved conversion. Parenthesized expressions
share their operand's actual `ExprFacts`: only the underlying expression
checks the sequence (and mismatched facts are unsupported). Independent
wrapped/unwrapped fixtures assert equal real sequence count. Reports
advertise `native-conversion-scope-v1` with `fullStrict:false`, existing
counters, `conversionChecks` (actual encountered underlying conversion
records examined) and `selectedCallChecks` (actual selected direct calls
whose complete argument/result type identity matches). The latter does
not pretend the conversion itself was safe; the independent per-expression
sequence and CFG proof remain mandatory. No candidate-reranking or
repeated conversion sequence checks are introduced by Strict.

The direct typed unit and actual Native CLI suite test representable
literals and bool conversion/promotion, selected exact/promotion winners
with distinct executable results, selected call argument conversion,
parenthesized sequence work, unknown sign/narrow/negative/return/call and
assignment conversions, unsupported pointer conversion, frontend list
narrowing and ambiguous overload (ordinary frontend errors remain actual
source diagnostics, not invented Strict codes), and inherited source,
borrow, type, initialization and signed-overflow tests. Safe programs
must produce Native ELF and execute; rejected examples never publish an
object or accepted report and are never executed. Actual final matching Native compiler: 59/59 direct typed-semantic cases
and 59/59 independent public Native CLI cases passed on the first matching
build. Twenty admitted programs generated real ELF, linked and executed
natively (S01 safe addition retained exit 42); 39 rejected programs
produced no object and no accepted report. Actual new conversion/selected
call work counts were: representable literals 21/0, bool and promotion
16/1, three distinct selected overload calls 32/3, literal argument call
8/1, unwrapped 7/0 and three-layer parenthesized 7/0. In the two last
programs the actual semantic sequence count remained exactly seven despite
the additional syntax wrappers. Strict checks the selected sequence,
not every overload candidate. These are actual workload counts, not
performance estimates or claims of unique global conversion records.

The actual runtime signed-to-unsigned call reached one selected concrete
call (three conversion checks) but was rejected at its unproved operand,
CXN0001 at 3:44; selected overload identity was not a bypass. Actual
negative points: unrepresentable unsigned-to-int literal 3:11, unknown
signed-to-unsigned initialization 4:28, negative-to-unsigned 3:25,
unsigned-to-int return 2:42, unsupported pointer conversion 4:16 and
assignment sign conversion 5:15. Native frontend rejected the invalid
list-narrowing at 3:11 and ambiguous overload at 4:21. No negative input
was executed. The inherited lexical borrow, source-first-byte diagnostics,
canonical type/lookup proof, independent initialization and unproved
signed arithmetic gate remained accepted/rejected as before.

Language anchors: https://eel.is/c++draft/conv.lval ,
https://eel.is/c++draft/conv.prom , https://eel.is/c++draft/conv.integral ,
https://eel.is/c++draft/conv.bool , https://eel.is/c++draft/over.match.best ,
https://eel.is/c++draft/dcl.init.list .

Final matching candidate after the narrowly measured common conversion
interner probe-efficiency change: the same independent 59/59 typed unit
and 59/59 public Native CLI passed again. Twenty actual native programs
compiled, linked and ran; 39 actual rejected programs produced no object
or accepted report. The six new positive scope work counts remained
21/0, 16/1, 32/3, 8/1, 7/0 and 7/0 respectively; the original runtime
unproved sign conversion remained rejected after three sequence checks
and one selected call check. The original first-build evidence is retained
separately. No scope policy or test expectation changed for this receipt.
