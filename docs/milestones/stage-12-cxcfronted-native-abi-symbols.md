# S12 CXCfronted Native ABI and symbols

Exact official S11 source milestone. Current Native ABI work covers PA9
Itanium symbol naming and relevant PA25/PA27/PA28 x86-64 SysV call/return
and object symbol contract portions, not linker expansion, exception
runtime, other targets or full ABI proof. Primary references:
[Itanium C++ ABI external names §5.1](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#name-mangling),
[System V x86-64 psABI §3.2.3 parameter passing](https://gitlab.com/x86-psABIs/x86-64-ABI),
[ELF symbol table](https://gabi.xinuos.com/elf/05-symtab.html).
Six integer argument registers precede stack eightbyte locations; fixed
integer/boolean result returns in the actual RAX register width. C linkage
and entry names remain unmangled, C++ function identity derives from the
actual canonical ABI graph and production Itanium encoder, not hand-coded
spelling or host fallback.

## Current proof boundary

Current native-abi-scope-v1 is closed direct, concrete fixed scalar
int/unsigned int/bool/void boundary; preserve the preceding source, borrow,
constant, object, CFG and actual machine/ELF proof. Actual typed semantic
functions join to original lowered symbol and signature identity: check
fixed arity, exact scalar canonical parameter and result types, no hidden
memory-result/by-address/unknown classes, preserve actual emitted ABI
name from the existing mangling operation. No second mangling computation:
track actual function-symbol cache requests/hits/misses and the encoder's
real substitutions/output bytes. Local fallback names are distinguished
from externally visible C or Itanium names. Actual final object symbol
name, binding and visibility must match source identity and the already
verified physical machine range and serialized object.

Use the actual selected MIR entry parameter/return parts and direct call
boundary records produced in argument staging, not guessed target
registers or a duplicate classifier. Independently verify expected
physical positions, scalar widths, direct call identity, actual argument
register mask, stack slots/area, return register/value contract and ABI
frame restrictions. Counts of checked register/stack args include both
incoming and outgoing positions; stack bytes are actual associated ABI
slots at eight bytes each in this profile. Count all selected functions
including those genuinely pruned; symbol checks cover actual retained
functions, not only counts. Fail closed for nondefault unknown ABI
conventions, variadic/aggregate/pointer/unproved external boundaries;
a separately compiled foreign callee cannot be proven safe merely from
its ABI signature. No complete ABI, inter-object Strict proof or formal
machine semantic-equivalence claim. Ordinary Native interoperable objects
are separately compiled, linked and executed; where the original PA27/28
interop check requires a host partner, that partner and the reference
test link are isolated and labeled, never substituted for the primary
Native object or product linker. The ordinary all-native external
producer/consumer program uses existing CXC internal linker.

## Functional and measured contract

Actual SysV layout construction and pre-existing per-instruction cache
instrumentation counts requests/hits/misses, actual classifies including
entry and scratch, object eightbyte visits, actual GPR/XMM/memory parts,
stack bytes, hidden sret and explicit result parts. No second traversal
for measurement. Check actual stack displacement before narrowing or
wrapping accumulated argument bytes and reject oversize alignment or area
without allocation. Direct unit tests ordinary integer, FP, mixed and
aggregate locations plus bounded failures; ordinary ABI workload
compiles two independently produced Native objects, checks actual exported
and imported symbol/relocation and returns, separately isolated reference
partner tests same ABI. Measure existing 128-byte memory class repeated
calls; only fix any concretely observed redundant classifier work.

Source-stage workspace materializes the exact published ref's complete
dev/scripts/build inputs and relevant docs, selected course source/refs
and dependencies (PA9, PA25 chosen complete basename groups, PA27/28),
not a modified or partial compiler graph; additional needed original
inputs are only obtained from the same ref. Retain all prior sources
and receipts. Actual current scoped source and tests await shared build.

### First actual integration and measured correction

The first real 144-action build completed in 133857.006 ms. The selected PA9/25/27/28 native and explicit isolated interoperability tests passed 21/21. The typed symbol/real internal link test and the affected verified-ELF regression passed. The independent workload measured 2126 object eightbyte inspections, including repeated classification of 128-byte memory-class arguments. Once size or the already-known MEMORY/X87 classification requires a stack value, scanning those eightbytes cannot influence register availability or the resulting stack plan. Move only that guard before the scan; preserve the same bounds, alignment and whole-object stack placement. The unchanged source matrix and real ABI partner tests must pass after the change. The new counter for an already-lowered indirect result records only an actual typed first parameter designated indirect_result and a physical RDI assignment in the layout. Classifier-created hidden return counts are separate.

The first Strict integration also exposed a pre-existing valid bool boundary represented physically as u8 rather than internal i1 in real LowIR. The validator now checks that actual scalar ABI representation, retaining the original source proof and rejecting unproved boundaries. The original failure and actual corrected regression receipts are retained.

### Actual final producer and ordinary ABI receipts

The necessary second source build used available four-way job capacity:
26 CXX actions, 18411.506 ms, exit zero; not a controlled parallelism
benchmark. On its exact compiler, selected original tests 21/21 passed
again (0.660710 s), real typed C/Itanium name/Native link/run42 passed
(0.055579 s, four checked functions, three actual direct calls, six
register argument positions, twelve return checks, four verified symbol
names, 3384 serialized bytes), and affected prior verified-ELF regression
including O0/O1, compile-only positive/rejections and object transaction
passed (0.075176 s). The unchanged independent primary ABI fixture
visited 40 eightbytes instead of 2126 (2086 fewer, 98.12% reduction).
Actual layout requests306/hits153/builds172, GPR219/XMM53/stack146,
stack bytes16816 unchanged, lowered SRET boundary records2 while
classifier-created SRET remains0. Independent native and isolated
reference pair each linked using the actual internal linker and returned
42. This is not a claim of a general elapsed-time speedup.

Final scoped tests passed **155/155** direct typed, **26/26** MIR ABI,
and **163/163** public CLI (58 legal actual ELF/internal link/run,
81 Strict rejections, 24 frontend/route rejections). Actual 8-argument
source proved two boundary functions, one direct call, 16 checked
incoming/outgoing parameter positions, twelve register positions, four
stack slots/32 bytes, six return checks and two actual verified symbols.
All previously admitted typed/CFG/object/machine paths retained their
actual proof; all rejected paths remain closed. Private unit times
6.633 s typed and 5.440 s MIR; public CLI 3.907 s.
