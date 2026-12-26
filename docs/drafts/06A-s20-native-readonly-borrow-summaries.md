# Stage 20 Native group readonly borrow policy (draft)

This is a narrow, actual typed and physical ownership precondition for an
explicit Strict source group, not general pointer, arbitrary cross-TU or
reference-return safety. The existing standalone Native Strict scope retains
its original closed reference functionality and cannot consume an external
summary. The group registry exists only in this invocation and is never
populated from a user JSON/BMI/object assertion.

* A checked concrete function may accept a scalar or an immutable
  `const int&`, `const unsigned int&`, or `const bool&` lvalue
  reference and must return a checked scalar or void. The actual function
  type is interned and the named reference parameter must be a real
  parameter binding of that function's semantic scope, indexed in the
  order used by Native lowering. Every borrow read/argument is checked
  against actual entity and selected conversion identity.
* A direct borrowed argument is a real lvalue of matching type, either an
  admitted automatic immutable scalar with a completed initializer, or
  the actual incoming checked readonly reference parameter. A variable is
  visible during its own initializer but not yet an admitted borrow
  owner. No temporary, mutable loan, local reference chain, class/member,
  pointer arithmetic or hidden conversion is inferred safe. Forwarding
  an incoming readonly parameter imposes the same precondition on the
  actual selected callee. Scalar reads are observed only at selected
  lvalue-to-rvalue conversions, not at arbitrary mentions.
* The prior lexical/typed statement and expression rules still prohibit
  all unchecked writes, escapes, unknown arithmetic and indirect/external
  effects, including arbitrary reference return. Actual return of a local
  or temporary reference retains CX2004; an unsupported input/unknown
  reference-return relation is CXN0001, not fabricated lifetime evidence.
  No recursive call graph proof. The compiler independently checks actual
  lowering, initialization, reference storage/address use, ABI and machine
  closure before a usable object may publish. A source summary alone
  is neither a physical proof nor a guarantee about an externally
  invoked function with arbitrary pointers.
* Same-TU selected direct functions must have actual checked concrete
  bodies. An undefined external call is accepted only if the actual
  in-process previous-source registry matches the same C-linkage entity
  and canonical supported signature; no bypass for source attributes,
  user flags or an unrelated external object. The source check records
  actual runtime caller/callee semantic identities and locations only for
  the group route, and caches each external entity's selected summary
  match, preserving actual reuse counts. Registry/physical group validation
  remains a separate mandatory gate.
* Actual work is bounded by the existing checked-source step limit.
  Each admitted named parameter binding and actual direct loan/forward
  is visited with that limit; group reports actual checked ownership
  functions, parameters, loans/forwarding/read and call edges, not
  assumed counts from written source or extra reanalysis.

The direct unit exercises actual typed source with the in-process group
registry, not a synthetic caller declaration. The independent CLI uses a
real earlier distinct source plus actual consumer, compiles a combined
object, links and executes four lawful group programs; other examples
reject temporary/mutable/self-initializing owners, mutable parameters,
local/unsupported reference returns, recursion, unresolved external
summary and an unproved pointer address use without executing them.
Source, tests and draft precede the shared S20 compiler build. Measured
observations follow.

## Actual final S20 observations

The exact shared final Native compiler and its real object closure passed
the independent typed direct unit **13/13**, wall 6.801 s. Four lawful
source cases had the expected actual summary/parameter/loan/forward/read
counts. Nine distinct rejected source cases retained their actual
Native Strict diagnostics.

Public actual CLI **21/21**, wall 0.152 s: four successful two-source
groups, four actual internal Native links, four executions each returned
42, and nine controlled failures. The earlier distinct provider function
was real; this lane deliberately tests *same-TU* borrower and forwarding
edges within the explicit group and does not relabel them as cross-TU
edges. The in-process external registry and true cross-TU edges have
their separate producer/consumer group tests.

| Actual case | Object bytes | Functions / initialized / ABI | Edges / summary reuse | Borrow params / args / forwards / reads |
|---|---:|---|---|---|
| Direct int | 3272 | 3/3/3 | 1/1 | 1/1/0/1 |
| Forward int | 3632 | 4/4/4 | 2/2 | 2/2/1/1 |
| Repeated int | 3336 | 3/3/3 | 2/2 | 1/2/0/1 |
| Mixed bool/unsigned | 3704 | 4/4/4 | 2/2 | 2/2/0/2 |

All four actual scope receipts explicitly reported
`cxc.native-ownership-facts.v1`, `native-interprocedural-ownership-v1`,
`bodySafety:proved-closed-source`, two translation units, zero cross-unit
edges for these fixtures, actual physical object bytes, actual semantic
function/signature and selected call edges. Borrowed ABI tags were actual
5 for const int&, 6 for const unsigned&, and 7 for const bool&. The real
safety reports had zero errors/unsafe with validated object, ABI and
machine; every checked emitted function was independently initialized
and verified.

Actual controlled diagnostic source points (all exit 1, no new
object/ownership proof, no rejected execution):

* Temporary loan: CXN0001 2:26; mutable owner 4:17; initializer
  self-loan before completion 3:26. They are distinct from an
  existing lawful immutable owner/checked incoming parameter.
* Mutable reference parameter CXN0001 1:1 (additional unproved write,
  read and loan also rejected); actual local reference escape CX2004
  3:12 with current result-signature refusal also present.
* Unsupported reference return from incoming parameter CXN0001 2:12
  (no fabricated CX2004); selected recursive edge CXN0001 2:12;
  unresolved external callee CXN0001 4:12, no checked body or prior
  in-process summary; actual unsupported local address materialization
  CXN0001 2:5.

Affected standalone public Native Strict **171/171**, S19 actual structured
diagnostics **13/13**, prior S17 provider **17/17** and S18 importer
**18/18** passed on the final same compiler (combined wall 3.944 s).
No new product edit was needed after these tests, no external evidence
or unspecified arbitrary pointer/return behavior was admitted.

References: [C++ reference initialization](https://eel.is/c++draft/dcl.init.ref),
[object lifetime](https://eel.is/c++draft/basic.life),
[function calls](https://eel.is/c++draft/expr.call),
[return statements](https://eel.is/c++draft/stmt.return),
[Itanium C++ ABI](https://itanium-cxx-abi.github.io/cxx-abi/abi.html).
