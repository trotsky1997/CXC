# Strict provenance for expected alternatives

A function returning `std::expected<std::span<T>, Error>` can return a temporary
`std::unexpected<Error>` when `Error` owns its data. The error alternative stores
the error value; it does not retain the storage of the temporary wrapper.
Similarly, an owning value does not borrow merely because the error type can
hold a view. These are ordinary C++ value semantics.

```cpp
#include <expected>
#include <span>

struct Error { enum Kind { invalid }; Kind kind; };
using Result = std::expected<std::span<int>, Error>;

Result failure() {
    return std::unexpected(Error{Error::invalid});
}
```

The hosted Strict frontend previously walked every expected constructor
argument as a possible source of the returned view. It incorrectly gave the
owning unexpected temporary a borrow lifetime and rejected this return with
`CX2004`. A named local unexpected value had the same problem.

The correction uses the selected standard-library constructor and canonical
type metadata. For the exact expected object being stored by value, it selects
the value or error payload from the actual unexpected, unexpect or in-place
formal parameter. Standard tags do not carry loans. The existing payload walk
still checks references retained by that selected payload, including payloads
inside supported containers. Argument expressions remain independently checked
by the ordinary call analysis.

The rule requires the selected expected constructor to belong to the standard
library. A project type called `unexpected` does not acquire its semantics.
Copies and conversions from another expected object, unknown calls, nested
unrelated conversions, and references to the wrapper retain the conservative
provenance walk. Returning a value view into a local object or a borrowing error
still fails. No public Error representation, Strict policy, unsafe category,
header classification or source syntax changes.

The implementation is in `sdk/gcc/cxc-safety-graph.inc` and
`sdk/gcc/cxc-safety-calls.inc`. Focused cases in `sdk/tests/safety.py` cover owning
value/error alternatives, both tags, named errors, mixed branches, borrowed
parameters, local loans, copy/converting/unknown paths, wrapper references and
project types with matching names:

```sh
python3 -I sdk/tests/safety.py --cxc "$CXC_HOME/bin/cxc" \
  --filter "expected alternatives " --json /tmp/expected-alternatives.json
```

These focused cases compile only. A rejected program is never executed. A
wrapper-reference case preserves the existing promoted `-Wreturn-local-addr`
compiler rejection rather than requiring a particular Strict diagnostic.

Incremental validation rebuilds the sole GNU frontend translation unit that
includes these fragments and relinks cc1plus with verified unchanged inputs.
That validates this frontend correction; it does not rebuild the native engine,
driver, runtimes or standard library, establish a two-generation bootstrap,
validate a Windows frontend, or prove complete memory safety. Those remain
separate build and acceptance steps. No new Formal or Lean claim is made.
