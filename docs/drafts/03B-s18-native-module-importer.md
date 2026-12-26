# Stage 18: Native typed primary-module import policy (draft)

This is a bounded, ordinary Native consumer of the S17 explicit C-linkage
scalar interface format. It is not a general C++ BMI implementation, a
source/header substitute, or an interprocedural Strict safety certificate.

* The importer must actually parse an import declaration before using any
  exported name. The driver binds each declared module to its exact,
  validated binary interface. A matching Linux x86-64 target, format and
  selected C++ edition are necessary. Private provider definitions are not
  present in the import declarations; no source text is reconstructed.
* Native semantic analysis introduces actual fixed scalar function types and
  external C-linkage declarations into the consumer's semantic graph. The
  post-analysis policy requires an exact exported name/symbol,
  nondefined concrete function entity, canonical type identity,
  actual noexcept representation and actual global lookup entry containing the
  original unique visible binding. An added global redeclaration, conflicting
  overload/type or local definition cannot inherit the imported identity.
  Ordinary lexical local shadowing is not an imported call.
* Each observed selected direct call must use the actual pre-seeded entity
  and direct identifier AST, match the canonical result type, fixed
  parameter count and the actual selected argument conversion destination
  and result. The call type checks are ABI identity, not an assertion of
  numerical safety or the contents of arbitrary external code.
  Unsupported non-direct/address uses and unknown effects fail closed at the
  relevant current boundary.
* The proof is bounded to 4,096 imported records, 64 parameters per record,
  and 65,536 observed direct call events. Each admitted record is checked
  once, each selected call once, and unique actual call symbols are retained
  for the physical object boundary. No quadratic scan of name lists or
  repeated type reconstruction. The scope reports actual
  typedBindings, typedSignatureChecks, visibleBindingChecks and importedCalls;
  zero calls is legitimate for unused imported declarations.
* A prior S17 provider checked its own body, but an input BMI v1 conveys only
  the public signature, not cross-object executable provenance or transferable
  runtime safety. The current Strict importer therefore explicitly rejects
  rather than relabeling ordinary imported code as Strict safe. S19/S20
  orchestration/external-effect proofs remain separate.

The independent direct test obtains real provider typed records from the S17
source and actual BMI writer/reader. It checks the importer against real
semantic entities, including controlled result/parameter/binding/call fact
mismatches without executing any rejected input. The separate public CLI test
compiles the provider, actually imports and calls all four public declarations,
and links/runs the actual result 42 via CXC's internal Native linker. Lexical
shadowing has zero actual imported call checks; private names, invalid
arguments, conflicting declarations, unsupported indirect address use, late
imports and Strict requests are controlled negative cases and publish no usable
object or facts. Implementation, tests and this draft precede the shared S18
build.

## Actual observations (exact final S18 native compiler)

* Direct semantic unit: **16/16**, wall 7.092 s. Real provider-derived
  decoded records, four canonical imported bindings and four selected call
  identities; controlled result/parameter/duplicate binding and mismatched
  selected call facts rejected without returning a partial accepted plan.
* Independent public route: **18/18**, wall 0.120 s. Actual S17 provider
  generated 728-byte BMI and 3776-byte ELF with four public function
  records and two private source definitions. The actual importer generated
  a 1208-byte independently verified ELF object; one explicit request, one
  loaded BMI, zero reuses, four records, four typed bindings, seven typed
  signature checks, four visible binding checks, four selected imported
  calls, four actual lowered imported symbols. The actual CXC internal
  linker linked this imported object with its actual provider object and
  the program returned 42. No textual declaration substitute was used.
* Lexically shadowed case: actual 824-byte verified object; four declared
  bindings and seven signature checks, zero imported calls and zero
  lowered/imported symbols; separately linked without the provider
  object and returned 42. Both report ordinary Native with explicitly
  unproved body safety, not Strict acceptance.
* Eleven public negatives exit 1 and publish no object/facts/safety
  artifact: explicit Strict imported body request; both private names
  (2:21 undeclared function); wrong arity and wrong argument (2:21 no
  viable function); redeclaration (2:16), redefinition (2:12) and
  conflicting overload (2:1); imported address use (3:15); nonprefix
  import after an ordinary declaration (actual generic module-syntax
  refusal at first source token 1:1, not falsely claimed to be a
  precise import location); and a distinct true prefix followed by
  declaration then late import (3:1 actual precise prefix-order
  diagnostic). No negative artifact was executed.
* Actual first compile failure was a missing complete expression-facts
  include, corrected only by the required header. First actual public
  importer failed closed at the physical typed-symbol gate after a
  successful provider. The shared producer owner corrected the physical
  declaration join and relinked; that initial failure and the first
  no-prefix line assertion failure are preserved. The final test records
  both no-prefix and precise prefix-late diagnostic contracts rather
  than weakening any production check.
* Affected actual S17 public provider **17/17**, module AST and Native
  P1689 six requests/five output alias protections, actual P1689
  attributes and malformed rejections, inherited public Native Strict
  **171/171** all pass (combined wall 4.167 s). No new cross-procedure
  safety claim, Hosted compiler or unrelated performance baseline.

References: [module import declarations](https://eel.is/c++draft/module.import),
[reachability](https://eel.is/c++draft/module.reach),
[general name lookup](https://eel.is/c++draft/basic.lookup.general),
[module exports](https://eel.is/c++draft/module.interface),
[C language linkage](https://eel.is/c++draft/dcl.link).
