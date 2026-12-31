# S40 G1 · Inner compiler path aliases and ordered ranges

The CP170 inner compiler object requires the original definitions of
`same_compile_facts_path`, `NameLookup::reserve` and
`ParserState::counters`. These are dependencies of the real compiler.
Compile their complete source files with dependency and diagnostic facts.
Inspect each ELF symbol table independently. No old object or alternate
linker is required.

For Linux x64 freestanding builds the path guard uses counted selected SDK
metadata to identify regular files by device and inode. The canonical
existing prefix is resolved before the missing suffix is normalized, so
`link/../out` follows the actual directory target. An error identifying a
path yields no positive alias match, as in the maintenance version. This
is an alias check, not an atomic output transaction. The maintenance
branch retains its OS file identity and standard library resolution.
The path fixture exercises the same implementation with real links, hard
links, missing outputs, a link loop and distinct files of identical size.

The Native header extends ordered ranges for the compiler's namespace
nomination heap and angle-fence cache. Stable in-place merge uses binary
cuts and rotations with logarithmic stack and no scratch allocation.
Equal keys from the earlier run win. Sorted and empty joins return
without moving elements. Test both split directions, equivalent records,
an explicit ordering, and the ordinary less-than overload. These are
ordinary Native source and focused runtime gates. They do not establish
Strict acceptance, link all compiler dependencies, or start a generation.

## Reproduce

From the CXC source directory on Linux x86-64, with Python 3, readelf,
a fresh destination and a selected freestanding SDK, run

```sh
python3 dev/tests/native_s40_inner_owners_cli.py \
  --compiler "$SDK/bin/cxc" --directory "$WORK/inner-owners"
```

On another architecture, `--runner /absolute/path/to/launcher` can run
each compiler and target command on Linux x86-64. The launcher must keep
the same working directory, absolute paths and file identities. The
script uses only two header overrides from this checkout, `algorithm`
and `cx/algorithm_primitives.hpp`. It leaves the SDK intact. The private
work directory records the arguments, statuses, inputs, diagnostics,
objects, link proofs and target outputs for inspection.

## Observations

On 2026-12-31 the CP238 selected SDK ran in an offline Ubuntu 26.04
linux/amd64 container via Rosetta on the Linux AArch64 VM. C++23,
ordinary Native, CPU, freestanding and `-O0` were selected. All three
whole translation units produced Linux x86-64 relocatable objects,
zero diagnostics and the required strong definitions.

| Original source | Object bytes | Observed inputs |
| --- | ---: | ---: |
| `gpu_compile/native_compile_facts.cpp` | 595040 | 183 |
| `syntax/parser_state.cpp` | 343088 | 93 |
| `sema/lookup.cpp` | 332704 | 76 |

Both focused binaries linked with `cxclinker` and returned 42.
The path fixture exercised 15 cases, including an absolute new path
against a relative spelling containing a symlink and `..`. The merge
fixture checked all 841 pairs of lengths 0–28 for sorted order, stable
ties, identity and completeness, plus the default ordering, reverse
ordering and a bidirectional iterator without indexing. Both fixtures
also passed a separate AArch64 Linux GCC 15 C++23 maintenance run.
The previous CP144 outcomes remain historical. No complete compiler
link or generation is inferred from these individual object checks.
