# S14 CXCfronted Native runtime, exceptions, RTTI and TLS

Exact published S13 input. Scope Linux x86-64 CPU native internal
runtime and actual compiler helper selection; existing native Course
unwind handler records, exception objects/matching/rethrow/cleanup,
RTTI type identity and dynamic cast, allocation and selected numeric
helpers. Original PA26 host object EH metadata/relocation portions and
PA27/28 TLS/runtime scope only. Existing Native host-object unwind
metadata is separate from the Course exception execution path; no
libgcc/Hosted fallback, no complete foreign EH interoperability claim.
Primary references [Itanium EH ABI](https://itanium-cxx-abi.github.io/cxx-abi/abi-eh.html),
[RTTI §2.9](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#rtti),
[x86-64 psABI](https://gitlab.com/x86-psABIs/x86-64-ABI),
[ELF program headers](https://gabi.xinuos.com/elf/07-pheader.html),
[Linux arch_prctl](https://man7.org/linux/man-pages/man2/arch_prctl.2.html).

Actual static initial-thread TLS, not process-global direct addressing:
both course and host object modes emit true TLS storage/symbols with
FS-relative local/initial-exec references. Layout selected .tdata then
.tbss in a bounded variant II block, retaining the actual ELF PT_TLS
initializer template separately from the initial thread's reserved
zeroed storage and self-pointer TCB. Emit actual PT_TLS file/memory
extent, align data and thread block, write actual checked signed TPOFF32
and GOT offset+PC-relative GOTTPOFF references. Startup copies actual
initializer bytes and installs the thread's FS base with a real Linux
kernel call, before any user initializers; setup failure exits before
user code. Process-start-owned one thread only: no arbitrary threads,
DTV/dynamic TLS, glibc TCB assumptions, custom entry TLS or other
target claim. Validate actual decoded object, TLS linkage and encoded
executable headers; unknown paths reject without new executable or
accepted link report. Existing startup drains real TLS destructors
before ordinary static exits, verified by actual program witness.

Strict source scope native-runtime-scope-v1 only adds real typed
closed nonthrowing boundary and unevaluated folded noexcept checks.
Source explicit noexcept alone is not proof; existing checked source
closure/CFG/ABI/MIR/ELF obligations remain, actual unproved exception
or TLS/init LowIR fails closed. Ordinary runtime/EH/RTTI/TLS tests are
not mislabeled Strict. Link proof retains native-link-scope-v1 with
actual runtime selected dependency groups, actual built core/support
objects, actual TLS layout and relocation counts; no guessed helper
counts, no runtime proof from symbol presence alone.

Unit/source/physical ELF and real execution fixtures before shared
build; record actual dependency closure/time, runtime helper requests
and selected groups, sampled linked execution time and real TLS
initialization/lifetime observations. Only concrete repeated work
justifies a subsequent optimization; no artificial benchmark.

Initial necessary build stopped at the actual C++ compiler diagnostic
in the new TLS symbol check: unqualified SymbolType in linker.cpp.
Qualify the same object-model enum; no rule change. Preserve the first
build and resume the real dependency closure only.

## Actual final producer evidence

First real source build attempted 38 CXX actions and reported the
namespace diagnostic in 19676.155 ms, corrected and resumed exactly
one affected CXX action plus linked compiler in 5936.536 ms (exit 0).
No general speed claim. The first actual ordinary runtime independent
suite passed; no duplicate generation hotspot: 45 valid runtime member
requests, 33 actual already-selected hits, 12 distinct built groups,
two EH-related and three RTTI-related groups, one core and one support
object. Actual four loaded objects, 19 placed sections, 135 global
symbols, 597 applied relocations. Genuine TLS in independently emitted
Course and Host ET_REL objects and real static ET_EXEC PT_TLS: initial
file8/memory32/initial block48, actual24 TLS relocations and selected
generated startup. The same linked program returned42, witnessing real
alloc/free/realloc, constructors/destructors, nested throw/rethrow/catch
and unwinding, type adjustment/failure, wide arithmetic and actual TLS
init/zero/access/cleanup. Actual independent link invocation elapsed
8.737216 ms, runtime build phase5.00886 ms, link5.24279 ms. The final
independent report-field check also passed actual six invocations.
No speculative optimization.

Selected actual PA26 host object metadata/LSDA/relocation tests passed
6/6 (0.339839 s), not a foreign EH execution claim. Original PA27 TLS
runtime smoke source runs through actual Native internal linker: const
TLS case physically file4/memory8/block24, actual zero TLS access
relocations because the const value was folded; the initial test
incorrectly required a nonzero relocation for all cases. Original
source unchanged, actual template and run0 verified; this is not an
access claim. Actual zero-filled TLS case file0/memory8/one relocation,
block24, run0; actual distinct internal TLS across TUs file8/memory8,
three relocations, block24, run0. Independently compiled Host ELF
two-object cross-TU alignas(64) TLS file64/memory128, three relocations,
block144, actual identity/mutation/run0. All require real PT_TLS and
serialized byte counts. TLS with custom no-start rejects before
publishing, preserves previous bytes. Actual S13 link transaction,
S12 typed symbol and S11 verified ELF regressions, and Strict report
unit pass on this same compiler.

Current Strict actual public171/171 (60 valid Native ELF internal executions,
87 precise Strict and24 frontend rejects) plus genuine TLS input/relocation/
image model69/69. Direct typed S14 current cases passed; inspection of
the prior checked-in unit found twelve S12 ABI direct rows missing even
though its public CLI retained them. Restored precisely existing older
tested source rows, no weakening or production change. Final direct
unit independently passed 163/163 (6.452 s), TLS model69/69 (4.281 s),
public171/171 (3.490 s), prior actual S13 independent transaction7/7
(.072 s). Both new actual Strict noexcept positives ran42 and six precise
unsupported runtime source diagnostics matched. No unsupported runtime path executed.
