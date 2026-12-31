# S40: actual CXC diagnostic record escape validation

CP20 original CXC entry crossed linked-only GNU R_OK and reached
dev/cxc.cpp:667:34–36, undeclared std::strchr in the actual
compact diagnostic record parser, 7.712174477 s compile,
9.765628341 s outer, no original object or link.
Raw /evidence/S40/receipts/cxc-full-selected-g1-cp20-exception-boundary.

The actual FactRecords parser has two adjacent C-string membership
checks: four hex digits after the u escape, and eight exact
simple escapes otherwise. RFC 8259 section 7
https://www.rfc-editor.org/rfc/rfc8259.html#section-7 describes
these string escape spellings. This existing compact record
validation is not a general JSON parser: preserve the actual
pinned schema prefix, whole-record newline, integer-only numeric
grammar, depth32, UTF8 prevalidation and global raw NUL rejection.
The old C-string membership could include the NUL terminator
but the actual text_bytes gate already rejects raw NUL everywhere;
escaped textual u0000 remains valid.

The existing real lexer classifier IsHexDigit (char_classes.h)
is used unchanged, with explicit unsigned code-unit promotion.
An exact eight-value switch checks the other escape spelling,
no C string or locale, no new std facade. Extract the actual
FactRecords and text_bytes implementation to a narrow true
driver header; actual driver diagnostic embedding and raw
report still call those same definitions, not a substitute
parser or changed envelope. Preserve the existing UTF8 prefix
decoder and all other record grammar.

The actual direct fixture exhausts 256 values for each classifier
(512 queries), then all 256 bytes at each of four hex positions
in the actual record (1024 queries; exactly 88 accepted) and
256 simple-escape record queries (exactly eight accepted).
Uses in-place byte mutation of a fixed owner for each matrix,
no repeated record allocation for each query. Real UTF8,
escaped NUL, malformed/truncated escape, invalid prefix,
raw NUL/high byte, integer/leading-zero/fraction rejection,
nested depth boundary, consecutive records and empty input are
the true parser's own behavior. Actual ordinary Native
compile/internal link/target42, physical dependency identities,
owner acquisition/release trace and same-source precise Strict
refusal; not full JSON/Strict product acceptance.

Actual CP21 direct first gate passed 4/4, outer 3.760157857 s /
inner 3.698586493 s. Actual ordinary compile 1.128072983 s,
internal link 740.164663 ms, target42 50.957270 ms. Eleven
target groups accepted; exact 512 classifier queries, 1,024
hex record queries / 88 accepted, 256 simple / eight accepted,
actual depth32 boundary. 44 actual owner maps / 44 releases.
Typed 4,749 walk nodes, 8,377 type requests / 295 rows, 2,074
entity requests / 737 rows, 390 calls, four templates.
Dependency facts 92,321 input bytes / 29 identities / 175 probes,
54,096-byte object / 32,768-byte image, nine objects / 10
archive inputs / 22 decoded / six selected members, 1,011
actual relocations. Same-source Strict actual reject
1.688554530 s, complete 64 diagnostics (first CXN0001 selected
char_traits_core.hpp:12:1), no object. Each of four actions
executed only the expected actual compiler or local target.
Raw /evidence/S40/receipts/driver-fact-records.
No repeat of this gate or complete original CXC claim.

The subsequent CP21 original CXC probe crossed the strchr
frontier and reached dev/cxc.cpp:667:2–4, actual semantic
undeclared name at std::cout in print_stream. Actual one
original Strict compile 7.812361089 s, inventory 709 /
14,066,848 B, exit1 without object/link. Raw
/evidence/S40/receipts/cxc-full-selected-g1-cp21-assert-stack-record.
This observed frontier is from the prior mixed maintenance
candidate whose exact producer/cache correction is separately
pending; no complete Strict acceptance claim.
