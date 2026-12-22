# Direct mutable span reborrows

Strict now distinguishes a proven direct parent/child mutable borrow from
two independent aliases. The original storage provenance is retained for
lifetime checks. Equal root sets alone do not authorize a child write.

This increment supports a local SDK `std::span<T>` over an owned local
scalar array, or a trivial aggregate with exactly one mutable span field
and scalar metadata. A complete aggregate initializer also requires that
other field initializers have no typed side effects. The parent must be a
named local value. A complete
checked function body can prove that every nonempty return is a direct
span from that exact parameter or span field. The checked CFG must have no
reachable finite normal exit without a result. This extra postcondition
does not depend on the existing infinite-loop or fallthrough heuristics;
throwing or nonterminating paths publish no child. A typed default empty span
is permitted; unknown calls, owned subobjects and global alternatives do
not establish this relationship. A carrier field cannot be rebound or
escape during the inspected body. The body walk has a fixed budget.

For example, this standard C++ pattern is accepted:

```cpp
#include <array>
#include <cstddef>
#include <span>

struct View {
    std::span<std::byte> bytes;
    std::size_t count;
    std::span<std::byte> first() & { return bytes.first(1); }
    std::size_t size() const { return count; }
};

std::size_t example() {
    std::array<std::byte, 8> storage{};
    View parent{std::span<std::byte>(storage), 4};
    auto child = parent.first();
    child[0] = std::byte{42};
    return parent.size();  // child is no longer live
}
```

The child's edge is tied to the parent's binding family. Replacing,
consuming, invalidating or exchanging that family revokes the capability.
Control-flow joins keep the edge only when the participating identities
agree; these are definite facts, separate from may-alias storage roots.
While a child remains live, parent access is suspended. Siblings and
independently constructed aliases receive no conflict exemption. Opaque
calls revoke child grants and field-identity readiness. Checked scalar
queries, pinned standard view operations and exact checked field-stability
effects may preserve the corresponding facts.

Field stability is recorded while the complete checked source AST exists.
A later folded or genericized body cannot supply a new proof. No Core
type, user function spelling, `const`/`constexpr` signature or common root
address grants a summary. No source is marked as a system header to make
these examples pass.

```sh
python sdk/tests/strict_reborrow.py --cxc /path/to/sdk/bin/cxc \
  --work /new/private/test-area --json /path/to/report.json
```

The hosted selector is `--match '^driver/strict-reborrow$'`. The focused
suite checks scoped and nonlexical child lifetime recovery and compile-only
rejections for conflicting parent/sibling access, independent same-storage
aliases, escapes, field replacement, family replacement, container
invalidation and mixed borrowed/owned/global returns. Negative programs
are never run. `--baseline-cxc` retains old-frontend observations separately.

Linux acceptance used fourteen focused compiler calls, including two old
baseline observations, and two valid program runs. The hosted selector
passed separately. A direct-child consumer also compiled and ran with all
six experimental C++29 flags. These are targeted compiler checks, not a
full regression matrix or performance result.

The optional `--arena-source` accepts the unchanged frozen Arena fixture
beside its support tree and verifies its recorded hashes. A rejection is
an unresolved positive and leaves that report unsuccessful; it is never
converted into an expected rejection. At this increment the frozen Arena
still reports CX2008. Its custom factory/construction chain and
`std::expected<span, E>` carrier need separate strong construction,
selected-alternative and callee effect proofs. A separate valid expected
carrier probe also remained rejected at that point. The following
[expected span slice](expected-span-reborrows.md) closes that narrow standard
carrier case while preserving the original red evidence. This change claims neither complete
Arena support nor disjoint allocations, nested children, arbitrary
constructors, nullable carriers, whole Core or Windows acceptance.

The implementation adds an automatically discovered GCC safety fragment
to the reproducible source preparation and generation identity. Linux
validation rebuilds only `decl.o` and relinks the private frontend against
the existing unchanged engine inputs. It is not a complete engine rebuild,
bootstrap or release claim. Earlier SDKs, source snapshots and frozen
library inputs remain unchanged.
