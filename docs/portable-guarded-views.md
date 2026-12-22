# Portable bounds for captured sequence sizes

Portable now retains the relationship between a local integer assigned from an
exact standard sequence receiver's `size()` and that receiver. For example:

```cpp
char next(std::string_view input, std::size_t i) {
    const auto n = input.size();
    if (i >= n) return 0;
    if (n - i < std::size_t{2}) return 0;
    return input[i + std::size_t{1}];
}
```

The second guard is useful only after a live `i < input.size()` relationship
has been established. Unsigned subtraction on its own is not a bounds proof.
The remaining-length fact records a mathematical lower bound, and accepts
an unsigned `index + nonnegative constant` only when the margin is larger
than the offset and the integer domains also prove that addition cannot wrap.
Value-changing casts and narrower index arithmetic receive no such proof.

Facts retain exact receiver and index declaration identity. Reassignment,
mutation, destruction and unknown effects invalidate the applicable facts;
joins retain only relationships true on every incoming path. A modified size
copy cannot establish a new relationship. A guard for one view cannot justify
access to a different declaration, even if those views might alias at runtime.

A separate bounded structural effect check can retain facts across an already
checked function whose body contains only integral by-value parameters,
integral constants, result initialization, conversions, bitwise operations
and comparisons. It accepts the actual UTF-8 continuation-bit predicate.
It accepts no memory access, globals, local variables, reference/pointer
parameters, nested calls, mutation, asm or potentially undefined arithmetic.
Neither `constexpr` nor a function/type name grants this summary. Unknown
calls continue to clear dynamic size facts. Ordinary numeric guard
refinements remain active when an integer could be a size snapshot.

The implementation lives in the existing six hosted safety fragments, all
included by `decl.cc`. Their hashes already participate in `prepare.py`
source-generation identity. The native engine, built-in Cpp2 component,
standard-library types, linkage and public ABI are unchanged.

## Focused validation

```sh
python sdk/tests/portable_guarded_views.py --cxc /path/to/sdk/bin/cxc \
  --work /new/private/test-area --json /path/to/report.json
```

The hosted suite also exposes `--match '^driver/portable-guarded-views$'`.
The script links and runs only valid positives; rejected programs are
compile-only. Optional `--baseline-cxc` preserves old-red/new-green evidence.
Optional `--core-text` extracts the supplied immutable Core header's detail
namespace byte-for-byte, records its offsets and hashes, and checks its
actual UTF-8 validator without editing its function bodies.

Linux validation used an isolated incremental `decl.o` rebuild and relink
with 78 unchanged unique object/archive inputs from the accepted module-v2
frontend. It made 17 compiler calls and ran four valid programs. The exact
Core detail namespace's seven former CX3003 sites passed, including valid,
truncated and invalid UTF-8 byte strings handled by defined validation code.
This is not a whole-engine rebuild, release, two-generation proof or Windows
acceptance claim.

The full frozen TextView header is still outside this increment: its
`code_points()` uses a member sequence receiver that the previous exact-local
receiver rule deliberately does not identify. Its comparison also requires
the minimum of two distinct receiver sizes. The complete header therefore
does not yet pass Portable. No Core invariant or object name is trusted to
hide those remaining obligations.
