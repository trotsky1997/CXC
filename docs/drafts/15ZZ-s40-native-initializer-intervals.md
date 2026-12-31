# S40 G1 · Original C initializer interval selection

The production sema source list in `dev/frontend_source_sets.mk` includes
`sema/c_initializer_intervals.cpp`. Its callers in
`sema/c_designated_initialization.cpp` select the last write to each
array element, track the most recent selection of a different union
member, and clip writes against whole-object resets.

Compile this original provider unchanged against the checkout's two
selected algorithm headers. Its active heap requires `push_heap` and
`pop_heap`, and its compressed interval tree sorts and deduplicates
64-bit edges. The three-argument `lower_bound` delegates to the existing
binary search with the same default less-than comparison used for
`upper_bound`. No execution policy or complete standard-library support
is inferred.

The separate consumer compares the public results with a dense pointwise
oracle over all 216 ordered triples of nonempty intervals on three
elements, with all eight choices of member labels. It also checks empty
and singleton writes, persistent reset versions and clipping above the
32-bit boundary. Run only after compiling and linking the real provider.

## Reproduce and inspect

Run from the CXC checkout using a fresh directory and the selected
Native freestanding Linux x64 SDK. The optional `--runner` has the same
contract as [the other inner compiler tests](15ZX-s40-native-inner-owners.md).

```sh
python3 dev/tests/native_s40_order_consumers_cli.py --suite intervals \
  --compiler "$SDK/bin/cxc" --directory "$WORK/initializer-intervals"
```

On 2026-12-31 CP238 ran via Rosetta in a network-disabled Ubuntu 26.04
linux/amd64 container on a Linux AArch64 VM. Both C++23 ordinary Native
CPU compilations produced complete dependency facts and zero diagnostics.
The unchanged provider yielded a 142312-byte object with 50 inputs and
strong definitions of `WinningInitializerSpans` and
`WinningUnionSelections`. The object also contained the instantiated
`lower_bound` with `less_values` on unsigned long pointers. The consumer
yielded a 63992-byte object with 48 inputs. The internal `cxclinker`
validated both the inputs and its 69744-byte image. The target returned
42 after the 1728 pointwise cases and boundary controls. GCC 15 on Linux
AArch64 separately compiled and ran the same sources with result 42.
These observations cover this sema dependency only. A whole compiler
link, Strict admission and self-bootstrap generations remain separate.
