# Native linker relocation devices

The native static linker consumes `--compile-device=cpu|gpu|auto` after normal
object loading, symbol resolution and section layout. The initial device subset
is Linux x86-64 and AArch64 ELF numeric relocations. This selects the compiler's execution
device; it does not change the output target ISA, ABI, entry point or executable
writer.

The ordinary driver entry is `--internal-link`. For inputs that already provide
`_start` and need no runtime, an invocation with the existing Linux x86-64 target
selection can use:

```text
cxc --internal-link -nostdlib --compile-device=auto start.o data.o -o app
```

This is the normal native linker, rather than the standalone `cxc-gpu-stage`
relocation demonstration. Hosted linking still delegates to its configured host
linker. Supplying source files also uses the other existing compile-device stages
before linking; an explicit GPU request may therefore fail in an earlier stage
when the compiler has no CUDA backend.

The same device choice now also controls the initial-object symbol stage before
runtime selection. Its supported explicit GPU request can fail before relocation
is reached. See `gpu-native-symbols.md` for that selection and report boundary.

## Dispatch boundary

`native::link_executable` accepts a final
`native::link::RelocationDevice` argument, defaulting to `cpu`. Its ordinary
sequence remains object selection, runtime member selection, undefined-symbol
handling, layout, address assignment, relocation and executable writing.

For an opted-in device, each placed input section is considered as a batch. All
of its relocations must use `R_X86_64_64`, `R_X86_64_PC32`,
`R_X86_64_PLT32` or `R_X86_64_PC64` for x86-64, or `ABS64`/`PREL32`/`PREL64`
for AArch64. Each field must fit the section, fields must not overlap,
`S+A` must be representable without unsigned wrap. PC32/PREL32 arithmetic must
fit the same signed 32-bit domain as the existing linker; PC64/PREL64 retain
the full 64-bit difference pattern. Symbol values
come from the existing `target_address` path after strong/weak/common and COMDAT
selection. No separate device symbol table makes selection decisions.

The bridge calls the actual CPU/CUDA numeric relocation pipeline on a section
copy and commits its patches into that section's original segment placement.
Host-side ordering prepares independent records; this implementation does not
claim GPU sorting. Original input order still controls overlapping relocations
through the existing scalar linker.

| Requested device | Eligible numeric section | Other sections |
| --- | --- | --- |
| `cpu` | Original scalar linker | Original scalar linker |
| `auto` | CUDA when available; numeric CPU fallback otherwise | Original scalar linker |
| `gpu` | CUDA required; a device-stage failure fails linking | Original scalar linker with the unsupported boundary recorded |

An unsupported relocation type makes the entire input section use the existing
scalar path. This includes GOT-relative forms, other integer widths, AArch64
instruction bitfields and targets outside the supported Linux ELF subsets. Existing ordered overlap,
modular arithmetic, bounds and range errors retain that path. An explicit GPU
request is strict for eligible numeric batches; it is not a claim that every
linker operation executes on the GPU.

## Actual device reports

`native::LinkStats::device_batches` is available to library callers on success or
failure. A batch names its object and section, requested/used device, relocation
count, target architecture, eligibility, attempted/completed state, fallback state and reason. The
`used` member describes completed work; an unfinished batch has no successful
execution device.

`device_relocation_cpu` and `device_relocation_gpu` count successful numeric-stage
records only. They do not count unrelated scalar fallback relocations.
`device_relocation_fallback_sections` counts sections directed to a CPU fallback.
Default CPU linking leaves the device report empty.

PC64/PREL64 additionally record the declared per-batch `pc_relative64` count and
successful-stage `device_relocation_pc64_cpu/gpu` counters. See
`gpu-native-pc64.md` for the supported wide-relative arithmetic boundary.

The driver's existing `--stats` prints the numeric dispatch summary and batch
details before handling the link result, so eligible explicit GPU failures also
show their attempt and reason. An unfinished batch is printed as `device=none`.
This follows the existing requirement that `--stats` is available in a build with
telemetry enabled. A failed link keeps the driver's existing stale-output
removal and error return behavior.

## Build and unit sources

The bridge's optional final `RelocationArchitecture` parameter defaults to
`x86_64`; an AArch64 caller passes `aarch64` and retains the real AArch64 ELF
relocation numbers. See `gpu-aarch64-linker.md` for its actual input/writer path.

CPU-only products need no CUDA installation. The numeric bridge is compiled as
C++17 in `gpu_compile/native_relocation_adapter.cpp`, with
`gpu_compile/relocation.cpp`; the native linker and bridge header remain usable
from its C++11 source set. CUDA products select separate C++17 dispatcher objects
with `CXC_GPU_CUDA`, add `gpu_compile/relocation_cuda.cu`, and use the existing
explicit CUDA toolchain/link configuration.

`dev/tests/gpu_native_linker_unit.cpp` has an independent `main`. Its cases use
the actual `link_executable` and ELF output writer without executing the emitted
program. Sources cover strong-over-weak selection, ELF input loading, undefined
weak symbols, merged common storage, COMDAT discard, duplicate/unresolved strong
symbols, unsorted independent records, GOT and overlapping scalar paths, modular
wrap, original range/bounds errors and CPU-only explicit GPU refusal. A
`CXC_GPU_CUDA` build additionally includes an explicit actual-GPU case that
requires a functioning CUDA device when subsequently run.

The source and unit cases were written without compiling or running them in this
development stage. CUDA runtime behavior and emitted executable execution are
not claimed as observed results.
