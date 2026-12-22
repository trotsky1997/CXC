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
The correction passed actual incremental frontend builds on Linux and native
Windows. Both used the same frozen implementation commit `a205d1bd4`; every
rejected fixture remained compile-only.

| Independent checks | Linux | Native Windows |
| --- | ---: | ---: |
| Focused alternative cases | 20/20 | 20/20 |
| Owning Core Error cases | 4/4 | 4/4 |
| Complete Strict source-fixture replay | 960/960 | 960/960 |
| Built-in Cpp2 forwarding and ABI cases | 6/6 | 6/6 |
| Cpp2 support-header policy cases | 44/44 | 44/44 |

Each host also compiled and ran a defined Core Error / Cpp2 program, and built
an actual CX Cpp2 project with the six C++29 profile flags: the previous
frontend rejected it, the corrected frontend cold-built one unit with no cache,
ran successfully and returned a complete audit with no unsafe grants. Four CX
JSON responses per host passed the existing automation Schema.

The Linux frontend SHA-256 is
`626ef5c48e053c3dea1cf099880181b833424b66c6f915bd16f9e5991ad1e850`;
the Windows frontend SHA-256 is
`baf41e903e589560d09572246ccf3bf235d9abfcad995b6f3bb85e0d2b14b13b`.
The builds retained 78 and 81 unique unchanged link inputs respectively. Of
195 Linux and 198 Windows actual non-system compiler dependencies, only the
two intended Strict fragments changed. The complete SDK inventories (2,182
and 4,145 paths) changed only the frontend and its two generation/SDK records.
The driver, native engine, runtime, standard library and built-in Cpp2 bytes
were reused from their verified inputs.

Windows validation preserved its initial checkout and strip-history records.
The source view excludes exactly two historical NTFS-incompatible course
paths, retaining every dev/SDK build input. Replaying the historical strip
epoch reproduced the exact old PE bytes; the new build uses its own fixed
epoch and identity. No binary fields or Git protection settings were patched.

These results validate this incremental frontend correction. They do not
establish a whole GNU-engine rebuild, a new two-generation bootstrap, complete
C++29 conformance or complete memory safety. This source increment is separate
from the already-published CX `.1` payloads, which retain their original
compiler identity. No new Formal or Lean claim is made.
