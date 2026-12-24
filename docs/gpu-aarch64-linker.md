# AArch64 ELF numeric relocation devices

The normal native internal linker now dispatches eligible AArch64 Linux ELF
numeric relocation sections through the existing CPU/CUDA relocation stage.
Use the normal AArch64 target selection with `--internal-link` and
`--compile-device=cpu|gpu|auto`; no alternate object format or linker is needed.
The ordinary driver loads AArch64 inputs through `aarch64::read_input`, retains
its existing symbol and archive handling, and writes through the real AArch64
ELF executable writer.

The subset is `R_AARCH64_ABS64`, `R_AARCH64_PREL32` and `R_AARCH64_PREL64`. These map to the
stage's `absolute64`, `signed_pc_relative32` and `pc_relative64` semantics. The native
bridge takes an explicit `RelocationArchitecture::aarch64` argument, and inputs
keep their actual AArch64 ELF relocation numbers. The optional parameter defaults
to `x86_64` for existing callers.

## Ordinary link sequence

The native linker keeps its existing symbol resolver, target architecture check,
runtime selection, section placement and final address assignment. An eligible
input section supplies resolved numeric symbol addresses and addends to the
device stage after layout. Successful patches are copied into that section's
original segment placement and reach the existing executable writer. ELF machine
type remains AArch64; device selection does not change the output ISA or ABI.

Every relocation in a device section must be supported, each field must fit and
fields must be disjoint. `S+A` cannot require unsigned wrap, and `PREL32` must be
in the supported signed 32-bit arithmetic domain. Otherwise the whole input
section uses the original scalar path. This retains ordered overlapping writes,
modular arithmetic and the original AArch64 bounds/range diagnostics.

`PREL64` writes the complete 64-bit S+A-P bit pattern, including negative
displacements. Its shared CPU/CUDA implementation does not apply a 32-bit range
limit. The existing S+A and place-overflow boundaries remain; see
`gpu-native-pc64.md` for that numeric subset.

Instruction bitfields, branch/page forms, MOVW pieces, GOT and other widths stay
with `aarch64::apply_relocation`. A typical executable can therefore have a CPU
branch relocation in `.text` and a device numeric batch in `.data`. Mixed
unsupported sections also remain on CPU rather than reordering individual writes.

Default CPU linking keeps the original scalar relocation path and produces no
device batches. `auto` consumes the stage's actual CPU fallback when CUDA is not
available. An explicit GPU request for an eligible numeric batch fails if the
GPU stage cannot execute. An unsupported instruction section retains the original
CPU path even for that request, with the boundary recorded in its report.

The centralized initial-object symbol device stage also supports AArch64 Linux
ELF strong/weak/common/undefined groups, using the same collector and commit path
as x86-64. Common addresses retain the AArch64 layout rules; TLS and unsupported
symbol profiles keep their original CPU capability boundary. Explicit GPU symbol
failure can therefore occur before numeric relocation. See `gpu-native-symbols.md`.

The separate `gpu-native-archives.md` stage now supports GPU/CPU indexed lookup
inside the existing AArch64 ELF archive extraction loop. It preserves that loop
and its input ordering rather than introducing a new archive algorithm.

## Device reports and build closure

`DeviceRelocationBatch::architecture` records `aarch64`, `x86_64` or `other`.
The ordinary driver includes it in the existing telemetry-enabled `--stats`
batch line:

```text
cppgm relocation device: object=... section=... architecture=aarch64 requested=... device=... eligible=... attempted=... completed=... fallback=... relocations=... pc64=... reason=...
```

Existing numeric CPU/GPU counters count actual successful stage records;
unsupported scalar instruction work is not counted as GPU work. Stage failure
reports remain available before the driver returns failure and removes a stale
output.

No new production source or CUDA kernel is required. The existing
`gpu_compile/native_relocation_adapter.cpp` gains the architecture mapping and
still uses the existing `relocation.cpp`/`relocation_cuda.cu` closure. Native
callers and the bridge header remain compatible with the C++11 native source
set; the adapter remains in the isolated C++17 helper closure.

## Unit source

`dev/tests/gpu_aarch64_linker_unit.cpp` is an independent-main source for the
actual AArch64 linker. It covers unordered `ABS64/PREL32` data fields, wide
positive and negative `PREL64` differences, strong
symbol selection, a CPU `Jump26` instruction in the same executable, the original
CPU mode, actual AArch64 ELF input serialization/loading, unsupported-only
explicit GPU behavior, overlaps, modular wrap, original range/bounds errors and
object architecture mismatch. It reads code through the ELF entry address,
accounts for the RX segment's headers and checks AArch64 machine identity.

The CPU-only branch includes an eligible explicit GPU symbol-stage refusal case. The optional
CUDA branch requests actual GPU relocation and requires a working CUDA device
when subsequently run. Neither branch executes an emitted AArch64 program.

These are source changes and unit source only. No compiler, link, test runner,
device execution, validation or hash operation was run in this development stage.
