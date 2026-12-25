# S09 Native typed control-flow Strict policy (draft)

Scope `native-cfg-scope-v1` is deliberately closed and finite;
`fullStrict:false` remains accurate. Actual runtime entity/body mapping
and per-body LowIR definite initialization are mandatory. Previous
S01–S08 signed arithmetic, canonical types, conversion, readonly borrow,
concrete template/constraint, constant and language-edition admission
rules still apply. An ordinary syntactically valid CFG is not itself
a safety proof.

Admitted counted loops have a *typed* automatic writable signed
32-bit integer induction variable, one actual local initialization
from the representable integer literal zero, an actual same-entity
builtin less-than comparison against a nonnegative representable
integer literal, and one builtin prefix increment of that identical
entity. Bound <= 2^20; source-scope proof charges the product of active
nested bounds once per loop, with a per-function aggregate limit of
2^20; the zero-trip body remains conservatively checked at cost one.
This is an intraprocedural loop proof bound, not total runtime or
a wall-clock claim. No general signed arithmetic or data-dependent
bound proof is introduced. Body assignment to the induction entity
is rejected. Mutable or escaping borrow and arbitrary external call
restrictions remain, so an unseen alias cannot change the induction
state. A different shadow binding is not the same entity.
No general repeated-local lifetime claim: the current physical-slot LowIR has no explicit lifetime-start reset. Every scalar declared inside an active loop must have an actual initializer on each new lifetime; otherwise Strict rejects rather than reuse an older physical slot value. An initialized loop local is admitted through its real store and CFG proof. Outer-scope possibly-uninitialized values still use the real merge.
The actual increment is safe in 0..bound and is not a general
permission for ++ outside that verified loop transition.

`while(false)` has zero trips and `do ... while(false)` one trip;
condition must have an actual typed bool false literal. Even unreachable
statements remain checked. Other while/do conditions, unproved
for forms, unsupported switch/range control, arbitrary goto and
unproved arithmetic fail closed. The formerly unsupported safe
false-while regression now exercises this explicit supported scope.

The active loop stack and identity set track only successfully proved
loop objects. Unnamed break/continue requires an active loop; a C++29
named transfer requires the real prior semantic JumpStmt target to name
one of those active loop identities. No spelling-based destination or
generic goto admission. Normal and named continues to a counted loop
execute its iteration step, so its bound remains intact. Lifetime scopes
are entered/exited through the same iterative source traversal.

`loopProofChecks` and `controlTransferChecks` count actual admitted
typed sites. One finite induction proof and constant-time active-target
identity membership per visited loop/transfer, not repeated loop-body
execution or a second frontend pass. Actual LowIR definite initialization
must prove the zero-trip/exit/continue/break merge; failing fixed-point
or unsupported memory is rejection. No use of Hosted or general
class/aggregate runtime proof (S10+).

Reference: [stmt.for](https://eel.is/c++draft/stmt.for),
[stmt.cont](https://eel.is/c++draft/stmt.cont),
[stmt.iter](https://eel.is/c++draft/stmt.iter),
[P3568R4](https://open-std.org/JTC1/SC22/WG21/docs/papers/2026/p3568r4.html).
Scope test source: `dev/tests/native_strict_scope_unit.cpp`,
`dev/tests/native_strict_scope_cli.py`, prefix `cfg-`.
Lawful finite counted/do/named transfer execute expected Native ELF
result; uninitialized loop exit, unproved iteration, mutation, alias,
unsound arithmetic, budget excess and arbitrary goto must never execute
or publish accepted output. Exact actual receipt and timing pending
the sole shared compiler build.

## Initial exact S09 receipt

Real shared Native build: 155 affected CXX units, 103132.910ms,
exit 0 (actual CXC/LowIR/cppgm linked), no source-scope correction needed. Direct typed unit 126/126 passed (actual private link+run 6.326s);
independent actual Native CLI 133/133 (3.608s). 50 lawful programs
published actual Native ELF, internally linked and executed with
expected return; 63 Strict rejections and 20 genuine frontend
rejections did not execute and did not publish accepted output.

Initial actual admitted and physically proved control paths:

| Fixture | Expected/run exit | Loop proofs | Transfers | CFG nodes | Edges | Actual node work | Rounds |
|---|---:|---:|---:|---:|---:|---:|---:|
| initialized loop local | 42 | 1 | 0 | 17 | 17 | 170 | 10 |
| counted for + continue | 42 | 1 | 1 | 20 | 21 | 60 | 3 |
| do-once + continue | 42 | 1 | 1 | 7 | 7 | 21 | 3 |
| C++29 actual named outer break/continue | 42 | 2 | 2 | 55 | 60 | 880 | 16 |
| former unsupported zero while | 0 | 1 | 0 | 5 | 4 | 5 | 1 |

Each actual accepted endpoint had one emitted function and one complete
initialization analysis. Named transfer fixture includes independent
wrong-destination sentinel and would return 7 if either inner-loop
transfer were mistaken for the outer destination.

The following initial real fixed-point analyses rejected unsafe outer-scope
reads (CXN1003), not merely syntax or unsupported:

| Fixture | Actual source | CFG nodes | Edges | Node work | Rounds |
|---|---|---:|---:|---:|---:|
| zero-trip initialization | 4:12 | 14 | 14 | 126 | 9 |
| break bypassing assignment | 7:12 | 19 | 20 | 209 | 11 |
| named continue bypassing assignment | 9:12 | 25 | 26 | 450 | 18 |

Actual unproved loop-local repeated lifetime was rejected CXN0001
4:9 (no initializer); induction mutation 3:9; unknown bound 2:5;
nested proof budget 3:9; unproved signed body arithmetic 4:15;
unsafe alias of induction owner 3:9; unproved while 3:5; goto 2:5.
The source unsupported policy rejects before a usable lowered function
or CFG report can be published; actual summary shows zero runtime CFG
counts for these cases. No arbitrary goto, general lifetime reset,
unbounded loops, class/aggregate proof or global runtime estimate is
claimed. Node/edge work and rounds are real producer observations,
not elapsed-time speedups or synthetic estimates.

## Final sparse CPU CFG receipt

An approved current-stage sparse flow worklist preserves actual logical
fixed-point rounds and predicate results while processing only scheduled
nodes rather than all nodes on every round. Final shared exact Native
candidate linked after 152 affected CXX units in 101469.419ms, exit 0.
Same actual scope source, 126/126 direct unit tests and 133/133 public
CLI tests rerun successfully: 50 lawful Native ELF/link/run, 63 Strict
and 20 frontend rejections. Source locations and accepted/rejected
contract unchanged. Actual graph node/edge counts and logical rounds
are unchanged for these current-stage examples.

| Fixture | Initial → final actual node work | Initial → final actual edge work | Logical rounds |
|---|---:|---:|---:|
| initialized loop local | 170 → 26 | 170 → 27 | 10 |
| counted for + continue | 60 → 22 | 63 → 23 | 3 |
| do-once + continue | 21 → 9 | 21 → 10 | 3 |
| named outer transfers | 880 → 72 | 960 → 79 | 16 |
| zero-trip while | 5 → 5 | 4 → 4 | 1 |
| rejected zero-trip uninitialized | 126 → 22 | 126 → 23 | 9 |
| rejected break-uninitialized | 209 → 33 | 220 → 37 | 11 |
| rejected named-continue-uninitialized | 450 → 45 | 468 → 50 | 18 |

Across all 133 corresponding actual observations, summing real producer
counters (frontend failures have no CFG work): node work 6492 → 1303,
edge work 6509 → 1280, logical rounds 441 → 441. Final private direct
unit link+run 6.049s and actual CLI suite 3.268s. Both initial and final
raw receipts retained. These are measured work reductions on identical
actual scope, not a general runtime or wall-clock speedup claim.
