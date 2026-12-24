# Native archive member lookup devices

Ordinary AArch64 ELF native linking now uses a CPU/GPU lookup batch for supported
archive symbol indexes. The normal driver forwards `--compile-device=cpu|gpu|auto`
through `aarch64::read_input`; selected members then enter the same native
symbol/layout/relocation/executable path as other input objects.

The supported profile is a regular local System V archive with a GNU32 `/` or
GNU64 `/SYM64/` symbol index and AArch64 ELF members. The reader consumes the real
symbol spellings and big-endian member-header offsets in that index. GNU32 uses
four-byte count and offset words; GNU64 uses eight-byte words for both. Header offsets bind
to actual decoded members, and supported rows name definitions in their owning
member. No `ar`, linker subprocess or archive recipe is executed to construct the
index. The GNU64 byte layout follows the count/offset/string organization
documented by the [LLVM archive reader](https://www.llvm.org/docs/doxygen/Object_2Archive_8cpp_source.html).

Archive byte offsets are read and matched as `uint64_t`; a high half is never
discarded when resolving an ordinary member header. Decoded members retain the
existing host-buffer representation and receive compact device member IDs only
after the real header is bound. Member and unique-name counts outside the
device's 32-bit ID domain keep the original CPU path. Supporting a GNU64 table
does not imply GPU archive decoding or a different object-address domain.

## Actual selection

`gpu_compile/native_archive_adapter.cpp` calls the existing `name_lookup` stage.
Archive names receive compiler-owned numeric IDs and a single archive scope;
each indexed row identifies its real member ID. The returned member IDs are
consumed by the ordinary extraction loop, rather than being exported only as a
plan or diagnostic observation.

The existing wanted queue and defined set retain authority over extraction
order. A batch looks up the current unresolved queue tail, then the reader
consumes those results in the original sequence. An earlier member can satisfy
a later query, so the defined set is checked again before each extraction.
References introduced by extracted members enter the next tail batch. Cycles
terminate through the original defined-set behavior, and multiple queries for
one member do not move that member twice.

Existing weak-undefined collection rules are retained. The implicit `main`
request when no input provides `_start` remains in place. The driver processes
archives at their original input positions, and an explicitly repeated archive
argument is scanned again against the current object set. This does not add a
new global archive rescanning or `--start-group` implementation. COMDAT ownership
and final strong/weak/common resolution remain in the native linker.

## Supported and fallback boundaries

Default CPU mode uses the original scalar member-selection loop and does not
invoke the device lookup stage or parse either GNU table for acceleration.
`auto` can consume the actual CPU lookup stage when CUDA is unavailable. For a
supported indexed query, an explicit GPU failure stops input loading with
`GPU archive lookup stage: ...`.

Missing indexes, BSD index forms, Mach-O members and duplicate providers
retain the original CPU member resolver. Duplicate decoded providers are also
kept on that route when an index lists only a later provider, preserving physical
input-order behavior. Unsupported or malformed index metadata does not change
the ordinary CPU envelope reader's behavior. Multiple indexes, including mixed
GNU32/GNU64 tables, retain that original resolver rather than selecting a new
provider policy. An out-of-buffer GNU64 member offset or a truncated 64-bit count,
offset list or spelling also records a fallback reason. Thin archives remain unsupported;
no referenced external member paths are opened by the new path.

A wanted name absent from an otherwise usable index falls back to the original
CPU lookup for that query. Successful device selections are not compared with
another CPU winner. An unavailable or unusable device batch in automatic mode
recovers through the existing scalar lookup; explicit GPU batch failure remains
an error. No eligible indexed work means no GPU invocation is claimed.

This initial profile accelerates lookup inside the real extraction algorithm. It
does not claim GPU archive decoding, full C++ COMDAT provider selection, Mach-O
archive acceleration or a new archive group algorithm.

## API and reports

The C++11 bridge is `native/link/gpu_archives.h`; only its adapter implementation
is compiled as C++17. CPU-only products require no CUDA runtime. CUDA builds use
the existing `name_lookup.cu` kernel, with no additional kernel source.

After its existing `darwin` parameter, `aarch64::read_input` accepts an optional
`RelocationDevice` defaulting to CPU and an optional `ArchiveDeviceBatch*` report.
Reports distinguish actual CPU/GPU stage queries, original scalar queries,
selected members, candidate rows and lookup rounds. Queried rows can exceed
selected members because a prior extraction can satisfy another query.
`index_offset_bits` is 32 or 64 when a GNU table member has been recognized,
including metadata that later falls back. It is zero when no GNU table was
recognized or default CPU mode did not inspect the index. It describes the
archive encoding, independently of the compact device ID width.

The ordinary telemetry-enabled `--stats` line is:

```text
cppgm archive dispatch: archive=<path> format=<gnu32|gnu64|missing-index|bsd|ar|thin> index_offset_bits=<0|32|64> requested=<gpu|auto> device=<none|cpu|gpu|mixed> eligible=<0|1> attempted=<0|1> completed=<0|1> fallback=<0|1> candidates=<N> queries=<N> cpu_queries=<N> gpu_queries=<N> original_cpu_queries=<N> selected_members=<N> rounds=<N> reason=<text>
```

It is emitted on input-stage failure as well as after a normal link attempt. The
ordinary link-stat line also aggregates `device_archive_cpu_queries`,
`device_archive_gpu_queries`, `device_archive_candidates`,
`device_archive_selected_members`, `device_archive_original_cpu_queries` and
`device_archive_fallbacks`. A completed archive lookup does not imply the final
link succeeded.

## Unit source

`dev/tests/gpu_archive_selection_unit.cpp` constructs real System V archive
headers, GNU32/GNU64 symbol tables and encoded AArch64 ELF object members directly.
It uses no external `ar` tool. Cases cover extraction order differing from
physical member order, circular imports, weak references, same-member queries,
repeated archive arguments, implicit main, missing/indexed names, malformed or
missing indexes, duplicate providers and unchanged COMDAT handling through a real
native link. The same selection cases are expressed for both index widths,
including the default CPU route and optional explicit GPU branch. Dedicated
GNU64 fixtures include a header offset whose nonzero high half must not alias a
real low member offset, a count above 32 bits in a small table, a short count
word and mixed indexes. These malformed fixtures exercise original CPU fallback;
they do not allocate a multi-gigabyte archive. The emitted AArch64 ELF fields are
read; no generated program is executed.

CPU-only source includes eligible explicit-GPU refusal. The optional CUDA source
branch requests actual GPU lookup and requires a functioning device when
subsequently run. No compiler, archive tool, test runner, device execution,
validation or hash operation was run in this development stage.
