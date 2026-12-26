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
