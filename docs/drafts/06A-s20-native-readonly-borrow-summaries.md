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

References: [C++ reference initialization](https://eel.is/c++draft/dcl.init.ref),
[object lifetime](https://eel.is/c++draft/basic.life),
[function calls](https://eel.is/c++draft/expr.call),
[return statements](https://eel.is/c++draft/stmt.return),
[Itanium C++ ABI](https://itanium-cxx-abi.github.io/cxx-abi/abi.html).
