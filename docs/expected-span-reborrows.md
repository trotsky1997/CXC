# Mutable span payloads in expected

Strict can establish one child reborrow carried by an actual SDK
`std::expected<std::span<T>, E>` value when the span is mutable and `E` is
a borrow-free enum with a fixed underlying type. This extends the direct
span rule in [strict-reborrows.md](strict-reborrows.md). It does not apply
the capability to arbitrary expected payloads, owning File/Model results,
custom wrappers, constructors or factories.

The checked function must have a complete typed source body and a CFG with
no reachable finite normal fall-off. Every engaged success return must use
the actual selected SDK value constructor with the exact span payload
type, forwarding the same precise stable parameter or span field. Every
error return must select the error alternative from a directly constructed
actual SDK `unexpected<E>` with exactly that fixed enum. A copy, conversion,
tag constructor, global/owned mixed source, or unknown return does not
establish this postcondition. A distinct empty success span is not treated
as an error alternative.

The two alternatives are classified using the existing typed constructor
selection plus exact SDK declaration origins and parameter/argument types.
No user class spelling, signature, namespace or may-return source set
substitutes for that proof. Error paths stay present in the proof. At least
one proven success source is necessary; an error-only function creates no
parent/child edge.

SDK value construction can bind a reference to a compiler-materialized
span temporary. The proof recognizes only an actual span TARGET_EXPR in
that selected value argument and walks its entire initializer. It does not
mistake the address of a temporary returned by value for an escaping
address of its receiver. Subview argument side effects and ordinary address
escapes are still inspected.

The child's exclusive payload obligation is recorded with the proven
source and the current parent binding family. It does not depend on the
shallow mutability of expected itself. Parent suspension, NLL recovery,
root lifetimes, sibling conflicts and independent aliases remain in force.
The proof says nothing about `has_value()`: successful and error returns
join to unknown engagement. Access through `operator*` still requires the
existing dominating presence check and reports CX2005 without one.
Computed receivers are evaluated before their enclosing member call, so
accessing an expected span through `(*child)[index]` cannot skip that check.

Wrapper assignment and copy/move/converting transfers are deliberately
unsupported in this first slice and are rejected with CX2011. This includes
named wrapper initialization from another wrapper and GNU's trivial-copy
lowering. For the latter, GNU retains the genuine wrapper pointer type in
the MEM_REF address/alias operands even when the copy expression itself is
a byte array excluding tail padding. The guard uses those typed operands;
it does not infer identity from byte counts, member names or source text.
Unknown transfers cannot erase roots and then obtain a capability. A
direct return of a result borrowing local backing still reports CX2004.

```sh
python sdk/tests/expected_span_reborrow.py --cxc /path/to/sdk/bin/cxc \
  --work /new/private/test-area --json /path/to/report.json
```

The hosted selector is `--match '^driver/expected-span-reborrow$'`.
The two valid consumers cover scoped and nonlexical child lifetimes; the
scoped program also takes the error branch and checks the real enum error.
One consumer also runs with all six experimental C++29 options. Optional
`--baseline-cxc` retains a single old-frontend CX2008 observation. Rejection
controls are compile-only, and the report distinguishes unproven source or
transfer boundaries from ownership, lifetime and unchecked-presence rules.
Legitimate mixed-source or converting C++ programs are not labelled UB.

This is a Linux private incremental frontend capability. Only decl.o is
rebuilt and the frontend is relinked with the pinned combined engine inputs;
the 16 patches and 18 fragments retain normal preparation and generation
identity. No Arena, arbitrary nullable carrier, nested child, disjoint
allocation, Windows, whole-engine, bootstrap, performance or release
acceptance is claimed. Prior SDKs, source snapshots and red evidence remain
unchanged.
