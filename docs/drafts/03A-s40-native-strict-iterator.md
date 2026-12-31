# S40 G1 Strict iterator declarations

A C++29 Linux x86-64 Native translation unit including
`<cx/iterator_core.hpp>` with a constant-returning `main` initially
reported eleven Strict refusals. Five came from empty type tags, two from
the associated types and four from the function definitions. The
maintenance build now accepts this unit and the internal linker produces
an executable that returns 42.

## Declaration boundary

An empty type tag must be a named namespace struct without a body member
or layout request. It may inherit one previously checked public tag in
the same namespace. The declaration cannot introduce virtual bases,
constructors, storage attributes or additional bindings. The semantic
record must have only an unused implicit trivial destructor. The
function-demand walk checks tag and traits identities even in nested
pointer, reference and function types.

The traits family must have a single unconstrained type parameter and
one pointer partial specialization. The primary projects five nested
types from that parameter. The partial must bind the same five aliases
in the same order. The checker verifies a signed Linux pointer difference
from an unevaluated subtraction of two null character pointers, the
checked cv-removal transform, a pointer, a mutable reference and the
end of the four-level public tag chain. Names are obtained from the
bindings. Both templates count once as alias-bearing declarations.

The existing bounded specialization audit inspects the actual cache
once per translation unit. It can reconcile an incomplete dependent
specialization on a bare type parameter, and a complete type-only
`char*` specialization with all five concrete aliases, no layout and no
active member. These are the two forms recorded when the real header
is included. Other pointer cases, layout, explicit instantiations,
member demands and runtime storage remain outside this proof.

## Operations

Each function template requires a matching namespace binding without
additional overloads, a matching semantic function type, an unselected
primary and an exact body. The checker reconciles the template,
parameter and block scopes. It resolves the category predicates through
the checked same-type template and the actual tag chain. The two
optional count arguments must both record the written literal one.

* Forward movement checks the signed displacement types, zero fast
  path, random-access assignment, both bidirectional loops and the
  negative-input trap before forward-only iteration.
* Movement on a copy requires a qualified call to the previously
  verified advance function for that same family and the returned copy.
* Backward movement requires a signed count and the two reversible
  categories. Each loop consumes the signed count without negation.
* Distance checks equal endpoints before subtraction. Its forward loop
  checks the LP64 upper limit before increasing the counter.

A trap must identify the trap operation in the compiler's builtin
registry without a nearer declaration. The checker does not evaluate
dependent operations. Any recorded function selection, even in an
unevaluated address expression, prevents acceptance. No instantiated
operation, live range, object ABI, grouped program or public
`<iterator>` adapter is covered.

## Reproduction

Run from the CXC checkout, choosing fresh result directories.

```sh
for suite in traits operations
do
  python3 -B "dev/tests/native_s40_strict_iterator_${suite}_cli.py" \
    --compiler /path/to/sdk/bin/cxc --installed \
    --directory "/path/to/new/${suite}"
done
```

Omit `--installed` for checkout headers. `--compiler-runner` launches the
compiler and linker and `--runner` launches target executables. The
traits script also accepts `--before-algorithms` to reproduce precisely
the intermediate four refusals on lines 38, 78, 89 and 115.

In the final maintenance run the traits suite accepted six positive
cases and rejected 49 targeted negatives. The operations suite accepted
six positive cases and rejected 64 targeted negatives. Both included
the real header and executed its entry point. The operations suite
generated separate renamed and altered translation units from that
header without replacing it. The renamed cases and standalone operation
subsets retained the control function's bytes and relocations. A
separate case checked an unrelated scalar template instantiation.

The negatives include altered lookup, aliases, tag inheritance, counts,
guards, default arguments, branch polarity, movement direction,
subtraction order, explicit and implicit selections, and grouped
compilation. Earlier fixed enum, cast, exchange, probe and record suites
retained their previous outcomes.
