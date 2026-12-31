# Ordinary Native owners and CX integration

These focused checks use Linux x86-64, the selected freestanding
runtime and the internal linker. Each requires an unused directory.
Set `CX` to a sibling CX checkout. The `--installed` runs check the
relevant header bytes against the matching CXC checkout. Omit that
option for a source projection on a compatible SDK. A same-path
execution wrapper can be passed with `--runner`.

```sh
for test in variant ctad_declaration regex expected_owner string_comparison converting_ranges
do
    python3 "dev/tests/native_s40_${test}_cli.py" --compiler "$SDK/bin/cxc" \
        --directory "$OUT/$test" --cx-root "$CX" --installed
done
python3 dev/tests/native_s40_editor_containers_cli.py --compiler "$SDK/bin/cxc" \
    --directory "$OUT/editor" --installed
```

## Active alternatives and views

The selected variant stores distinct unqualified alternatives in a typed
union. Transfer and destruction must be nonthrowing, with alignment at
most 16. A change of alternative stages a potentially throwing copy
before releasing the active member. The unary visitor requires a
consistent result type. Checks cover active and inactive typed access,
dispatch, ownership transfer, failed copies and destruction.

The CX target links the original MSF reader and typed lint rules.
It exercises valid and invalid MSF input and filtered duplicate lint
facts. The span checks also exercise borrowing a temporary vector for
the duration of a call that takes a read-only view. No lifetime is
extended. Dropping const, borrowing such a temporary for mutable access,
borrowing packed booleans and selecting unsupported mutable record
owners remain refusals. The SDK6i installed run produced two images
returning 42 and seven semantic refusals.

## Deduction before a definition

The PDB lookup consumer exposed a null class-scope lookup during class
template argument deduction. For an incomplete primary the analyzer
uses provisional implicit default and copy candidates, without caching
a constructor set before its definition. Ordinary declared guides still
participate. A later definition can supply real constructors. The
selected tuple now has a value deduction guide and supports the
nine-field key used in that source. SDK6i built the original lookup
object and ran all three positive images. A missing viable guide and
ten tuple elements both failed as expected.

## Regular expressions

The selected narrow `<regex>` wrapper reuses six runtime headers in
`cx/native_regex`. Their local includes keep the compiler's implementation
distinct from CX's own public `cx/regex.hpp`. The selected matchers use
byte strings and pointer positions. The compiler and matcher keep
explicit pattern, nesting, step, capture and choice limits. Individual
checks cover successful matches, invalid patterns, replacement,
iteration, and exhausted budgets. Wide expressions and two borrowing
errors remain negative controls.

SDK6i and SDK6k ran the behavior, budget and CX images with return
code 42. The CX image includes the original diagnostic parser, path
conversion and WebAssembly export-name validator. A separate SDK6i
replay of 33 sources formerly blocked at `<regex>` produced six objects.
Other sources still encountered later diagnostics.

## String comparisons and converting containers

Deduction on both string parameters keeps conversions to an owning
string out of unrelated comparison overload sets. A view-like assignment
deduces its input before conversion and retains the C-string overload.
A CX artifact-report image checks that an unrelated package cannot
contribute a module. The controls still reject a genuinely ambiguous
comparison and an unrelated class whose only conversion is to string.

Map range construction stages a complete owner before publishing its
nodes. The selected vector can construct class objects from actual
const string lvalues, and from const pointer ranges of unsigned 32-bit
and 64-bit identifiers. The tests observe exception rollback and live
object counts. They reject proxy positions, non-pairs, unsupported
mutable sources and arithmetic widening. The CX profile checks
round trips through real JSON arrays and objects, including embedded
NULs and maximum unsigned values.

A single-header SDK6k projection removed the original comparison error
from 65 CX sources and produced 47 objects. SDK6m then compiled the
twelve separately selected sources whose original errors arose in the
allocator. Five more had a different vector range limitation. The
unsigned-identifier change built all five in a separate projection.
These cohorts overlap and must never be added to a project-wide count.

## Queues and module reports

The queue tests exercise a copied initializer list, throwing element
construction, block growth, ordered extraction using a captured
comparator, and heap construction from copied and moved vectors.
Optional comparisons use the engaged value and preserve operand order.
Vector erasure shares the existing single compaction pass. SDK6ma with
the changed headers built CX's original build, command, feature and
debugger sources. The module provider and incremental interface profiles
also linked the production path conversion and exited successfully.
Their input checks include non-string fields, mismatched names, embedded
NULs and altered object identities. These are ordinary Native checks.
They do not change Strict admission or establish a complete CX build.
