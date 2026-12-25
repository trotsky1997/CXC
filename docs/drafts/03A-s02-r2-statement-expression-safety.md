# S02-r2 structural expression safety and Strict scope

The released PA5 structure gate remains intact. The assignment-expression
entry is itself right-recursive (assignment, throw, co_yield and the
conditional's assignment operand). Previously it could descend before the
cast-operand guard was reached. This entry now participates in the existing
NestingGuard stack budget and its genuine parser nesting counters. The
language grammar, token boundaries, associativity and existing depth policy
are unchanged. No recursive path is accepted just because no cast operand
has yet appeared.

The direct parser unit checks 64 actual right-linked assignment and co_yield
nodes, original line/column for each node and the recorded grammar nesting.
The independent Linux/WSL public AST fixture uses a bounded process stack,
parses two independently sized finite chains of each construct, and checks
actual AST node counts, reported source bytes, token count and peak grammar
nesting. It then rejects over-budget inputs with a controlled source
diagnostic and no published AST. These are functional operation and resource
contracts, not a timing comparison or optimization claim. No deeply nested
unprotected compiler is deliberately crashed or run as a user program.

The separate Hosted CXX Strict consumer exercises the same current structural
selection boundaries: C++23 consteval syntax, alias init-statements in if,
for and switch, and a noexcept lambda, using ordinary scalar values and no
unsafe annotations. Its actual execution must succeed with compiler policy
mode 1, zero errors, zero unsafe and nonempty function summary.
Two independent compile-only negatives use selection scope: a returned
reference to a local alias-declared owner (CX2004), and mutation while a live
shared alias exists (CX2008). Rejection must point to the specific unsafe
return/write line in that fixture. A header or different source-point failure
does not satisfy the gate. Neither negative is executed. These are scoped
Strict language controls on the matching Hosted compiler, not native typed
overload, template, general constant evaluator or later lowering acceptance.

References: [expr.ass](https://eel.is/c++draft/expr.ass), [expr.yield](https://eel.is/c++draft/expr.yield),
[stmt.if](https://eel.is/c++draft/stmt.if), and the existing compiler
dev/src/support/stack_budget.h physical stack policy.

## Actual release-scope result

The exact S02-based native driver compiled and linked. A separately linked
parser unit constructed both 64-node chains and checked each physical
location and the actual nesting counter, exiting 0. The driver emitted
32- and 96-node assignment/yield trees (four positives, 256 total nodes);
peak grammar nesting was 36 and 100 respectively. On the 2 MiB child-stack
runs, the 16,384-element yield/assignment inputs exited 1 with
“constructs nested too deeply”, at line 2 columns 84063/5685 respectively;
neither output destination existed. Counters include compiler predefinitions:
the initial test incorrectly equated total preprocessed source_bytes with
the fixture's own file size. The corrected trace records both values
separately and leaves the resource rejection unchanged.

Matching Hosted CXX23 Strict actually passed the corrected positive and
both independent negative controls. The positive compiled/linked/executed
0 with policy mode 1, three functions, zero unsafe and zero errors.
The first positive compiled/linked cleanly but its executable exited 2:
a const integral initializer was manifestly constant-evaluated and
correctly selected the immediate branch. The corrected ordinary non-const
automatic initialization measures the runtime branch while retaining the
static_assert for the constant branch; rerun exited 0. The two negative
sources were rejected at their explicit local-return (CX2004) and
shared-owner write (CX2008) sites, and neither negative was executed.
