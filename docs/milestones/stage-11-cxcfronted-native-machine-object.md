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
