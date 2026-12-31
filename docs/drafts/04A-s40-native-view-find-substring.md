# S40 G1 selected char view counted forward substring search

CP68 actual original cxfmt_lexer.cpp matching CP67 crossed move to
source201:34-39 no viable function for source.find("*/",p+2).
Actual 2.226120431 s rc1, no object/link/target. Raw
/evidence/S40/receipts/cxfmt-lexer-original-direct-utility.
The same actual lexer searches a raw-string closing delimiter (max
16 delimiter bytes plus closing punctuation) at source235; its owning
string argument is a separate conversion dependency, not added here.

Implement exact selected find(counted view,pos=0) and C-string overload
using the existing checked NUL-terminated constructor. Standard
[string.view.find], https://eel.is/c++draft/string.view.find:
first matching index at or after pos, empty needle valid at any pos<=size,
npos for no match/out-of-range. Check position and remaining extent
before subtraction and access; single byte uses existing char search;
finite first-match character-traits equality loop stays within live
extents, no owning copy or allocation. No further overload/implicit
owning conversion or broad complexity/conformance claim.

The earlier CP56 direct char fixture intentionally refused the then
unavailable find("bc") (raw /evidence/S40/receipts/view-find-char-source).
Current selected capability intentionally supersedes that exact historical
negative; change only its source to still unsupported three-argument
find("bc",0,2), no old test replay. The current direct runner consumes
that exact updated negative source once; rfind historical negative stays
unchanged. Actual fixture covers comment terminators/unterminated,
counted raw delimiter, overlap, empty/npos/position bounds, counted
NUL/high and same-owner mutation, result type/noexcept; actual selected
dependency/typed/ELF/link target42 zero allocation, distinct false
assertion, three-argument and Strict refusals. Matching installed positive
only after actual package; one original lexer causal compile later.
No full formatter/Strict/self-bootstrap claim. Measurements pending.


Actual selected Native direct six actions PASS on immutable matching
CP68 SDK, genuine current header 10719 B overlay. Compile
1.287969103 s, 10416 B ELF, 23 actual inputs,
22 static assertions and ordinary typed acceptance.
Internal native link 1.133331024 s, 2 objects, 69 relocations, 8192 B
validated image; target42 0.014275824 s zero mmap/munmap/brk and
stdout/stderr. Actual false assertion rc1 0.491277367 s, updated exact
historical 3-argument source refusal rc1 0.488404740 s, same-source
Strict rc1 1.546200209 s, no objects. Raw
/evidence/S40/receipts/view-find-substring-source. Matching installed
positive and original lexer causal pending; no prior direct/historical replay.


Actual matching CP69 installed positive three actions PASS, exact
physically selected header/no overlay. Compile 1.119813344 s, internal
native link 1.053977468 s; target42 0.013682809 s, zero allocation. Raw
/evidence/S40/receipts/view-find-substring-installed.
Actual one original required lexer ordinary Native compile matching
CP69 crossed comment substring find source201 to source234:53-55 no
viable function for the call (std::string(source.substr(...))),
2.242231549 s rc1, no object/link/target. Raw
/evidence/S40/receipts/cxfmt-lexer-original-selected-substring.
No physical lex_cpp definition yet, no replay/full formatter/Strict/
self-bootstrap generation claim.
