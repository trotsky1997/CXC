# S08 Native language-edition Strict scope (draft)

Scope: `native-language-edition-scope-v1`, `fullStrict:false`.
Actual CXCfronted typed facts and selected runtime bodies only; prior
S01–S07 obligations including initialization, scalar conversions,
borrow origins, template selection, evaluator witness and emitted-CFG
identity remain mandatory. No promise of all C++23, C++26 or C++29.
No fabricated feature-test macros, no hosted fallback. The Strict gate receives the actual selected language edition (not a presumed source string) and checks C++23/26 thresholds independently of frontend rejection.

- C++23 P0849R8: typed `auto(e)` / `auto{e}` scalar decay-copy
  admits exactly one actual typed operand and same unqualified canonical
  int/unsigned int/bool PRValue result with real recorded conversion.
  The usual conversion check handles the original operand once. It must
  still be a tracked read and real CFG initialization must hold. Pointer
  decay, user-defined class copies and unknown casts are not admitted.
- C++23 P2360R0: count selection alias initializer only for the actual
  parser-owned selection-init compound's first declaration and exact
  typed alias binding. Alias scope and canonical selected references
  remain checked. General loops/switch runtime coverage is deferred.
- C++23 consteval-if: the typed function checks the same non-immediate
  branch that Native lowering actually emits (RuntimeThen/RuntimeElse).
  Return coverage for nonvoid functions must hold on that runtime arm;
  no fallback to an immediate-only return. Constant evaluation still
  requires a genuine successful S07 value and actual selected call
  witness. Invalid immediate arithmetic is rejected by the Native
  evaluator; invalid runtime reads and unsafe unproved arithmetic by
  the existing Strict gate. Both arms are semantically analyzed.
- C++26 P2573R2 deleted function reason: count as an inert actual scalar
  declaration only with the typed selected FunctionEntity marked
  deleted and its real diagnostic string, exact matching binding, and
  permitted scalar signature. A call/reference to the deleted function
  is rejected by the real language frontend. No runtime body is
  fabricated or counted. The earlier edition rejects the feature.
- C++29 preview remains explicitly bounded; C++23 scalar operations
  admitted under the actual later edition mode do not imply new C++29
  semantics or permission for unproved loops/object operations.

The actual `editionFeatureChecks` counter reflects encountered proof
sites, not language conformance or extra parsing. Alias recognition uses
existing AST provenance, runtime branch selection uses shared AST
helpers, and scalar-copy operand verification uses existing typed facts
rather than invoking conversion selection again. No new expensive
query, reparse, evaluator replay, benchmark or unrelated optimization.

Normative proposals:
- https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2021/p0849r8.html
- https://open-std.org/JTC1/SC22/WG21/docs/papers/2021/p2360r0.html
- https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2021/p1938r3.html
- https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2024/p2573r2.html

Tests: `dev/tests/native_strict_scope_unit.cpp` and
`dev/tests/native_strict_scope_cli.py`, fixture prefix `edition-`.
Actual legal C++23/26/29 input compiles to Native ELF, links and
executes via CXC. Negative Native edition/semantic/Strict cases never
execute, publish no object and cannot claim accepted. Source positions,
actual proof counters, prior regressions and timings will be recorded
after the sole exact candidate build. No actual test pass claimed yet.

## Actual exact S08 receipt

Final Native executable and matching objects: 111/111 direct typed unit
cases and 118/118 independent CLI observations. The latter contains 45
valid ELF objects, CXC internal links and successful expected executable
results; 53 Strict rejections and 20 frontend rejections. No negative
example was executed or published an accepted object/report.

Actual new positive counters (edition, feature checks, constant call
checks, runtime functions, initialized functions):

| Fixture | Edition | Feature | Const call | Runtime | Init |
|---|---:|---:|---:|---:|---:|
| auto-copy | 23 | 2 | 0 | 1 | 1 |
| alias-init | 23 | 1 | 0 | 1 | 1 |
| if-consteval | 23 | 1 | 1 | 2 | 2 |
| if-not-consteval | 23 | 1 | 1 | 2 | 2 |
| deleted reason | 26 | 1 | 0 | 1 | 1 |
| auto-copy | 26 | 2 | 0 | 1 | 1 |
| auto-copy | 29 | 2 | 0 | 1 | 1 |

All seven new accepted runs returned the actual expected exit 42.
Actual rejected source positions: auto-copy uninitialized CXN1003 3:17;
auto-copy unproved arithmetic CXN0001 3:17; unproved pointer alias
CXN0001 2:9; consteval-if runtime uninitialized CXN1003 3:26; runtime
unproved arithmetic CXN0001 3:19; missing runtime nonvoid return CXN0001
1:1. Immediate-branch divide-by-zero was rejected during constant
evaluation at 2:27 (`an arithmetic operation with an undefined result`).
C++20 auto cast rejected 3:13, alias 3:9, consteval-if 2:5; C++23 deleted
reason rejected 1:26. Actual C++26 reference to the deleted function
rejected 2:21 with `use of a deleted function: not available`.

The first actual candidate incorrectly required a C-only decoded
literal representation for the C++ deleted reason and rejected its
ordinary string at 1:48. The actual first direct-unit and CLI failures
are preserved; earlier four S08 positive and six S08 Strict negative
cases passed before that failure. Corrected parser/sema stores the
actual diagnostic from the C++ literal, and Strict checks the typed
deleted entity's real diagnostic rather than the C-only value pointer.
Final genuine compiler recompile/link in one shared closure (including
edition and lookup fixes): 184 affected CXX units, 173483.717ms, exit 0.
Timed private direct-unit compile/link/run 6.787s; actual final CLI
3.038s. No extra baseline or speed ratio claimed.
