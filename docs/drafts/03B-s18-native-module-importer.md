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
build. Measured observations will follow.

References: [module import declarations](https://eel.is/c++draft/module.import),
[reachability](https://eel.is/c++draft/module.reach),
[general name lookup](https://eel.is/c++draft/basic.lookup.general),
[module exports](https://eel.is/c++draft/module.interface),
[C language linkage](https://eel.is/c++draft/dcl.link).
