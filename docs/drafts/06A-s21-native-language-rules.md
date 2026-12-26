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
the unique shared S21 CXC build. Measured observations follow.

References: actual existing `sdk/tests/safety.py`,
`sdk/gcc/cxc-safety-flow.inc`, `sdk/gcc/cxc-safety-ops.inc`,
[reference initialization](https://eel.is/c++draft/dcl.init.ref),
[object lifetime](https://eel.is/c++draft/basic.life),
[integer expressions](https://eel.is/c++draft/expr.pre),
[division](https://eel.is/c++draft/expr.mul),
[shift rules](https://eel.is/c++draft/expr.shift).
