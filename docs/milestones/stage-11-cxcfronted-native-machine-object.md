# S11 CXCfronted Native machine encoding and ELF object

Base is the officially published S10 Native class/object scope. Current
03B PA24 and PA29 scope is Linux x86-64 Native machine selection, instruction
encoding and relocatable ELF output. No Hosted cc1plus, external assembler
or alternative linker is used as a substitute. Existing code generation,
source assembly and LowIR machine implementations are exercised through
actual original PA24/PA29 cases and real internally linked execution. No
new psABI calling convention, foreign target or linker work (S12/S13+).

Primary references: [Intel 64 and IA-32 instruction reference, Vol. 2](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html),
[ELF section headers](https://gabi.xinuos.com/elf/03-sheader.html),
[ELF symbol table](https://gabi.xinuos.com/elf/05-symtab.html),
[ELF relocation records](https://gabi.xinuos.com/elf/06-reloc.html),
[x86-64 psABI repository](https://gitlab.com/x86-psABIs/x86-64-ABI).
Scope is selected x86 scalar instruction encodings; neither complete ISA nor
general semantic-equivalence proof is claimed. Ordinary Native assembly is
separately real supported behavior, never a Strict proof for opaque code.

## Strict proof gate

The single current profile is native-machine-scope-v1. Keep all S01–S10
typed source, lifetime, scalar/field initialization and CFG requirements.
Before actual machine selection, validate actual post-optimization LowIR
and reconcile emitted candidate symbol identities to the already checked
source definitions. Real emitter and placement yield the retained function
symbol/section/offset/extent identity, plus versions genuinely pruned by
the existing backend. Each actual expected selection input is accounted
for once; no machine body may be admitted on name or count alone.

Independently decode the bounded supported physical machine code range,
register/address/opcode form and instruction boundary; direct control
transfers and text relocation fields must resolve to actual allowed
boundaries/owned target entries, and object section, symbol and relocation
extent is checked. Unknown instruction/indirect or opaque control-flow
fails closed. Metadata/debug/unwind are structural records, not executed
machine instructions. The proof does not claim all optimizer transformations
are formally verified, nor new ABI semantics. The actual encoded ELF64
relocatable is read back through the existing native reader; compare live
section bytes/layout, text symbols, and loadable relocation identity.
The reader intentionally discards debug/unwind metadata (do not claim their
payload is compared). Preserve the exact verified byte vector and publish
it transactionally, never re-encode an unverified version. Syntax-only
also performs actual in-memory machine/ELF proof with no object publication.
Actual source error/no physical proof yields a nonaccepted report, never
an accepted artifact; existing output is preserved. Report fields are
actual decoded machine function/instruction/byte/branch/reloc/section/
symbol counts, actual selected MIR instructions and pruned count,
serialized object bytes, two explicit validated machine/object flags.

## Actual work instrumentation and tests

Existing x86 emitter records code size, branch lengths and fixups; count
actual encode passes (including discarded relaxation encoding), each visited
MIR instruction, branch relaxation sweeps, candidate checks, offset queries
and actual prefix steps. Keep ordinary generated work distinct from
independent Strict physical decoder instruction count. Native object
retained function count records actual placed code ranges. Independent
same-source branch/reloc workloads record actual compile/select/encode
elapsed, true object symbols/sections/relocations and real disassembly,
actual Native internal linker/run and reader negatives. Only fix measured
redundancy in this scope, retain actual before/after results. Run selected
original PA24 native backend cases (actual run and original oracle) and
original PA29 standalone/compile/reject profiles (Native producer, no
host observer in selected profiles). Scope, direct machine validation, ELF
reader and report units and actual two-TU CX dogfood must all really pass.
Current pending actual shared build and tests.

Initial shared actual build started 26 necessary CXX actions (24.350499 s),
then failed linking the standalone PA24 tool: the existing
native relocation adapter references its already implemented literal
relocation helper, but the lowir2native source-set omitted that actual
object dependency. Add exactly the existing helper object to that
standalone link list; no new AArch64 support or linker change. The
already compiled shared objects remain unchanged; resume only actual
remaining links. Preserve original linker failure.

## Actual final receipt

The standalone dependency correction resumed and completed the three
actual missing links in 4.676377 s, zero further CXX actions. Exact final
shared compiler, cppgm, LowIR reader, and lowir2native were linked.
Original PA24 7/7 and PA29 8/8 pass in 0.923 s, selected profiles include
real native program execution, actual assembly compile/roundtrip and
controlled normal rejection. Strict report unit passes (1.303 s).
The public verified-ELF transaction test passes (0.073 s): same legitimate
two-function source compiles at O0 and O1 into actual 2632 and 2504-byte
ELFs with 12/7 decoded instructions, 34/22 code bytes, respectively; both
actual Native internal link/runs return 42. O0 actual 3 branch checks,
20 relocation checks, 7 sections, 8 symbols, 11 selected MIR instructions.
O1 actual existing optimization reduces the generated instruction count
for this one program (not a new optimization or universal speed claim).
Syntax-only actually checks machine and ELF in memory, leaves an existing
object intact; actual typed uninitialized error rejects, no verified
machine/object counts and preserves output.

Final direct machine validator unit 26/26 (1.457 s); cumulative actual
public 151/151 expected outcomes (3.620 s), 55 lawful Native
ELF/internal links/runs, 75 Strict rejections, 21 frontend/route rejections
including explicit unsupported AArch64 target. Positive aggregate actual
82 machine functions, 751 decoded instructions, 2937 encoded bytes,
190 direct branch checks, 883 relocation checks, 401 section and 428
symbol checks, 863 selected MIR instructions, 146600 verified serialized
object bytes. Existing typed scalar, constant evaluation, bounded loops,
object field/lifetime and source-location rejects remain intact. No
mutated invalid bytes were executed; invalid machine forms are direct
in-memory validator tests, not executable files.

Independent actual machine/ELF workload passes 6/6 invocations and 7
direct reader structural negative cases. 132 retained functions,
1951 LowIR/2228 MIR instructions, 263 encoder passes/4452 visited MIR
instructions, 133 relaxation sweeps/649 candidate checks/1212 actual
offset queries/1039 prefix steps. 145 short and 245 local long branch
encodings, 647 code fixups, 9736 generated code bytes, .text 10656 bytes
(padding included), actual ELF size 37856 bytes, reader/loadable 647 of
779 actual relocation records; real independent disassembly and actual
object/symbol identity checks, genuine internal-link/run42. Compile
elapsed 76.320607 ms, front14.6077/lower-and-object56.4042/select11.4337/
encode2.11718 ms observed for the same actual workload. Two encodes
where branch shortening/padding requires them and bounded relaxation
work are directly measured; no specific deterministic redundant work
found, so no speculative performance changes. Actual resource/structural
reader failures are controlled rejections without stale artifact
publication. Independent WSL joint acceptance separate receipt.
