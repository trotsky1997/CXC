# S40 actual driver Unicode prefix and bounded readonly four-byte view

The production driver `dev/cxc.cpp::utf8_length`, used by actual diagnostic
`text_bytes` and `quoted`, now delegates the existing Unicode scalar prefix
rules to `support/utf8_prefix_length.h`. ASCII remains the prior direct
fast path. Non-ASCII reads at most four actual available bytes from the
existing owning string, into one initialized four-byte lexical snapshot,
with no dynamic allocation or full-string copy. The helper rejects empty,
oversized, truncated, overlong, surrogate, out-of-range and invalid
continuation prefixes; valid prefixes return their exact byte count.
NUL remains a valid UTF-8 scalar, with the existing separate diagnostic text
NUL prohibition unchanged. The actual prefix constraints correspond to the
[RFC 3629 UTF-8 byte-sequence syntax](https://www.rfc-editor.org/rfc/rfc3629#section-4).
This is not a proof of dynamic string storage, arbitrary pointer views,
copy loop, allocation, or outer driver caller.

Actual previous installed candidate Strict refusal took 18.361292 ms:
array reference parameter outside scalar scope and actual caller owner
borrow rejection; initial byte local declarations also outside coverage.
The production helper now uses existing proven byte-to-int promotion.
Actual ordinary same-source LowIR observation (8.627661 ms, no execution)
has exact `ptr [pass=by_address, object_bytes=4]`, parameter spill and
reload, four `index inbounds u8 [projection=array_element]` literal offsets
0..3, exact one-byte loads and unsigned-byte promotions, and eleven actual
calls passing a direct local four-byte object address. Strict initializers
retain prior explicit per-cell physical region lowering instead of ordinary
constant aggregate copy. The isolated Cloud task directory was lost on
reconnection after authoring. These two historical observations are known
from the actual tool transcript; the original files are unavailable. The
source/tests were replayed from the visible tool write transcript, and the
previous compiled configuration restored from its durable actual cache.
No replacement historical receipt or repeated baseline was fabricated.

The new same-translation-unit scope permits only an unsigned-result
concrete runtime function with readonly reference to exactly four unsigned
bytes and one unsigned scalar argument. The typed parameter and return,
array extent and one-byte elements, actual source call direct initialized
local nonconst owner and exact const qualification binding must match;
no raw view/pointer, forwarding, arbitrary loop, active loan, mutation,
escape, cross-unit or mixed mutable/TLS scope. The callee's read-only
actual reference is projected with a literal 0..3 index; source identities
for each byte offset and each actual caller/callee/owner are reconciled
with LowIR. LowIR requires actual exact param spill and reload, proven
constant inbounds index, one-byte load, no unrelated pointer use; at every
call all four actual local array region initialization facts must hold on
every actual CFG path. ABI object extent four, machine and ELF verification
remain required. The actual helper's availability guard controls semantic
use of available source bytes; physical safety does not depend on claiming
a dynamic extent because the fixed snapshot is wholly initialized.

Direct LowIR tests cover actual full/partial initialization, wrong owner
projection, in/out-of-range physical read, dynamic index, writable cell and
forwarding refusal. Real production helper fixture checks eleven boundary
prefixes and five source refusals; independent varied RFC3629 larger fixture
separate. Actual tests/build observations to follow. No complete standard
library, dynamic owner Strict or complete self-bootstrap claim.

Actual joint maintenance candidate after configuration recovery: 9 changed
CXX actions + one link, 15.732830340 s, 39,054,120-byte compiler. Selected
freestanding-runtime first install accepted in 346.980549 ms, physical
39,216,190 bytes total with the newly selected six real string headers
47,662 bytes; no additional string archive. This is not a Native
self-bootstrap generation.

Actual focused production UTF-8 view Strict gate first pass 8/8 in
88.781832 ms. Actual compile 12.868194 ms, internal link 3.862953 ms,
execution 0.280430 ms returned 42. One actual checked view parameter,
eleven source calls matching eleven actual LowIR calls and all 44
owner-cell initialization obligations, four actual source byte offsets
matching four physical read projections. Eight exact initialized arrays,
32 physical byte regions, 32 actual corresponding field writes. Two
functions / two initialization partitions; 256 CFG nodes, 268 edges,
446 node and 494 edge visits, 79 blocks, 254 instructions. Actual ABI
two functions, eleven calls, 24 checked parameters, 36 checked returns;
machine two functions, 208 instructions, 774 code bytes, 67 branch checks;
actual object 4,152 bytes. LowIR/ABI/machine/ELF validations accepted.
Dynamic index precise CX3003, literal out-of-range CX3001; partial owner,
forwarding, raw escape precision CXN0001; all five actual return 1 and
no object published. Direct LowIR actual unit 8/8 first pass, compile/link
2.006619414 s, unit execution 4.103620 ms. Current raw evidence preserved
separately; no fabricated historical files. Independent moderate test and
actual selected string consumer follow on the same real candidate.
