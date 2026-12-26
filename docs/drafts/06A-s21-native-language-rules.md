# S21 remaining scoped Native Strict language rules (draft)

This is a visible expansion of the current Native scalar/lexical Strict
profile and its actual diagnostics, not a complete ISO C++ safety proof.
The existing native-runtime-scope-v1 remains the base receipt, with new
rulesScope native-language-rules-v1. Module-specific, arbitrary pointer,
container/SDK, asynchronous/resource, general exception and NLL proofs
remain separate. No Hosted or arbitrary external proof substitution.

* A directly written lexical reference may borrow an actual checked
  automatic scalar owner after its actual initializer. Multiple
  shared readonly references are permitted; reading the owner also
  remains legal while shared. Mutation of the owner while a shared
  loan is active is CX2008. A single exclusive mutable reference to a
  mutable owner permits a direct full-width scalar read/write through
  that reference only; a second incompatible loan or owner access
  while exclusive is CX2001. Loan identity uses actual semantic
  entities, not spelling, and release is at its actual lexical scope
  exit. Unknown liveness cannot shorten a lexical loan. This is an
  explicitly conservative lexical rule, not full NLL. New mutable or
  shared-to-mutable local loans in loops, reference chains, temporary
  bindings, field/dynamic aliases, mutable induction aliases and
  unproved local initialization fail closed.
* Actual admitted mutable-reference/owner pairs are passed by semantic
  identity to the existing LowerIR pipeline. The physical obligation
  is exact reference-slot binding to that actual owner's scalar storage,
  full-width direct read/write and independent reaching-initialization
  facts; not a broad permission to store through pointers. The actual
  receipt records shared/exclusive loan checks, lexical ends and
  physical mutable alias writes separately. Prior local/temporary
  return escape CX2004 remains; actual typed builtin raw pointer
  dereference CX1003, other unknown pointer effects still unsupported.
* Native typed scalar builtin i32/u32 arithmetic, division/remainder,
  shifts, bitwise and unary minus/complement are candidates only when
  the actual selected operands/result and conversions match that
  scoped shape. The genuinely known safe literal subcase can be folded;
  definite invalid literals receive CX3004 divisor/overflow-at-min,
  CX3006 shift count, CX3009 signed overflow. Wide arithmetic in the
  checker avoids performing unsafe target arithmetic while proving it.
  Dynamic candidates must pass the independent actual physical CFG
  integer range proof; the proof is not a promise based on typedness
  or a requested optimizer. Unknown divisor, shift count or signed
  arithmetic are separate unsupported CX3005/CX3007/CX3008, not asserted
  definite UB. Candidate functions are carried once by actual entity; actual candidate
  expression identities are retained and joined to real selected LowerIR
  instructions, not guessed from source coordinates.
  Runtime-capable constexpr bodies whose dynamic arithmetic might be
  omitted, new operations in loops, unsupported representations and
  compound/inc/dec operators retain conservative refusal.
* The added actual witnesses are source rule counters and actual finite
  physical initializer/alias/arithmetic checks, not test-derived proof
  or time claims. Previous source-only rejection examples with
  unknown arithmetic now reach real physical proof where appropriate;
  the combined earlier ++/--/overflow source fixture still rejects and
  each other hazard has a separate actual physical-only request.

The independent direct unit obtains all facts from the real Native typed
AST, exhibits canonical owner/loan identities and candidate functions.
Actual public CLI checks each lawful object with internal link and
execution, no negative executable or usable object publication, and
matches both safety-report and structured production-diagnostic rule
IDs and physical source points. Source, tests and this draft precede
the unique shared S21 CXC build.

## Actual final S21 observations

The exact shared final Native compiler passed typed direct **30/30**
(wall 6.614 s) and public **48/48** (wall 0.334 s): nine lawful
compilations with verified ELF/ABI/machine, nine actual CXC internal
links and nine actual executions each returning 42; 21 distinct
source/physical-rejection requests with no rejected ELF or unsafe
execution. Both the safety report and production diagnostic documents
contained the same actual rule IDs/source points.

Actual lexical coverage (object bytes; shared/exclusive/end/physical
alias-write counts): exclusive-release 2448; 0/1/1/1; shared-release
2448; 2/0/2/0; sequential-exclusive 2432; 0/2/2/2. All returned 42 only
after the actual allowed view access and/or lexical scope release.

| Real integer case | Verified object bytes | Functions / checks / proved | Actual work steps / state cells |
|---|---:|---|---|
| Guarded signed add | 2848 | 1/1/1 | 70/21 |
| Local division by 2 | 2392 | 1/1/1 | 15/6 |
| Unsigned addition | 2840 | 1/1/1 | 11/5 |
| Local bounded shift | 2400 | 1/1/1 | 70/21 |
| Local negate | 2368 | 1/2/2 | 12/5 |
| Constant nonzero divisor | 2824 | 1/1/1 | 11/5 |

The local negate has one newly selected dynamic source candidate, but
the actual physical checker observed and proved two operations; this
is actual work, not a count inferred from text. Nine lawful binaries
all had zero errors/unsafe and actual validated object, machine and ABI.

Actual source rejection evidence: overlap CX2001 4:17 (exclusive/exclusive
and shared/exclusive), CX2008 shared mutation 4:5, CX2001 exclusive owner
read 4:12 and write 4:5, unsupported uninitialized owner CXN0001 3:5,
typed raw pointer access CX1003 2:12 (no unsafe capability accepted).
Literal divide zero, shift count and signed overflow actual CX3004,
CX3006 and CX3009 respectively, all at 2:12. Dynamic physical definite
local zero divisor CX3004 4:12; signed-min/-1 CX3004 4:12 (actual
four checks/three proved); local invalid shift CX3006 4:12; local
signed overflow CX3009 4:12. Unknown dynamic division/remainder CX3005,
shift count CX3007, signed add/negate/multiply CX3008, all 2:12 with
unsupported=true, never a fabricated definite UB claim. Other known
violations had unsupported=false.

Actual inherited typed scope **168/168** (6.960 s) and public **171/171**,
S20 public group **21/21**, S19 diagnostics **13/13**, S17 provider
typed **16/16** (7.384 s) and public **17/17**, S18 importer **18/18**.
Two earlier real obsolete assertions retained: the exact original
edition-auto-unsafe fixture `int x=2; return auto(x+1);` now genuinely
passes physical proof 1/1, validated machine/ABI/object and actual
internal execution returns 3; only its historical unsupported
expectation was migrated, not its source. The same prior provider
unknown-arithmetic fixture still rejects, now at actual physical
CX3008 3:12 rather than generic source text; its direct unit verifies
one typed candidate and does not claim physical safety. Combined
increment/decrement/overflow source fixture still rejects, with each
original other dynamic arithmetic hazard separately physically checked
and rejected above. Final provider/importer actual route wall 0.223 s.
No new product change or extra shared compilation was needed for these
test-only migrations. Raw first assertions and actual final receipts
are retained.

References: actual existing `sdk/tests/safety.py`,
`sdk/gcc/cxc-safety-flow.inc`, `sdk/gcc/cxc-safety-ops.inc`,
[reference initialization](https://eel.is/c++draft/dcl.init.ref),
[object lifetime](https://eel.is/c++draft/basic.life),
[integer expressions](https://eel.is/c++draft/expr.pre),
[division](https://eel.is/c++draft/expr.mul),
[shift rules](https://eel.is/c++draft/expr.shift).
