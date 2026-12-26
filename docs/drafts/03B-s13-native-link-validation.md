# 03B S13: checked Native static link object model and serialized image

Draft for the Linux x86-64 CPU internal linker; not a new source-language
Strict profile and not a trust proof for arbitrary linked code. The prior
Native S12 Strict admitted source object still requires actual typed,
initialization, lifetime, ABI, machine, and relocatable ELF proof. The
independent link validates the input model and output layout, not cross-TU
body safety. It must not label an uninspected external body safe.

## Input and relocation model

The selected actual object (including runtime members) is checked before
linker mutation/placement: real bounded string name offsets with a terminal
NUL, null entries, section sizes/alignment, stored bytes and zero-filled
storage, defined symbol section and extent, common symbol power-of-two
alignment, group signature/member uniqueness and reverse membership,
relocation symbol index, independent field width and section bounds. Only
the current CPU x86-64 vocabulary is accepted; TLS and unsupported relocation
kinds do not proceed. The ELF reader validates the original symbol and
section string-table terminators and exact table record granularity; it no
longer masks an absent original delimiter by appending one. The current
archive reader still owns selection by real symbol/member identity and
command-line ordering. Preflight checks selected objects once and does not
resolve global symbols separately. A no-op relocation has zero field width.
Unloaded metadata has no load-time patch.

The architecture's actual fixed static relocation types are applied from
the resolved symbol/actual GOT slot, place and addend. A wide mathematical
intermediate prevents host arithmetic overflow from accidentally authorizing a
narrow PC-relative displacement; the fixed width/representation is verified
before writes, including unsigned 32 and sign-extended 32. A full 64-bit
word uses the ABI's full-word result rather than inventing a narrower range.
CPU ordered relocation semantics remain; no new GPU or AArch64 claim.

## Serialized image

The actual staged ELF64 ET_EXEC readback checks its bounded ELF and program
headers against the placed layout and actual entry address: exact architecture
and static identity, exact segment order, RX/R/RW permissions, page-aligned
address/offset correspondence, nonoverlap, and file/memory extents. The
entry must be in the actual executable text, not the file header or a data
definition; the GNU stack is explicitly nonexecutable. RW file bytes may
omit the known zero tail under the existing writer contract, but memory size
covers placed data/BSS and the actual file length equals the segment extent.
No dynamic interpreter, extra program headers, source-body trust or
machine-code semantic equivalence is implied. The reader reads at most the
fixed 288-byte header and table, not another full executable buffer.
Actual publication and the final link facts are gated by the checked result.

## Tests and observed evidence

Direct unit: checked in-memory object/model, actual ELF reader and
relocation arithmetic positive/negative fixtures; malformed header/object
variants stay in memory only and are never linked, published, or executed.
Independent CLI: actual admitted S12 Native Strict source object with real
ABI/object proof, separate internal ELF link with measured actual checks and
runtime exit 42, real nontext entry and absent entry rejected with no
new/replaced usable output. Test source and this draft precede compilation;
actual results below from the exact shared S13 CXC, without a second
compiler build.

- Shared actual affected compiler compile/link: 19,398.625 ms, exit 0.
- Direct unit 52/52 passed, including actual ELF encode/decode, name-table
  termination, exact record width, model extents, relocation arithmetic,
  and serialized-header in-memory checks. Direct link/run wall 3.921 s.
- Independent actual CLI 7/7 passed, wall 0.060 s. Previous S12 Strict
  compile proof accepted with actual ABI/object validation; separate
  checked internal link exited 0 and actual executable exited 42.
  Actual link facts recorded 2 objects (user + runtime), 12 input sections,
  18 symbols, 11 relocation checks and 11 applied relocations, 5 placed
  sections, 11 resolved global symbols, entry 4,194,592, 215 text bytes,
  24 BSS bytes and 4,096 serialized executable bytes. Both validated
  inputs/image true. Compile/link/run wall time individually 7.745264,
  2.644158 and 0.229422 ms respectively on this run, not a benchmark.
- A real C++ data definition named `_start` rejected with
  `process entry is not a text definition`; an ordinary object with no
  entry rejected with `no process entry`, both exit 1. Existing output
  retained exactly and no new output or facts published; neither ran.
- Inherited exact Native Strict 163/163 public regression passed,
  wall 3.376 s: 58 genuine admitted ELF/internal links/executions,
  81 Strict negatives and 24 frontend/route negatives. No source
  policy or prior precise diagnostics changed. No extra shared compiler build for this direct validator.

A separate measured archive-prefix optimization by the linker owner
required the one final shared incremental compiler link (19,186.207 ms,
exit 0). Exact post-increment regression of unchanged pure validator
52/52 passed by rerunning the existing standalone unit (0.003 s, no
redundant recompilation). The final independent actual public 7/7
passed in 0.064 s and final inherited actual 163/163 in 3.645 s with
the same 58/81/24 execution/negative split. Actual separate Native link
retained the same 2 objects, 12 section / 18 symbol / 11 relocation
checks, applied 11 relocations, entry 4,194,592 and ELF extent 4,096.
Both controlled entry rejection messages and publication checks
remained exact. These timings are recorded run observations, not
performance claims or a baseline.

Reference: [ELF gABI relocation records](https://gabi.xinuos.com/v42/elf/06-reloc.html),
[AMD64 psABI relocation definitions](https://gitlab.com/x86-psABIs/x86-64-ABI/-/jobs/artifacts/master/raw/x86-64-ABI/abi.pdf?job=build),
[ELF gABI program loading](https://gabi.xinuos.com/v42/elf/07-pheader.html).
