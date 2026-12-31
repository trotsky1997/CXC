# Ordinary Native module actions and template parameters

## Source-backed interfaces

The Linux x86-64 ordinary driver accepts a primary named interface
with global-fragment headers, exported namespace using-declarations,
inline C++ linkage declarations, and direct named imports. An
importing translation unit can begin with actual header inclusions.
Module partitions, private fragments, header units, unsupported
module-attached declarations, strong definitions and dynamic
initialization in the provider remain outside this profile.

Use `--module-ordinary` with a compile action. Providers also specify
`--module-provider=NAME`, `--module-bmi=FILE` and
`--module-facts=FILE`. Consumers specify `--module-import-facts=FILE`.
Both pass one `--module-import=NAME=FILE` per direct edge.
`--dependency-facts=FILE` and `--diagnostic-facts=FILE` describe the
same compile. The public report schema is
`cxc.native-ordinary-module.v1`. Strict actions retain their separate
admission and evidence rules.

The `CXOBMI01` image binds each module to its original source, token
identity, ordered imports, re-export markers, and typed export records.
Importing requires the original inputs. Each provider is preprocessed
in its own macro environment and analyzed again against the stored
interface. Common headers retain physical identities across the graph.
A private name can still be needed at a template's definition point.
A consumer lookup only sees reachable exports. The module test covers
these two lookups independently and rejects stale headers and modified
typed records even when an image checksum has been recomputed.

For preflight use `-E -fdeps-format=cxc-p1689r5` with the usual
`-fdeps-file=FILE` and `-fdeps-target=OUTPUT`. The rule adds an ordered
`x-cxc-imports` array with `logical-name` and `reexport` fields.
The plain `p1689r5` format retains its unordered dependency set.
A scan gives scheduling information only. The compile resolves and
checks the actual interfaces.

## Template template arguments

C++26 and C++29 support the P2841R7 forms used by CX's
`template-parameters` probe. The nested template head records the
type, concept or variable category. Matching checks both category
and signature, including the types of non-type parameters.
A substitution frame refers to the selected declaration. Ordinary
concept satisfaction, variable specialization and storage semantics
then apply. Tests include overloads, mutable variable storage, a
constrained member template and failed substitution.

This checkpoint covers explicit arguments. It leaves parameter packs
of these new kinds, defaults on those parameters and constrained
inner heads outside the selected scope. Deducing a separate
`constexpr auto` variable template directly from an unresolved
variable template parameter can still fail at declaration time.

## Reproduction

Set `SDK` to the corresponding Native SDK, `CX` to the companion
checkout, and `OUT` to a location with unused subdirectories.
A same-path Linux execution wrapper can be passed with `--runner`.

```sh
python3 dev/tests/native_s40_ordinary_module_invalidation_cli.py --compiler "$SDK/bin/cxc" --directory "$OUT/changed"
python3 dev/tests/native_s40_ordinary_modules_cli.py --compiler "$SDK/bin/cxc" \
    --directory "$OUT/interfaces" --check-scan
python3 dev/tests/native_s40_cx_modules_cli.py --compiler "$SDK/bin/cxc" \
    --directory "$OUT/project" --cx-root "$CX" --all-providers
python3 dev/tests/native_s40_template_templates_cli.py --compiler "$SDK/bin/cxc" \
    --directory "$OUT/templates" --cx-root "$CX"
```

The private constexpr body change must invalidate the old BMI and change
the result from 41 to 42 with the same exported declarations and
provider object. The diamond graph links with the internal linker and returns 42. The
unmodified CX core consumer must return zero with exact output from
its redaction and ownership checks. The project test also compiles
the twenty selected interfaces. The template probe must return zero
in both enabled editions, with a parser rejection in C++23. Separate
programs return 42 and the invalid programs require semantic diagnostics
with no published object. These checks do not certify a complete CX
product link or a Strict bootstrap.
