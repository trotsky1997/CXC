# S40: actual private scalar TLS proof boundary

This is one necessary compiler capability for the current self-bootstrap
frontier, not a compiler self-build. It cannot authorize the errno pointer
API, arbitrary thread-local objects, dynamic initializers, concurrent code or
external/interposable TLS. The initial-thread Native executable runtime is
the existing real ELF static TLS startup. No host frontend or replacement
runtime is used.

The prior actual ordinary witness identified local TLS i32 initialization,
two direct typed LowIR address/access pairs and x86-64 local-exec
FS-base load, TPOFF32 add, one exact full-width access. The new proof connects
source-private scalar literal initialization and direct typed read/write
identity to the actual LowIR global, exactly one nonescaping full-width
access per TLS address, each actual function's accesses per symbol, and
distinct real local ELF TLS regions with corresponding initial bytes. At
machine admission the relocation, address sequence and one immediate
full-width access are required as a unit; unrelated FS memory, unknown or
extra relocation, branch into the sequence and any unaccounted access are
refused. Existing scalar rule analysis remains required. Counters are
observed source/LowIR/ELF/machine events, not capacities.

Direct validator unit uses the observed encoding, only in memory (negative
objects are never serialized/executed). The real focused CLI compiles actual
private TLS, links the actual object with Native internal linker and checks
target result 42 and reported runtime TLS startup/relocations; dynamic
initialization, address escape and block-local TLS refuse without object
publication. Separate independent workload covers multiple i32/u32 regions
and actual larger access work. Full self-bootstrap stays blocked.

Actual joint compilation and test receipts to follow.

## Actual current candidate

The single shared normal maintenance CXC increment compiled 80 C++ units and
linked successfully in 54.772564346 s (not Native self-bootstrap).
Fresh core SDK install 91.581481 ms. Direct actual focused test first pass
59.447193 ms: actual Strict compile 6.123145 ms, source i32 TLS declaration1,
reads1/writes1, matched actual LowIR1/1, addresses2, physical region1, exact
machine relocation witnesses2. Actual object 2736 B, 14 CFG nodes/14 visited
nodes, machine 2 functions/21 instructions. Actual internal link
3.493975 ms, runtime TLS startup true, file4/memory8/block24 B, two actual
TLS relocations, total18 relocations; actual executable target42 in
0.310596 ms. Dynamic init actual CXN0001 at 2:1, local TLS CXN0001 1:12,
address escape CXN0001 2:12 plus actual CX1003 2:29, no objects.
Actual direct production machine unit build1.328243641 s, run2.345025 ms;
one exact observed-encoding witness and nine controlled refusals pass.
No CXC producer correction/rebuild needed. This does not prove the pointer
API or the full original compiler entry.

### Independent workload correction (actual first refusal retained)

The independent four-private-region test was not accepted on the first
candidate: actual Strict compile rc1 in 146.443756 ms, machine proof at
main byte0. The sole necessary ordinary emission of that **unchanged**
source (not execution, not Strict proof) identifies the existing selector's
folded full-width comparison:
`64 4c 8b 14 25 00 00 00 00; 49 81 c2 00 00 00 00; 41 83 3a 11`
(local-exec address, exact TPOFF32 at +12 for the actual local TLS symbol,
then `cmpl $17,(%r10)`). The former validator only accepted materialized
load/store; it omitted this actual read. The correction admits exact /7
CMP r/m32 imm8 or imm32 with direct r10 base, no displacement, same actual checked
per-function and per-symbol read identity, full immediate and no extra
relocation. Other ALU write groups, displaced/wider access, wrong read/write
contract and truncation remain refused; the complete sequence remains
one guarded branch entry. No general segment access or source scope expansion.
Focused machine unit adds positive signed/unsigned comparisons and negative
controls (in-memory only). Actual corrected build and same unchanged
independent fixture receipts to follow.

Exact retained actual disassembly of the ordinary 8064 B object: all 132 TPOFF32 sites have direct r10 followers: 52 CMP /7 imm8 (4 B), 16 CMP /7 imm32 (7 B), 64 MOV /0 imm32 (7 B); no other shapes. Both compare forms consume precisely the corresponding read allowance. No ordinary execution was performed and no timing was fabricated.

Actual corrected shared normal maintenance increment 6 C++ units + link
13.957607202 s, including the real SDK selection changes, new compiler
38,772,040 B. Actual focused machine unit five exact witnesses/16
controlled refusals PASS, run 2.024630 ms. Same previously rejected
independent four-region fixture on the exact corrected installed Native
compiler passed all four real actions in 1.808881769 s under dedicated WSLc.
Actual 68 reads/64 writes, 132 exact physical TPOFF32 relocation witnesses,
4 distinct local TLS regions, object 10,704 B and executable 8200 B.
Actual runtime TLS file8/memory16/block32 B, native target42; external TLS
negative refused and prior output retained. No workload weakening or
new TLS source privilege. Full compiler self-bootstrap remains blocked.
