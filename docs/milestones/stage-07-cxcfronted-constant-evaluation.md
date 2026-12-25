# S07: Native constant evaluation and immediate calls

The Native typed constant interpreter and existing argument-keyed,
per-evaluation memo remain the evaluator. The cache may reuse successful
pure scalar call values only; argument evaluation and logical work/depth
charges remain actual obligations on cache hits. Mutable or reference
effects and failed/unknown evaluations are not generalized from a
successful value. There is no Host evaluation.

S07 records real direct selected scalar successful invocation witnesses
in the semantic graph. The stored function identity, canonical result
type and result bits are from actual evaluated invocation. Conflicting
observations mark a site unstable, and an omitted or unobserved site
is not proof. A witness is not a blanket runtime constant replacement.
Strict requires actual successful enclosing constexpr initialization or
an actual published immediate value, concrete selected source identity,
and the prior runtime proof for ordinary emitted constexpr function
bodies. Consteval-only definitions do not count as emitted runtime
CFG proofs. Runtime unknowns fail closed. The current report scope
`native-constant-scope-v1` adds actual `constantValueChecks` and
`constantCallChecks` with `fullStrict:false` unchanged.

Actual semantic and Native compile stats distinguish evaluations and
interpreter runs, logical budget steps, executed nonmemo charge,
memo replay charge and forced storage-budget charge. Additional fields
record actual body requests/executions, eligible memo requests/hits/
misses and saturation, maximum successful real/charged call depth,
real budget rejections, and scalar proof sites/observations. The
configured `-fconstexpr-ops-limit=N` reaches the same real evaluator
from the public semantic dump as well as ordinary Native compile.
No duplicate evaluator or forced Host classification is used.

Language anchors: [expr.const](https://eel.is/c++draft/expr.const),
[dcl.constexpr](https://eel.is/c++draft/dcl.constexpr). Required constant
contexts reject undefined arithmetic, a runtime immediate argument,
or a budget exhausted by either interpreted or memo-replayed work.

Actual gates: direct typed witness/identity and no-witness runtime/
short-circuit distinction; public positive and failed evaluation output
transactions; existing scalar PA16/19 reference subset and original
memo regression; independent actual cache/depth/work and phase/elapsed
trace; actual Native Strict accepted/rejected executable paths.
Record necessary actual shared build elapsed/time, without inventing a
speedup baseline. Later class runtime/layout and S08 features are not
included in this stage.

## Exact source and runtime coverage

The first actual run rejected two valid sources: two checked typed bodies,
one emitted runtime body. Materializing a local constant may leave the inline
constexpr function un-emitted. Counting it as a runtime CFG proof would be
wrong. The actual lowerer now records the originating FunctionEntity and
physical Program::functions index at source-definition completion. The
driver reconciles these identities while the semantic graph lives, including
actual successful constant-call witnesses for checked, omitted constexpr
definitions. Unwitnessed omitted bodies still fail closed. Any emitted body
without a checked identity, or incomplete LowIR initialization coverage,
remains rejection. sourceFunctionsChecked, constantOnlyFunctions and
functions distinguish the actual source checks, witnessed compile-only
definitions and actual emitted runtime bodies. The mixed-runtime example
still requires both LowIR proofs; source counts are not inflated.
The separate direct report unit and public
native_constant_runtime_coverage_cli.py exercise accepted constexpr-only,
mixed and omitted-without-witness cases, actual ELF/internal link and run.

## Actual results
The initial actual dependency build had one missing semantic graph include
(4 C++ units, 5,580.515 ms, not a pass); the corrected resume built 165
affected C++ units in 153,481.149 ms and linked. The selected original
PA16/19 cases were 8/8 in 265 ms and the original memo suite 9/9 in 55 ms.
The actual direct semantic graph unit recorded 6 observations at 5 sites,
51 logical and physically interpreted steps, no recycled step charge and
depth 2. This confirms unstable repeated observations and no witness for
skipped/runtime calls. Public semantic output transaction passed actual
undefined-overflow and division-by-zero at 1:21, runtime immediate at
2:27, and configured work budget at 1:43. Failed semantic outputs were
not published or replaced. The initial test expected a different diagnostic
word; the actual generic undefined-arithmetic wording is now asserted at
the exact source position, without changing the implementation.

The independent workload passed all seven cases. Repeating 1,024 eligible
calls had 1,020 hits, four bodies stored, five physical bodies executed,
23,576 logical steps = 17,456 executed + 6,120 replayed. The recurrence
and mutable-argument case had 831,144 logical steps = 564 executed +
830,580 charged on cache reuse. The 6,001 requests reached the 4,096
entry capacity (1,905 un-stored results). Real depth and configured step
limits rejected the respective sources at 2:50 and 1:48. Existing work
re-use was demonstrated; no speculative cache change or unrelated timing
baseline. See the independent trace draft for elapsed times and limits.

The source/runtime coverage report unit passed. The one actual corrective
dependency build compiled 72 affected C++ units and linked both entry
points in 78,025.805 ms. The independent exact runtime fixture passed 3/3:
source/runtime/initialized/constant-only 2/1/1/1 for compile-only use,
2/2/2/0 for mixed runtime use; both actual ELF objects linked through
CXC's internal linker and ran with exit 42. The unwitnessed omitted
constexpr source was rejected at 1:23 (CXN0001) without an object.
Actual compiler command times measured 14.107 ms and 5.341 ms for the
accepted examples, 4.803 ms for the rejection; these are observations,
not a comparative speed baseline.

The final shared compiler passed all 99 direct typed unit cases and
99 public Native Strict cases (38 actual compilations/internal links/
executions and 61 rejections). Direct link+unit wall time 5.560 s,
CLI wall time 2.619 s. The constexpr-only and repeated-value cases
correctly distinguished source/runtime/initialized/constant-only
2/1/1/1; the actual runtime constexpr case retained 2/2/2/0.
An unsafe runtime-capable constexpr arithmetic body failed closed even
when a successful compile-time call witness was present, at 3:12.
Actual six native semantic rejections retained their respective precise
source points/messages. No full Strict or subsequent language feature
claim is made.
