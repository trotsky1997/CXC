# Native ELF 64-bit relative relocation devices

The normal Linux x86-64 and AArch64 ELF internal linker now consumes a real
64-bit PC-relative CPU/GPU batch: `R_X86_64_PC64` and `R_AARCH64_PREL64`. These
were existing scalar native relocation forms. The device extension preserves
their actual target, input and writer paths rather than introducing a new object
format or alternate linker.

The current native target vocabulary contains ELF, Mach-O and WebAssembly, with
no Windows/COFF target, Win64 native calling convention or PE writer. This stage
therefore makes no Windows x64 COFF/PE capability claim. Hosted Windows compiler
integration is a separate path; numeric ELF relocation support does not supply
its target ABI.

## Real numeric stage

`RelocationKind::pc_relative64` is appended after the existing kinds. The shared
`relocation_detail::calculate` implementation is called by both the CPU loop and
the existing CUDA relocation kernel. It emits an eight-byte little-endian
`S+A-P` bit pattern. Negative displacement uses its complete two's-complement
bits and positive displacement can exceed the signed or unsigned 32-bit range.

The existing operand boundary remains: `S+A` must fit uint64, `P` is section
address plus offset without overflow, patch fields must fit the section, and
independent fields must not overlap. The final 64-bit subtraction preserves
the original native linker's full difference pattern. Native inputs requiring
modular S+A recovery or ordered overlaps stay with the original scalar path.

The native adapter maps the real ELF relocation numbers by architecture. Normal
post-layout symbol values and section placements reach the stage, and successful
patches return to the original segment before the existing executable writer.
Default CPU linking is unchanged; automatic device fallback and eligible explicit
GPU failure retain the existing behavior.

ABS64, PC32/PLT32 and PREL32 keep their existing kinds and rules. GOTPC64,
GOTOFF64, target instruction fields and other special relocation semantics stay
on their original scalar paths. Supporting an eight-byte numeric difference is
not a claim that those extra operations are represented.

The existing `cxc-gpu-stage relocate` input also accepts `pc64` alongside `abs64`
and `pc32`, with the same symbol/addend/place tuple. Its output is an actual
eight-byte patch, not a plan-only result.

## Reports

`DeviceRelocationBatch::pc_relative64` counts declared PC64/PREL64 records in the
section. `device_relocation_pc64_cpu` and `device_relocation_pc64_gpu` count only
successful records consumed from the corresponding numeric stage. Original CPU
fallback work is not labeled device-stage work.

The existing telemetry-enabled driver summary gains:

```text
cppgm relocation dispatch: completed=... numeric_cpu=... numeric_gpu=... pc64_cpu=<N> pc64_gpu=<N> fallback_sections=...
```

Per-section output places `pc64=<N>` after `relocations=<N>`, and the ordinary
link-stat line gains `device_relocation_pc64_cpu/gpu`. Architecture, requested
and used device, attempt/completion and fallback fields retain their existing
meaning. A symbol-stage failure can still occur before relocation is reached.

## Unit source

The existing `dev/tests/gpu_relocation_unit.cpp` source adds literal-byte cases
for wide positive and negative differences, ordering, eight-byte bounds and place
overflow. Its optional CUDA branch invokes the actual GPU kind.

`dev/tests/gpu_native_linker_unit.cpp` and
`dev/tests/gpu_aarch64_linker_unit.cpp` add normal-object/linker cases with positive
displacements beyond 32 bits and negative differences, reading the real ELF
output. The x86-64 source also retains the original modular-addend fallback case.
Their CUDA branches explicitly request GPU for a wide-relative native case.
No emitted machine code is executed by these units.

These are source changes and unit source. No compiler, linker execution, test
runner, CUDA execution, validation, review, baseline or hash operation was run
in this development stage.
