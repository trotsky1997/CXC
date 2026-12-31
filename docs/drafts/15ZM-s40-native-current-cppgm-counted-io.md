# S40 G1 original cppgm counted I/O migration design

Actual matching CP144 ordinary Native compile of the configured
entry/cxc_native (-Dmain=cxc_native_main) stopped at dev/cppgm.cpp:36:2:
the selected SDK does not supply iostream. This is not an unused
include: roughly thirty diagnostics/help sites, four telemetry reports
with measured double phase times, and the --batch-stdin getline
loop consume it. Do not add a compatibility stream facade or suppress
telemetry, error text, line handling, or flush behavior.

## Exact bounded provider and source draft

Use existing real cxc::support::byte_output::stdout_sink(),
stderr_sink(), write_report(), and flush(); their Native paths borrow
the selected output runtime and Hosted paths use real host APIs. No
new ostream operator shim, no synthetic return value. Existing output
stat field labels/order and numeric values remain. Counted writes
preserve byte content, including literal embedded newlines; retain
flush at each prior endl and the actual help output's prior no-endl
behavior. Batch responds once to each complete LF line (including
empty line) and to a final nonempty unterminated line, no response on
empty EOF. Use actual selected FILE stdin/fread and ferror/feof, no
whole-input allocation or line-text retention (the old line is unused).
Preserve per-response flush; avoid block reads delaying interactive
line responses. New I/O errors are distinguished from normal EOF.

The actual existing unselected sdk/runtime/include/cx/decimal.hpp
has bit-exact integer-backed significand expansion and nearest-even
digit rounding, used for the actual default stream general six-digit
rendering. The current selected SDK does not supply charconv/decimal;
do not pull the complete stream/locale/charconv system into product.
Extract underlying digit expansion/round only into a small shared
source-owned header, preserving decimal.hpp consumers unchanged.
Expose a bounded counted duration renderer for actual nonnegative,
finite binary64 values. Reuse existing raw IEEE significand/exponent,
integer expansion and nearest-even tie rule; round six significant
digits, trim insignificant zeros, general style fixed when rounded
decimal exponent is [-4,5], lowercase scientific otherwise with signed
two-or-more-digit exponent. Negative/nonfinite values are explicit
errors in this telemetry scope, not silently coerced. Use the actual
binary64 measurements already computed in the four report routines,
not integer truncation, hard-coded zero or fabricated time. No
allocation or locale to render a single bounded duration.

## Verification boundary

Targeted host differential controls compare counted finite binary64
cases to old default general precision-six text; exercise +/-0,
finite phases, positive subnormal if valid, midpoint adjacent bits,
round carry across exponent switch, precision and large/small finite
boundary, and refusal of negative/nonfinite values. A genuine selected
Native compile of the same formatter/line fixture and actual native
output/FILE provider verifies emitted bytes/flush/empty EOF, multiple
LFs, unterminated final line and actual source dependencies. Then
one causal original cppgm source compile with unchanged configuration
except source-owned I/O migration. Preserve all new genuine first
diagnostics. No current whole-CXC claim, Strict, link or replay.
The isolated source draft migrates 39 exact insertion statements and
the batch loop, including eight explicit measured duration parts.
The shared extracted exact core is used by the unchanged decimal
representation math and the scoped duration renderer. Only factor-of-two
removal swaps from std::countr_zero to the same bounded integer shift
loop, eliminating the unselected ambient <bit> dependency in the core.
A duration part is formatted and validated before a report is written;
negative nonzero/nonfinite refuse with an explicit runtime error. -0 is
valid zero and retains its original negative-zero spelling. Report label
and argument order are unchanged; all prior endl flushes are explicit.

The focused host unit exercises adjacent binary64 encodings and
deterministic 256 finite candidates against actual host general
precision-six conversion. The selected Native fixture has 14 exact
positive/zero spellings (including true subnormal/max finite), three
negative/nonfinite refusals with untouched destination, and five batch
input shapes plus a separate live-pipe reply-before-EOF control. Native
fixture compile/link/run must pass before a separate causal original
entry action; an actual refusal is retained rather than bypassed.
Actual focused controls passed under one current selected producer.
Host-only reference compile/link 0.249006216 s, actual 21,320-byte
image, target rc0 0.004905992 s. One actual selected CP144 Native
compile rc0 1.115992026 s, 30,584-byte ELF, strong main, 44 physical input
identities / 106,310 input bytes; dependency 56,370, typed 1,097,180,
diagnostic 383 bytes. Selected internal link rc0 0.863106210 s,
actual 74,136-byte image, verified input/image, 19 object inputs,
13 archive inputs, 8 runtime members built, text61,578 and rodata7,256.

The real selected format target returned42 in 0.000630527 s, 95 exact
stdout bytes, three invalid cases refused preserving output. Five batch
targets returned42 with exact 0/21/63/42/21 bytes for empty, LF, mixed
unfinished, final LF, raw bytes; times 0.000479135/0.000488894/
0.000509123/0.000417767/0.000494635 s, no stderr. Actual interactive
pipe target42 0.000607593 s; first reply arrived before EOF while input
remained open, two exact replies 42 bytes. No fixture replay. Raw
work/cp161-cppgm-counted-io-native. One separate actual original causal compile of the migrated
66,629-byte dev/cppgm.cpp with configured -Dmain=cxc_native_main
crossed the former iostream preprocessing frontier and returned rc1
after 5.542812310 s at a genuine semantic diagnostic
dev/src/sema/lookup.h:352:43 variable of incomplete type; inclusion
semantic_unit.h:7, program_lowering.h:14, cppgm.cpp:13. Compiler stderr
445 bytes, no object, no link/target, no successful fixture replay.
Raw work/cp161-cppgm-current-original-causal-native/receipts. No broad decimal, stream, Strict or whole CXC claim.
