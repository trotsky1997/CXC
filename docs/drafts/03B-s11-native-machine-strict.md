# S11 Native machine/object publication proof (draft)

Scope: `native-machine-scope-v1`, `fullStrict:false`. Keep the actual
S01–S10 typed source, effect/borrow/lifetime/field-region and CFG/LowIR
initialization proofs. Native Strict Linux x86-64 CPU source has a
separate **actual post-selection machine/object** gate before any usable
output. Other architecture machine proof is explicitly unsupported;
ordinary Native target implementations remain distinct. No external
frontend, no fabricated machine facts, no arbitrary user code execution.
This is encoding/ownership/structural/control proof, **not** proof that
all emitted instructions are semantically equivalent to validated LowIR,
or full register allocation, physical pointer provenance, stack lifetime,
ISA, source-level UB, ABI, linker or unwind semantic proof (later work).

## Actual emitted ranges and checked encoding

Use the actual ObjectCompiler retained emitted Function ranges, joined to
real LowIR and object symbol identities by the driver. Validate section,
symbol and range bounds and ownership, duplicate/overlap, exact code
symbol extent, complete covered executable bytes. Each emitted function
is decoded at most once, starting at its real range and ending exactly
there. Interfunction gaps must be actual inert assembler NOP or trap
alignment padding; arbitrary executable bytes outside owning ranges are
rejected. Trap alignment is never a branch destination. No user inline
assembly, indirect transfer, unknown/privileged/opaque opcode, RIP
relative or unowned absolute data-memory form in this initial closed
scalar source scope. Supported x86 scalar encodings validate canonical
prefix, REX, opcode-extension, ModR/M/SIB mode, access operand width,
immediate/displacement length and 15-byte instruction bound, with actual
GPR encoding rather than guessed textual operands. Reuse actual producer
NOP forms (only the recognized inert alignment forms). Reject unknown
width/prefix/operand/control shape rather than approximate instruction
length. A function cannot fall through its actual owned range.

Every direct local branch must reach an actual decoded instruction start
in that same function. A direct call or unconditional tail transfer may
also target an actual owned complete function entry, either from its
real relative displacement or the exact PC32/PLT32 relocation field with
the proper next-instruction addend and defined function/section identity.
No branch to an instruction interior, padding, out-of-range memory,
unknown target, duplicate or unmatched text relocation. Metadata/unwind
relocation *structure* is validated separately (known width, nonoverlap,
section range and real symbol index), not claimed as a control transfer
or link semantic proof. Actual structural roundtrip/output-byte
publication verification belongs to the driver; the checked actual bytes
are used for output, not a second regenerated object.

Resource bound: 64 MiB total section data, 1M section/symbol/relocation/
range/group entries, bounded per-instruction decode. One sorted extent
or relocation order per section; one linear pass per owned code region,
bounded local byte-start map and direct-entry identity lookup. Actual
report exposes machine functions, decoded instruction/byte counts,
branch/relocation/section/symbol checks, actual selected MIR instruction
count, pruned actual function count and serialized object size. The two
validated booleans are set only after the corresponding actual stage;
source rejects publish neither an accepted proof nor object. No
synthetic estimates, no independently generated object substitute.

Authoritative encoding/relocation references:
[Intel SDM volume 2, instruction format](https://cdrdv2-public.intel.com/843847/253666-sdm-vol-2a-dec-24.pdf),
[x86-64 psABI](https://gitlab.com/x86-psABIs/x86-64-ABI).
The existing 55 actual accepted S10 ELF objects were inspected read-only
with objdump: actual emitted scalar MOV/LEA/ADD/SUB/CMP/TEST/INC/XOR,
MOVSXD/MOVZX/SETcc, JMP/Jcc/CALL/RET/PUSH, int3 interfunction alignment
and actual PLT32 direct-call relocation with addend -4. That is existing
input evidence for the scoped decoder, not S11 actual passing proof or a
new performance baseline.

Tests: real product validation entry in
`dev/tests/native_strict_machine_unit.cpp` using bounded nonserialized
in-memory object/range positives and controlled invalid encoding,
width/address mode, branch instruction boundary, ownership, relocation,
section/symbol/group/resource/target cases; invalid cases are never
written as executables or executed. Independent actual public CLI
`dev/tests/native_strict_scope_cli.py` verifies real Native machine
counters and object size on all inherited accepted source cases, actual
control/relocation checks in direct-call and named-jump execution, and
unsupported architecture fails closed without object or accepted report.
Initial/final actual timing and receipt pending sole shared build.

## Actual exact S11 receipt

Actual shared compilation initially reached the standalone PA24 native
tool link with an omitted implemented helper link dependency
(24350.499ms, exit 2). Corrected source-set wiring and resumed existing
objects; actual lowir2native, cxc and cppgm linked, 4676.377ms, exit 0.
The actual validator source itself needed no correction. No additional
compiler build for our unit/CLI.

Actual 26/26 direct production validator units passed (private unit
compile/link/run 1.457s). Four positive in-memory cases checked actual
complete scalar/branch/NOP/direct-relocation+metadata representations;
22 controlled invalid shape, bounds, target/relocation, ownership or
architecture cases rejected. Negative test bytes remained in memory,
not serialized or executed.

Actual public Native compiler 151/151 CLI observations passed in
3.620s: 55 lawful real ELF objects, verified serialized byte-size, actual
CXC internal links and expected executable results; 75 genuine Strict
source/CFG rejections and 21 frontend/route rejections, including the
actual unsupported AArch64 Strict invocation. Its real error is
`Native Strict requires one Linux x86-64 CPU C++ source with -c or -fsyntax-only`.
No rejected source published an accepted machine/object report or
usable object. For valid cases both actual validation booleans were
true, not inferred from successful source analysis.

| Actual source | Machine functions | Decoded instructions | Code bytes | Direct branch checks | Relocation checks | Actual object bytes |
|---|---:|---:|---:|---:|---:|---:|
| direct-call | 2 | 13 | 51 | 3 | 20 | 2792 |
| named outer jumps | 1 | 33 | 151 | 10 | 12 | 2584 |
| two distinct scalar-field objects | 1 | 20 | 96 | 6 | 12 | 2488 |
| single first-byte class | 1 | 3 | 14 | 0 | 12 | 2352 |
| readonly local | 1 | 8 | 39 | 2 | 12 | 2368 |

Across the 55 corresponding lawful **actual** emitted objects:
82 retained machine functions, 751 decoded instructions, 2937 actual
code bytes, 190 checked direct branch sites, 883 actual relocation
checks (including separate nontext metadata/unwind), 401 section checks,
428 symbol checks, 863 actual selected MIR instructions, 0 pruned
functions in this workload, and 146600 actual serialized object bytes.
Those are actual output/work counts, not estimates, whole compiler
semantic equivalence, stack/ABI proof or a wall-clock speed improvement.
The separate optimized/unoptimized and structural object/reader
instrumentation belongs to the other S11 implementation lanes.
