# S40 actual Linux raw descriptor ABI result and signed LP64 narrowing

The genuine Linux x86-64 `native_descriptor_linux.hpp` helper shared by
CXC capture Redirect and ordinary selected system runtime previously
converted the `long` raw kernel result directly to `int` in four paths:
F_DUPFD_CLOEXEC, dup2 replacement, F_GETFD flags, once-only close. The new
private `sdk/runtime/include/cx/checked_descriptor_result.hpp` performs
exact signed-int range validation before narrowing. Every genuine valid
fd, flags result or negative errno remains unchanged; an out-of-ABI long
value now refuses with raw negative Linux EOVERFLOW (-75), the actual
existing system ABI constant. Descriptor creation, closure, retry and
sentinel rules remain otherwise unchanged. This is not a Strict syscall,
pointer view, kernel provenance or ownership/lifetime proof.

Actual previous installed candidate compile-only Strict refusal took
9.541365 ms: exact header parameter outside native scalar scope at 6:1,
actual signed guard operands unproved and cast at 8:12 outside unsigned-only
narrowing; typed caller arguments refused. No object was published. Actual
ordinary same-source LowIR observation took 8.856220 ms without execution:
`i64` actual parameter, unique typed parameter spill and loads; literal
`unary neg i64 2147483648`, signed `cmp lt` and `cmp gt`, safe false
branches and `convert trunc i32 i64` of the same actual parameter. The
source negative signed literals really lower to actual unary operations,
not pre-folded constants.

New typed scope admits signed LP64 parameter/literal values in same-TU
concrete non-constexpr runtime source, direct parameter signed comparison
to representable literal and explicit signed narrowing of the unique
actual direct parameter into int. No generic signed wide binary or unary
arithmetic, signed wide return/local storage, templates, arbitrary
conversion, wider borrow or cross-unit assumption. A negative signed-long
literal is a separate source-selected actual representable unary negation
proof, never an arbitrary computed negation. Source/LowIR identities are
checked separately for signed comparisons, literal negations and narrowing.
Actual LowIR tracks exact immutable parameter provenance from the one-write
spill; no escaped/reassigned parameter slot is a candidate. The signed
literal's actual value identifies a safe lower or upper compare edge. Both
bounds of the same parameter must hold on every actual CFG path at the
real narrowing, including conservative intersection at merges. Actual
ABI/MIR/machine and ELF obligations remain required. Work, guard and typed
counts are reported independently. Current direct source fixture uses 11
pure values including actual errno, exact integer extrema and neighboring
out-of-domain values; no descriptor syscall or huge allocation in this
helper witness. Existing selected actual descriptor/provider integration
remains a separate genuine runtime gate.

Direct LowIR unit covers exact safe false/true edges, absent upper/lower,
wide bound, wrong edge, merge, mutating spill and invalid signed negation.
Actual source runner includes compile, internal link/run42 and five guard
refusals. Independent wider boundary relay and stale-guard negative
separate. Current actual combined producer tests pending. No full S40
self-bootstrap claim.

Actual joint maintenance configuration restored from previous durable
cache/source. Unique incremental 9 CXX actions and one link,
16.471394119 s; actual compiler 39,199,576 bytes. Explicit combined
platform/list runtime SDK actual first installation accepted in
410.253606 ms, 39,438,773 installed bytes. Real platform provider object
3,992 bytes, archive 4,372 bytes/one member, selected single 1,673-byte
header and provider compile 14.192768 ms. Actual selected freestanding
headers now nine / 15,597 bytes with initializer_list; actual vector
three / 39,463 bytes. No Native self-bootstrap generation claim.

Actual focused Strict source CLI first 8/8 in 84.781403 ms; compile
8.927526 ms, actual internal link 3.511230 ms, actual program exit 42 in
0.471905 ms. Eleven actual boundary calls. Two actual signed LP64
comparisons and two guard edges, one actual narrowing, six actual
representable signed literal negations, all exact source/LowIR counts
matched. Eighteen integer checks all proved, 460 work steps and 177
state cells; CFG 85 nodes, 84 edges, 86 node and 85 edge visits, 39
blocks, 83 instructions. ABI two functions, eleven calls, twelve
parameter and 27 return checks; machine 94 instructions/365 code bytes;
actual 3,496-byte object, all LowIR/ABI/machine/ELF accepted. Five source
negative controls actual return 1, precise CXN0001 `signed LP64 descriptor
narrowing lacks both proved bounds on the same actual parameter on every
CFG path`; no object publication. No actual descriptor syscall.

The first independent direct LowIR unit assertion failed (rc -6,
3.231928 ms; unit link 1.483166773 s). Inspection of the unit's artificial
negative immediate versus the text parser's actual signed high word
showed mismatch with the genuine source's observed explicit `unary neg
i64 2147483648` representation. Only the true-edge fixture's lower-bound
literal representation was changed to the actual Neg + signed ge shape;
added case-index diagnostic. No product change or wider physical literal
admission. Corrected actual direct unit 10/10, link 1.526596119 s, execution
3.838773 ms. Both raw unit attempts preserved. Actual installed platform
and independent signed consumer next on identical actual candidate.
