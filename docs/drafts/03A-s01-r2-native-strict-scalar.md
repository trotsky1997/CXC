# S01-r2 Native-first Strict initial scalar safety envelope (draft)

This is the first deliberately closed Native safety proof, not complete C++
Strict. It consumes the real native typed semantic graph: direct concrete
same-TU function definitions and calls, plain `int`, `unsigned int`, `bool`
and `void` return, automatic local scalar declarations, top-level assignment statements,
comparison, ordinary if/else and compound scopes. The only admitted
arithmetic is built-in signed 32-bit addition of two Native typed
nonnegative integer literals, both in range and with the sum proven
in range before emitting any arithmetic. Semantic literal facts carry
values independently of source spelling. All other arithmetic remains
unsupported, including signed increment/decrement/negation, division and
remainder (zero and INT_MIN/-1 risks), shifts, multiplication, and addition
without a proof. A nonvoid function needs
sufficient structural return coverage (except standard fallthrough `main`).
No indirect or external calls, recursion, global state, pointer/reference
operations, unknown arithmetic/conversions, nontrivial objects, or loops
are admitted by this initial envelope. Nested assignment is also declined,
so unspecified relative operand order cannot admit unsequenced modifications. These are unsupported, not evidence
that every such C++ program is unsafe. Later stages expand actual coverage.

A separate native LowIR control-flow initialization proof is compulsory;
straight-line and both-arm assignment are safe, but any reachable read
without initial value causes CXN1003 at the source read. Unsupported facts
produce CXN0001. Compiler-owned prelude declarations use an immutable
physical source-manager interval, never a presumed filename which a user
can spoof with `#line`. Proof failure does not emit an object. User
reports distinguish bounded scope from full Strict (`fullStrict: false`).

The independent direct unit builds the original S01 parser and real typed
analysis, testing the admission rule separately from CFG initialization.
The actual Native CLI fixture checks real object production, independent
report identity and counts, native object link/run for admitted programs,
and exact source-line and column, diagnostic code and unsupported distinction in rejected object attempts.
No negative example is executed, no hosted fallback is allowed, and the
later readonly alias / aggregate / lifetime rules are not included here.

Language anchors: https://eel.is/c++draft/dcl.init and
https://eel.is/c++draft/stmt.return and https://eel.is/c++draft/basic.life .
Initial matching Native compiler: 14/14 direct typed-semantic and 14/14
independent public CLI cases passed before the arithmetic extension. Three
admitted programs produced real ELF objects, linked through CXC's Native
driver, and executed with exit 0. Both-arm initialization checked two definitions;
the direct call checked two actual definitions. Eleven rejected compilation
attempts produced no objects with the exact expected diagnostic code,
source line and column, and unsupported distinction. In particular,
straight-line uninitialized read is CXN1003 at 4:12, branch-dependent read
at 5:12 (both actual initialization diagnostics, not unsupported), the
unsequenced modification expression is CXN0001 at 4:13, and the user
`#line` spoof is CXN0001 at presumed 17:1, not an exempt builtin. Readonly
reference binding is explicitly unsupported at 4:5 in this envelope.
No aggregate, alias-lifetime, or full Strict coverage is implied.

Final matching Native release compiler: 17/17 direct unit cases and 17/17
actual public CLI cases passed. Five admitted programs produced ELF
objects, linked and executed with the Native driver. Four returned 0;
`safe-addition` checked `2147483647 + 0` and executed with exit 42 from
`41 + 1`. Twelve rejected object compilations emitted no object and had
matching source-point diagnostics. The grouped hazards cover nine distinct
actual source points: increment, decrement, signed negation, division,
remainder, both shifts, multiplication, and `2147483647 + 1`. All nine
were rejected with unsupported CXN0001, as were the unsequenced assignment
expressions in a separate fixture. No negative was executed. The actual
straight-line and branch-dependent initialization findings remained
CXN1003, independently reported as non-unsupported. This is a safe,
explicitly bounded arithmetic proof, not a general numeric analysis.
