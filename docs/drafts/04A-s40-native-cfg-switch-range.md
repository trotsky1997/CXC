# Exact unsigned CFG selector range (S40 G1)

On the actual selected CP17 candidate the original required
opt/cfg_cleanup.cpp passed its prior Arena include, then failed at
89:9..11 (undeclared std in std::min), actual 4.054101027 s,
no object/link/target. The original already explicitly included
<algorithm>; the finite selected implementation does not claim
std::min/max. Do not bypass that selected admission.

The actual production selector is normalized to an unsigned 64-bit
bit pattern. The new owned support/cfg_switch_range.h compares and
returns one of the exact unsigned endpoint operands without
arithmetic, references, allocation, or widening; the original CFG
call site uses these two helpers, preserving the initial UINT64_MAX,
0 sentinel and all surrounding bounded phi/source checks. No generic
standard min/max facade or unrelated algorithm coverage.

The attached direct fixture compares 8 exact boundary values
(64 pairs/128 calls), checks equality/ties and independently checks
both endpoint inequalities and source membership. A further 8
transitions (16 calls) exercise the real empty initial range and
unsigned extrema. Observe real current installed Native compile and
dependency identity of the production helper, internal ELF link,
actual target42 with zero allocation, and exact same-source Strict
admission/refusal. Prior original failure and real future original
reprobe are separate; no complete self-bootstrap claim.

Actual first direct gate PASS 4/4, 1.783375481 s measured,
ordinary0.455624127 s / internal link0.919049446 s /
target0.041130195 s rc42 / Strict0.316926858 s rc1.
Genuine helper physical identity among five actual inputs8723 B,
ordinary object1968 B, internal 8192-byte ELF/2 objects/20 relocations
and 22 decoded archive members/zero selected. 64 pairs and 8
transitions completed with exact 144 endpoint calls, no allocation
or ambient output. Same-source Strict explicitly refused fixture's
array/lifetime and induction (main.cpp6:5 and12:5 first diagnostics),
zero object. No claim of complete Strict CFG source; actual original
required reprobe after changed source is separate. Raw receipts
preserved. Source helper and call site were not included in concurrent
enum-only maintenance correction.
