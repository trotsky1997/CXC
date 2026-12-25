# S07 Native actual evaluator scalar value proof (draft)

This stage retains S01–S06's scalar runtime arithmetic and conversion,
lexical readonly borrow, type and selected entity, template instance and
constraint/specialization proof. `constexpr` is not proof of a safe
runtime function; every runtime-capable function body and ordinary call
still needs those earlier obligations. A marked function containing
unproved signed arithmetic is not admitted merely because one known
constant call can evaluate successfully.

For an automatic `constexpr` scalar local, Native semantic analysis must
actually publish `VariableEntity::constant == ConstantState::Value` and a
value whose canonical type and normalized bit representation agree with
the admitted `int`, `unsigned int` or `bool` destination. Native lowering
materializes that actual scalar value and does not execute its initializer
at runtime. Only in this individually proved initializer does Strict
admit the existing concrete scalar arithmetic shape (including multiply,
division, shifts or negation) from the successful bounded evaluator; this
is not permission for those unknown operations in a runtime body. The
typed expression/lexical/selected-conversion rules and independent CFG
initialization remain. Actual root direct constexpr calls additionally
require a sparse Native evaluator witness with the actual selected
function, stable typed bits and matching result. A witnessed successful
scalar call may be observed in an initializer; a runtime-capable call is
not assigned a constant result or counted merely because a constexpr
function declaration or some evaluation exists.

An ordinary same-TU concrete scalar `consteval` function is a compile-only
source definition, not an emitted runtime CFG. Native must actually have
successfully evaluated the selected direct call and recorded `kImmediateValue`
with a real scalar `ConstValue`, and the actual stable call witness must
match the selected entity and result bits. The exact complete typed scalar
argument/result signature and selected conversions must agree, without
hidden default arguments. The evaluated invocation's result is proof of
that invocation, not a generic function-body or termination promise; its
root compiler result is materialized rather than emitting the body's
runtime arithmetic. Native's actual bounded evaluator rejects erroneous
immediate calls, uninitialized reads, overflow, zero division or recursive
nontermination. No arbitrary constexpr template/aggregate or other
future-stage proof is added.

The bounded public report scope is `native-constant-scope-v1`,
`fullStrict:false`. `constantValueChecks` counts validated materialized
constexpr scalar locals and actual immediate scalar result records;
`constantCallChecks` counts actual stable selected concrete evaluator call
witnesses validated by this scope (not entire interpreter work). A variable
and the immediate result supplying it are distinct materialized records;
no evaluator is called again. Producer's actual evaluation steps, call
build/reuse and witness telemetry is separate from these safety counters.
An absent or unstable recorded witness cannot prove a deterministic call.

The independent direct Native typed unit and actual public Native CLI
probe materialized scalar arithmetic, stable constexpr selected calls,
repeated known values, actual parameterized immediate arithmetic and
nested immediate calls, negative scalar value representation, runtime
constexpr calls that have no blanket proof, and a deliberately unproved
runtime-capable constexpr body despite its successful known input. Native
frontend negatives cover runtime immediate call, signed overflow, zero
division, uninitialized constant-expression read, recursive immediate
failure, nonconstant initializer; unsupported non-scalar immediate
signature is a scope refusal. Retain all 84 inherited cases. Positive
programs must generate actual ELF, link and run; rejected programs
publish no object or accepted report and never execute. The first actual source proof succeeded but public object compilation
of a constexpr-initializer-only function exposed a real coverage error:
two source-checked functions and only one runtime function emitted. The
old driver equated these counts, falsely rejecting a proved constant.
The final driver reconciles actual checked semantic function identities
and actual emitted runtime bodies, including the witnessed non-emitted
constexpr-only definition, and requires every emitted body's independent
initialization proof. The source count remains distinct; no CFG or
initialization count is fabricated. The runtime-capable constexpr body
with unproved signed addition still rejects even when one constant call
was successfully evaluated. A source fixture's immediate-call line was
corrected from an initial line miscount to the observed exact source
point; all six new frontend failure assertions then check actual columns
and messages in addition to the line.

Final exact matching Native compiler: all **99/99** direct typed unit
and **99/99** independent actual public CLI cases passed. Thirty-eight
legal programs generated actual ELF, linked and ran natively; 61 rejected
programs produced no object or accepted report. Actual materialized
value / witnessed call work counts for the seven current admitted
fixtures were: compile-only constexpr multiply 1/0; direct constexpr
call 1/1; repeated known value 2/2; actual consteval parameter addition
1/1; nested immediate 2/1; sign-extended negative scalar constant 1/0;
ordinary runtime constexpr call 0/0. The constexpr-only direct and
repeated cases each reported two source functions checked, one actual
runtime emitted/initialized function, one constant-only function.
The runtime constexpr call reported two source, two runtime/initialized,
zero constant-only functions. The compile-only immediate call reported
one actual runtime main and one witnessed value/call, not a fabricated
consteval runtime body. Unknown runtime-capable `x+1` still rejected
CXN0001 at 3:12 despite one actual successful constant value and call
witness. Non-scalar immediate signature rejected at 2:1.

Actual Native frontend diagnostics (not invented Strict codes): runtime
immediate invocation 5:12 and recursive immediate invocation 3:21 are
not constant expressions; overflow and divide-by-zero each reported an
undefined arithmetic result at 3:25; uninitialized constant read at
4:12; nonconstant runtime initializer at 4:23. No negative input ran.
The separate actual producer evaluator unit recorded 6 witnessed call
observations across 5 sites, 51 logical/executed steps, zero replayed
steps and depth 2 on its own source workload, including unstable repeat
and skipped/runtime no-witness checks. Those are not whole-scope CLI
step counts and do not imply an estimated speedup.

Measured actual final private direct-unit compile/link/run wall 5.560 s
(4.229 user, 1.299 system); public Native CLI compile/link/run/reject
workload wall 2.619 s (1.875 user, 0.760 system). Shared build records:
initial missing-definition include compile failure 4 attempted CXX units,
5580.515 ms; resumed same build 165 affected CXX units, 153481.149 ms;
actual required emitted-function coverage correction 72 affected CXX
units, 78025.805 ms. Original first-run failure and exact successful
final evidence were retained separately. No extra compile or synthetic
benchmark was added for these measurements.

Language anchors: https://eel.is/c++draft/dcl.constexpr ,
https://eel.is/c++draft/expr.const , https://eel.is/c++draft/expr.const.imm .
