# GPU batch stages in the development compiler

The independent `cxc-gpu-stage` product now calls the lowered batch stages for graph reachability, numeric relocation, SSA use indexing, bracket matching, integer-width queries and bounded resident-buffer transfers. CPU-only builds use the same public APIs without CUDA headers, libraries or a runtime device. `cxc-gpu-stage-cuda` builds actual CUDA kernels when the caller supplies an explicit NVCC and execution architecture.

These components live under `dev/src/gpu_compile`. The ordinary CXC native lexer's previously connected execution-device path is unchanged. This batch does not replace the compiler's parser, semantic analysis, object reader or linker with a GPU implementation. The object writer's target ISA remains independent of the compiler's execution device.

## Product and build entries

`dev/gpu_compile.mk` registers these existing build entries:

```sh
# CPU-only stage product
make -C dev cxc-gpu-stage

# Optional CUDA product; choose paths and architecture for the execution host
make -C dev cxc-gpu-stage-cuda GPU_NVCC=/opt/cuda/bin/nvcc GPU_CUDA_ARCH=sm_86

# Compile unit binaries only; these targets have no test execution recipe
make -C dev cxc-gpu-stage-unit-build
make -C dev cxc-gpu-stage-cuda-unit-build GPU_NVCC=/opt/cuda/bin/nvcc GPU_CUDA_ARCH=sm_86
```

The six new CPU component sources form `GPU_STAGE_COMPONENT_SOURCES`. Their CUDA wrappers form the additional `GPU_STAGE_CUDA_KERNELS`; the native lexer's existing `GPU_CUDA_KERNELS` closure remains separate. No source-set or interpreter build file changes are needed for these independent components.

The new entries are source registrations. No build, compiler, test, kernel or product command was executed while implementing this stage.

## Device policy and output

Every stage accepts `--device cpu|gpu|auto`; `--compile-device=cpu|gpu|auto` is an equivalent spelling. `cpu` executes the CPU implementation. `gpu` requires the built CUDA backend and returns the CUDA error on failure. `auto` attempts CUDA and can fall back to the CPU implementation. An empty batch can return without a device launch. `--capabilities` reports the compiled backend and the scope of the exposed stages.

Results use `schema: "cxc.gpu-stage.v1"` and contain `ok`, `stage`, `requested` and the actual `device` used. Failure reports contain the input file and message. Numeric token errors include their input byte offset. No partial relocation patch set is returned after an arithmetic or bounds error. Bracket mismatches are ordinary stage results with source-offset issues, rather than execution failures.

Input files must be ordinary files of at most 16 MiB. Numeric input accepts decimal or `0x` unsigned integers, signed addends where specified, whitespace and `#` line comments. CLI graph/query sizes are bounded to keep malformed input from requesting an unbounded allocation. The public C++ API also checks its own dimension and arithmetic boundaries.

## Reachability

```sh
./dev/cxc-gpu-stage reachability --device cpu graph.txt
```

The input starts with a node count, entry count and entry node ids. Each node then has a predecessor count followed by predecessor ids. The following graph has a reachable chain `0 -> 1 -> 2 -> 3` and an unreachable `4 <-> 5` cycle:

```text
6 1 0
0
1 0
1 1
1 2
1 5
1 4
```

The result's `reachable` array is `[1,1,1,1,0,0]`. `--max-rounds N` bounds propagation and reports non-convergence as an error; it also applies to the existing `flow` command. `reachability.hpp` exposes a CSR predecessor graph, entry nodes, the actual device used and the number of propagation rounds. GPU execution performs the propagation in `reachability_cuda.cu`, without first solving the same graph on the CPU.

## Numeric relocation and patch application

```sh
./dev/cxc-gpu-stage relocate --device cpu relocations.txt
```

The input is `section-size section-address relocation-count`, followed by rows of `abs64|pc32 symbol-value signed-addend section-relative-offset`:

```text
16 0x1000 3
pc32 0x1010 -4 12
abs64 0x1122334455667788 0 0
pc32 0x1000 -4 8
```

`abs64` encodes `S+A` as eight little-endian bytes. `pc32` encodes `(S+A)-(section_address+offset)` as a signed 32-bit value. Patches are returned in section-offset order, with their original input indices. The above output patches encode `8877665544332211`, `f4ffffff` and `00000000` at offsets 0, 8 and 12. This stage rejects overflowing addition, overflowing place addresses, an unrepresentable PC-relative value, unknown kinds, out-of-section ranges and overlapping patches.

`relocation.hpp` exposes `relocate_cpu`, `relocate_gpu` and `relocate`; `relocation_cuda.cu` computes each patch in a CUDA kernel. `apply_relocation_patches(section, result, error)` checks all ranges before modifying the caller's byte section. Symbol resolution and interpretation of object-format relocation records remain the object reader's responsibility. These are the two explicit numeric relocation forms, not a claim of support for every ELF/COFF/Mach-O relocation.

## SSA definition/use indexing

The `use-def` input starts with `value-count instruction-count`. Each row is `definition|none operand-count operand-ids`:

```text
10 4
0 0
2 2 0 2
none 2 7 2
4 2 4 9
```

`none` represents an instruction without a result. Values 7 and 9 have no defining instruction and are returned with a null definition. `uses` retain their instruction and value id; `useOffsets` and `useIndices` form stable per-definition CSR use lists. Duplicate defined SSA value ids are rejected.

The library's `UseDefInput::operand_offsets` supports several or zero operands per instruction. Without offsets, the legacy compact form allows one operand per instruction or an entirely empty operand stream. CUDA executes the batch definition-owner lookup; deterministic CSR list assembly is currently on the host. The capability report states this scope explicitly.

## Bracket matching

The `brackets` command consumes delimiter tokens already selected by a lexer. It does not treat delimiters inside raw source strings or comments as tokens. Input begins with a group count. Each group contains its token count, then spelling/source-byte-offset pairs:

```text
3
4 ( 10 [ 11 ] 12 ) 13
3 ( 30 ] 31 } 32
0
```

Ranges are independent. Matched entries contain the other token's global index; unresolved entries contain null. Diagnostics preserve group, token index and original source byte offset. A mismatched close consumes the current opener for recovery, leaves both unresolved and records the close's offset. A later close can therefore be unmatched. CPU and CUDA use this same recovery rule.

CUDA keeps a scratch stack for each token range, rather than a fixed 256-level local stack. Groups of different lengths and empty groups use disjoint result ranges. The public API is `match_brackets`, with explicit CPU/GPU functions and the earlier `brackets_cuda` compatibility spelling.

## Lowered integer queries

`representable` accepts a query count followed by `type mathematical-value` rows. `type-equality` and `integer-conversion` accept a count followed by pairs of types. Available types are `i8/u8/i16/u16/i32/u32/i64/u64`.

```text
5
 i8 127
 i8 128
 i8 -128
 u64 18446744073709551615
 u8 -0
```

The representability results are `[true,false,true,true,true]`. Integer equality compares the lowered sign/width descriptor. Integer conversion selects the lowered common integer type from those descriptors. These APIs deliberately do not implement C++ source type identity, source type rank, integer promotions, enums or extended integer types; the semantic frontend must lower those facts first. CPU and CUDA share the arithmetic helpers in `type_queries.hpp`, including signed/unsigned 64-bit boundaries.

## Resident buffer primitive

`ResidentBuffer` is move-only and owns one bounded zero-initialized CPU or CUDA allocation. Its write/read operations preserve data across calls, reject out-of-range spans and distinguish an allocated zero-capacity buffer from an unallocated buffer. The CUDA implementation performs actual allocation, bounded transfers and release. `resident INPUT` exposes a write/read transaction as hex bytes, useful for calling the same primitive from the stage product.

This primitive is not yet a persistent execution pipeline shared by all stages. Current CUDA stage wrappers own their stage-local allocations and transfers; `--capabilities` therefore reports `sharedResidentPipeline: false`.

## Unit sources

The registered C++ sources are `dev/tests/gpu_reachability_unit.cpp`, `gpu_use_def_unit.cpp`, `gpu_relocation_unit.cpp`, `gpu_brackets_unit.cpp`, `gpu_type_queries_unit.cpp` and `gpu_resident_unit.cpp`. They cover fixed graph results and invalid CSR/round limits, instruction operand ranges and duplicate SSA definitions, relocation encodings and transactional application, unequal bracket group lengths and nesting beyond 256, integer boundaries and allocation/move/transfer errors. CUDA builds compile the same source with explicit GPU cases; CPU builds include explicit backend-unavailable cases.

`dev/tests/gpu_stage_components.py` adds 11 fixed-input product cases for the CLI, including capabilities and structured error locations. A future caller can run it against a built CPU product with `--stage ./dev/cxc-gpu-stage`, or against an available CUDA product/device with `--stage ./dev/cxc-gpu-stage-cuda --cuda`. These tests have been written, not executed.
