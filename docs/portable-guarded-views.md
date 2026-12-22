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

## Direct member receiver identity

The next incremental correction gives a direct non-reference sequence field
an identity containing both the exact owner declaration and the actual
`FIELD_DECL`. A size guard for `this->view` can therefore justify `view[i]`
inside that same method, including a const method. A guard for `a.view`
cannot justify `b.view`, and a guard for `a.left` cannot justify `a.right`.
No source spelling or Core class invariant establishes this identity.

The identity retains the complete direct-field expression. Changing,
destroying or invalidating the containing declaration also invalidates its
member size minima, index margins and captured sizes. An ordinary store to
the owner conservatively drops these facts even if it writes another field.
Unknown calls still drop every dynamic size fact, including unknown const
methods that could mutate a mutable member or an alias.

This increment accepts direct fields of a class object/reference and the
non-reseatable implicit `this` parameter. It deliberately excludes arbitrary
pointer roots, reference fields, union members, inherited/base-subobject
paths, nested member paths and getter/accessor results. Repeated base-class
subobjects must not collapse to the same owner/field pair, so the actual
field's declaring class must match the owner type. Unsupported paths remain
conservative rather than receiving a guessed enclosing-object identity.

```sh
python sdk/tests/portable_member_views.py --cxc /path/to/sdk/bin/cxc \
  --work /new/private/test-area --json /path/to/report.json
```

The hosted selector is `--match '^driver/portable-member-views$'`.
An optional `--core-text` keeps the supplied actual Core header prefix
byte-for-byte through its `code_points()` and slice declarations; only
class/namespace closures replace the comparison suffix. No function body is
changed. This records the original hash and prefix boundary, and checks and
runs `TextView::check` plus `code_points()` with ordinary include paths.
It does not constitute complete-header acceptance.

Linux's second private incremental frontend rebuilt only `decl.o`, again
retaining 78 unique link inputs. Fourteen focused compiler calls and three
valid program runs passed; the new hosted selector also passed separately.
Controls cover distinct owners/fields, member and alias writes, owner
stores, unknown const calls, mutated indices and repeated base subobjects.
Rejected controls are compile-only. The earlier source/SDK and producer
remain unchanged. No Windows, whole-engine or release claim follows.

## Common bound from two size queries

Portable now also captures the common bound in this ordinary C++ pattern:

```cpp
const auto n = a.size() < b.size() ? a.size() : b.size();
unsigned bits = 0;
for (std::size_t i = 0; i < n; ++i) {
    bits |= static_cast<unsigned char>(a[i]);
    bits |= static_cast<unsigned char>(b[i]);
}
```

The capture records that its value is no larger than both exact receivers'
sizes. It does not identify that value with either size. The typed condition
must compare the same two side-effect-free standard `size()` queries, and
the true and false arms must select the proven smaller query. `<`, `<=`,
`>` and `>=` orientations are recognized, as is the equivalent typed GCC
`MIN_EXPR`. Value-preserving integral conversions retain the proof.

An `i < n` guard establishes relations to the captured value itself and to
both receiver sizes. A following `n - i >= K` may then justify a nonwrapping
constant-offset access to either receiver. Merely proving `i < a.size()`
does not prove `i < min(a.size(), b.size())`; that substitution remains
rejected. A direct size capture that equals its sole receiver retains the
existing exact-size rule.

Changing either input owner or the captured integer revokes the shared
capture and its related facts together. Unknown calls clear the full dynamic
state, and joins retain a capture only when all incoming paths agree on its
complete receiver set and equality status. Direct member identities and
their conservative mutation rules continue to apply.

This deliberately excludes maximum selections, unrelated predicates or
arms, third receivers, effectful arms, arbitrary function calls (including
recognition by the spelling `min`), nested choices and value-changing casts.
The existing unsupported pointer, reference-field, union, inherited,
nested-member and getter paths receive no new identity rule.

```sh
python sdk/tests/portable_minimum_views.py --cxc /path/to/sdk/bin/cxc \
  --work /new/private/test-area --json /path/to/report.json
```

The hosted selector is `--match '^driver/portable-minimum-views$'`.
Optional `--core-text` now includes the complete unchanged frozen Core header
through an ordinary `-I`, without extraction or replacement function bodies.
It checks and runs UTF-8 validation, code-point counting and comparisons of
shorter, longer and equal views. Eighteen focused compiler calls and four
valid program runs passed on Linux; the new hosted selector passed
separately. Maximum/wrong-arm/third-object, mutation, shared-owner join,
unknown-call, effectful-arm and invalid subtraction controls are compile-only.

The full frozen TextView header's non-template methods now pass Portable,
including `code_points()` and the two accesses in `operator<=>`. This is
acceptance of that fixed header and the listed instantiated operations,
not all possible template API instantiations or all inputs. This increment
rebuilt only `decl.o` and relinked with 78 unchanged unique object/archive
inputs. Three hosted fragments changed and all 17 participate in the
replayable source-generation identity. Earlier sources/SDKs remain
unchanged. There is no Windows, whole-engine, bootstrap or release claim.
