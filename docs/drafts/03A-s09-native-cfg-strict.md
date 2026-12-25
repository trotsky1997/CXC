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
