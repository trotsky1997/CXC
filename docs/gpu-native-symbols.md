# Native initial-object symbol device stage

The ordinary native internal linker consumes the selected compiler execution
device for an initial-object symbol stage before runtime member selection:

```text
cxc --internal-link --compile-device=auto start.o data.o -o app
```

The supported profile is ordinary Linux x86-64 and AArch64 ELF object inputs. Target ISA,
ABI, visibility, GOT handling, startup symbols and the executable writer keep
their existing native paths. This stage does not implement a new archive
extraction algorithm or move runtime generation onto the GPU.

## Actual selection boundary

Default `--compile-device=cpu` keeps the original per-object resolver and does not
call the device symbol stage. For `auto` or `gpu`, the linker first determines
COMDAT ownership with the existing input-order rule and assigns the existing
global name IDs. Only retained strong/weak/common definitions become definition
candidates. Discarded group definitions and relocations do not participate.

Actual strong references still come from relocations in retained sections.
An unused strong `extern` declaration is not promoted into a used strong
reference. The first referencing object is kept separately for the original
undefined-symbol diagnostic. One synthetic undefined candidate per name carries
that actual reference bit into the device stage.

`native::link::resolve_native_symbols` calls the real independent CPU/CUDA
`link_symbols` stage. Its selected candidate index directly determines a native
strong or weak definition. Common results provide the merged size and alignment
for the ordinary BSS allocator. Zero common alignment is normalized to its
existing effective alignment of 1. A nonzero, non-power-of-two common alignment
retains the original CPU resolver before any batch is attempted.

Both architectures use this same collector, bridge and result-commit path. No
separate AArch64 symbol model is introduced. The selected target's original BSS
allocator still owns common layout and its ELF writer still owns machine/ABI
identity. Local architecture mapping symbols are not global candidates. AArch64
TLS material retains the original native capability refusal before a device
batch is attempted; unsupported Darwin/dynamic symbol paths are not claimed.

All conflicting groups are considered when choosing an error: the earliest
second strong definition in original candidate order determines the duplicate
diagnostic. This retains the original object-input ordering even when another
name received an earlier global ID. A conflict is a completed symbol selection
with a failed link, not a device failure.

After successful selection, unresolved names remain in the native undefined
state. Existing runtime selection, weak runtime definitions and linker-defined
startup-array/GOT symbols then run normally. Appended runtime objects use the
original incremental resolver and are not included in a second symbol batch.

## Device and fallback behavior

For a supported initial batch, `gpu` requires the actual GPU stage. Failure is
reported as `GPU symbol stage: ...` before runtime selection or relocation.
`auto` may consume the stage's actual CPU fallback. If the stage itself fails or
cannot return a usable result, the native linker restores the original definition
sequence and resolves it on CPU. This is a recovery path; a successful device
result is not compared with a second CPU selection.

Unsupported target/candidate profiles enter the original CPU resolver from the
start. Subsequent relocation batches apply their own existing device boundary;
an original-CPU symbol fallback does not promise that a later explicit GPU
relocation request will be available. Default CPU behavior requires no CUDA SDK.

## Actual reports

`native::LinkStats` exposes `device_symbol_cpu`, `device_symbol_gpu`,
`device_symbol_candidates`, `device_symbol_fallbacks` and
`device_symbol_batch`. CPU/GPU counters count consumed stage name groups;
an original-resolver fallback does not pretend to be CPU stage work. Candidate
counts include definitions and the per-name reference records.

The single initial batch records requested/used device, object/candidate/name
counts, eligibility, attempted/completed/fallback state and reason. No named
work produces no device invocation. Its completed flag describes this initial
selection, not final link success.

Under the existing telemetry-enabled `--stats` behavior, the driver emits:

```text
cppgm symbol dispatch: scope=initial-objects architecture=<x86_64|aarch64|other> requested=<gpu|auto> device=<none|cpu|gpu> objects=<N> candidates=<N> names=<N> eligible=<0|1> attempted=<0|1> completed=<0|1> fallback=<0|1> cpu_names=<N> gpu_names=<N> reason=<text>
```

This line appears on both successful and failed links. `device=none` identifies
unfinished or empty eligible work. The existing link-stat line additionally
contains `device_symbol_cpu`, `device_symbol_gpu`, `device_symbol_candidates` and
`device_symbol_fallbacks` fields.

## Unit source

`dev/tests/gpu_native_linker_unit.cpp` now also contains source cases for actual
strong-over-weak/common selection, first weak selection, common merge and zero
alignment, COMDAT discard including discarded references, unused externs,
first-real-reference diagnostics, earliest duplicate ordering, special GOT
symbols and appended runtime member selection. Cases use the real linker and
object/executable paths; they do not execute generated machine code. CPU-only
explicit GPU refusal is now expected at the earlier initial-symbol stage.

`dev/tests/gpu_aarch64_linker_unit.cpp` additionally exercises the same initial
symbol stage with actual AArch64 object/ELF output. Its source includes strong
over weak, first weak, merged common size/alignment, common-shape CPU fallback,
weak zero, unused/required externs, special GOT bounds, TLS refusal, earliest
conflict and explicit GPU refusal. A CPU-only explicit request can fail at this
symbol stage before any AArch64 numeric relocation is attempted.

The implementation and unit sources were written without compiling or running
them in this development stage. No CUDA execution or completed link result is
claimed as an observed result.
