# S40: actual qualifier transition and same-TU mutable bool referent

The existing production parser qualifier handler and analyzer virt-specifier
duplicate check both select one actual bool flag via a conditional
reference, test if it was previously seen, report a duplicate if so, and
mark the flag. A common pure helper support/mark_once.h now performs the
identical test and transition on that selected reference. Both actual
sites call the same helper, no invented alternative implementation:
parser still fails on repetition; analyzer still reports the same
diagnostic on repetition; flag remains true in both cases. This does
not claim general conditional-reference or loop proof in the surrounding
full parser/analyzer bodies.

Prior exact actual Strict source compile rc1 in 23.984231 ms, actual
mark_once.h:5:1 parameter outside native scalar scope, 7:8 read and
9:5 assignment unproved, each direct local bool call refused by old
immutable-only borrow restriction. No object or target. Actual ordinary
same-source LowIR (no execution) 6.670035 ms identified the genuine one
ptr parameter, by_address/object_bytes=1, typed pointer slot spill,
full-width u8 load, branch, false-to-true one-byte store, and caller
addr of actual initialized bool slots for each of four calls.

New exact scope: same-TU direct bool-return helper with sole mutable
bool lvalue-reference parameter; only initialized lexical caller bool
owner, direct actual lvalue binding and no active shared/exclusive
loan, forwarding, pointer escape, extra borrow, cross-unit summary,
class, volatile or arbitrary reference target. Source tracks each
actual helper parameter/read/write and call/caller/callee/local owner;
actual lowered full-byte ABI by-address verified, exact caller body
slot retained from typed source. The independent existing LowIR
closure checks same actual pointer parameter/spill, byte load/store,
no raw pointer beyond the exact live referent, caller address to
actual scalar slot and caller must-initialization CFG. The actual
caller/callee/owner slot multiset and reads/writes/counts must match
the source contract; uncalled mutable bodies are refused. Existing
ABI/MIR/machine and ELF obligations remain required.

Direct production LowIR unit covers observed callee and caller shapes,
initialized and uninitialized owner actual CFG, wrong-width caller
and callee accesses and forwarded remote pointer rejection. Actual
source fixture uses the same real header, two independently owned
qualifier flags, checks first/repeated marks and nonselected state,
Native internal link and actual target42. Four source controls refuse
uninitialized owner, live loan, forwarded mutable parameter and raw
escape without object. Independent larger fixture separate. No full
compiler self-bootstrap claim; actual next candidate receipts follow.

Actual jointly frozen maintenance candidate: 14 changed CXX actions and one
link, 18.593516710 s; compiler 38,965,704 bytes. This is a maintenance
compiler, not self-host generation. Selected real freestanding-runtime
installation first pass 271.319351 ms; installed 39,079,498 bytes, with
new real output object 4,096 bytes, archive 5,004 bytes, one actual
member and one 2,277-byte header (10.966250 ms provider compile).

Actual direct production mark_once Strict seven-action gate first pass
72.710057 ms. Compile 8.717101 ms, link 3.215393 ms, target 0.260682 ms
returned 42. Exact accepted summary: one mutable parameter, four
source argument checks, one source read and one source write; four
actual LowIR calls, one real referent read and write, two initialized
functions, two initialization partitions, CFG 51 nodes/51 edges and
54 node/edge visits, 25 blocks/49 instructions; ABI two functions,
four calls/five parameter checks, 15 return checks. Machine 54
instructions, 167 code bytes; physical object 3,064 bytes; all LowIR,
ABI, machine and ELF validations accepted. Three owner/loan/forwarding
controls returned 1 with precise CXN0001; raw escape reports CXN0001
unsupported declaration plus CX1003 raw pointer access. None publishes
object. Direct actual LowIR unit 6/6, compile/link 1.861784161 s,
execution 3.197748 ms. Raw preserved for original rejection, ordinary
physical LowIR observation and first passing strict candidate.
