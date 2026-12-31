# S40 G1 · Production CPU fact partition ordering

`CXC_NATIVE_ANALYSIS_IDS` includes the production
`gpu_compile/strict_fact_partitions.cpp`. Its sparse facts use several
ordinary sort and adjacent-unique calls on 32-bit IDs. A separate
comparator orders merged diagnostics by node and original ID.
Compile this provider and only the three required solver and dispatch
providers for a native CPU test. No GPU is requested.

IDs 0, 63, 64 and UINT32_MAX span three occupied bands. The test
repeats and reverses IDs, checks node-first diagnostic order after
reassembly, the transfer-state bits, offsets and surviving IDs, then
requires budget exhaustion and overlapping generation/kill sets to
fail. No partial result may escape on a later band's failure.
This is a behavioral test of the solver with supplied graph data.
It does not establish Strict compilation of the compiler itself.

## Running the test

From the CXC checkout with a fresh work directory, Python 3 and the
selected Native SDK, run

```sh
python3 dev/tests/native_s40_order_consumers_cli.py --suite partitions \
  --compiler "$SDK/bin/cxc" --directory "$WORK/partition-order"
```

Omit `--suite partitions` to also exercise the
[sema initializer intervals](15ZZ-s40-native-initializer-intervals.md).
Use `--runner` for a same-path Linux x86-64 launcher when needed.

## Verified scope

On 2026-12-31 in an offline Ubuntu 26.04 linux/amd64 container via
Rosetta, the CP238 selected SDK used the checkout's `algorithm` and
`cx/algorithm_primitives.hpp` as the only overrides. Ordinary Native
C++23 CPU compilation produced these Linux x86-64 objects.

| Source | Object bytes |
| --- | ---: |
| `strict_fact_partitions.cpp` | 142360 |
| `strict_facts.cpp` | 95520 |
| `stages.cpp` | 47848 |
| `stages_cpu.cpp` | 116720 |
| `native_partition_order/main.cpp` | 73840 |

The internal `cxclinker` validated all inputs and the 98416-byte image.
Execution returned 42. A separate Linux AArch64 GCC 15 comparison of
the same production and consumer files also returned 42.
