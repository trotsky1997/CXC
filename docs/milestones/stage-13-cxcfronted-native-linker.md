# S13 CXCfronted Native built-in static linker

Base official S12. Scope: Linux x86-64 CPU internal ELF link of ordinary
actual native relocatable objects and archives, the relevant original PA25
separate translation units, link symbol rules, relocation calculation and
placed executable image. No dynamic linker, TLS/EH/runtime expansion,
new ABI or alternate targets. Primary specifications: [ELF symbol table](https://gabi.xinuos.com/elf/05-symtab.html),
[relocation entries](https://gabi.xinuos.com/elf/06-reloc.html),
[program headers](https://gabi.xinuos.com/elf/07-pheader.html), and
[x86-64 psABI](https://gitlab.com/x86-psABIs/x86-64-ABI).
GNU ar is used only as a fixture packer for actual Native objects, not as
linker or frontend. The existing archive order and first provider
resolution, weak and common precedence, COMDAT handling and genuine
physical relocation remain in the internal resolver.

Strict source compilation remains native-abi-scope-v1; this separate
native-link-scope-v1 evidence is structural linkage, not a proof about
arbitrary foreign code or cross-TU source effects. Before mutation,
validate each selected actual object, including actual generated startup,
sections, symbol ranges, group identity and supported relocation widths.
For x86 CPU use mathematical checked narrow relocation values before
writing the true bytes, respecting fullword modulo and current ABI ranges.
Bound sizes before file-backed allocation, reject TLS and unsupported
inputs. Check selected process entry is a defined kept text address,
then boundedly read and verify the actual ET_EXEC header, program extents,
permissions, load/entry ranges and serialized size. No claim of general
machine semantic equivalence. No execution of invalid inputs.

Use a private same-directory staging path and only publish after actual
link and image proof complete. For a requested facts sidecar, stage it
also before publishing; retain prior regular outputs until both renames
succeed. Controlled failures preserve pre-existing bytes (no new
accepted report). No output is published on a fresh rejection. CX always
uses fresh staging and admits only the current accepted proof plus actual
file length, never executes previous output on a failed build. No
multi-file crash-atomic or concurrent writer guarantees claimed.

The actual archive baseline counts decoded members, prior objects and
symbols visited, selected-member symbol visits, wanted queue visits,
index lookup requests/hits, selected members. These are physical counters,
not search complexity estimates. Measure same ordered 48-archive matrix
with actual native objects, unresolved/duplicate/wrong-order controls
and independent validation units; only fix work actually observed.
Functional and independent stage receipt pending first unique shared
source build (existing S12 cache retargeted from exact official inputs).

## First actual integration and measured archive fix

The first source build performed 46 CXX actions in 19398.625 ms and
linked successfully. Selected original PA25 cases passed 7/7; independent
link proof/entry/transaction tests passed and actual program returned 42.
The original historical weak archive harness first used the wrong
assembly-input route (the source's lowercase .s was interpreted as C++).
The test's explicit Native integrated assembler mode correctly consumed
the same unchanged original assembly, preserving the weak reference
and order test with no external assembler. It passed. Explicit original
failure retained, no assembler feature expansion.

The first real 48-archive workload decoded 144 members and selected 96
via 96 actual successful index lookups. Real preceding object collections
2304 and preceding symbol inspections 9168 are measured repeated work
over an ordered stream. Retain per-link actual object-prefix collection
state, and collect selected members exactly once as inserted. Never
retain the implicit-main synthetic reference into a later archive:
append only at the actual prior reference boundary and remove it after
that archive, accounting for real moved suffix entries. No duplicate
provider ordering, weak-reference extraction, or unresolved FIFO change.
Keep actual wanted scans visible. Rerun same 48-archive source and
appropriate implicit-main/interleaved inputs plus unchanged negative
proof gates after the necessary affected build.

## Final actual measured integration

Final measured affected build: 42 CXX actions, 19186.207 ms. Original
PA25 actual 7/7 again (0.204649 s); independent explicit Native
integrated assembly weak archive order actual success (0.095518 s);
real proof/output transaction suite success (0.115195 s). Actual
standalone example proved 3 underlying objects including startup,
10 input sections, 15 symbols, 11 checked/applied relocations, 6
placed sections, 11 resolved global entries, entry 4194576, text 199
bytes, BSS24 bytes, exact 4096-byte executable, process returned 42.
No rejected program executed.

Independent unchanged 48-archive workload: 2304→1 prior object visits,
9168→3 prior symbol inspections, 383 selected-member symbol inspections
unchanged and 95 actual synthetic reference suffix moves. Combined
prior and selected inspections plus real suffix moves 9551→481
(94.96% fewer); wanted2447 and 143 index lookups/96 hits unchanged,
144 decoded/96 selected. Actual total invocation time 13.577475 to
9.503348 ms, link inner phase .664402 to .622908 ms: observations,
not controlled benchmark or general speed claims. Actual archive-main
97 selected/prior0/suffix96 and interleaved direct inputs selected94,
prior3, symbol11, suffix93 both linked/run42. All four negative
controls retained exact rejection and prior output/facts preservation.

Final actual safety gate 52/52 pure input/relocation/image validator
cases, 7/7 current public link cases and 163/163 inherited scoped Native
public cases (58 actual valid ELF/link/executions, 81 source Strict
rejections, 24 frontend/route rejections; no rejected execution).
The existing standalone direct unit was rerun without redundant
compilation; elapsed .003 s, current actual public link suite .064 s,
inherited 3.645 s. Independent actual 12 non-packer invocations
and 49 actual archive packer invocations, direct archive 2+2+3 controls.
No new hosted linker, runtime or SDK requirements.
