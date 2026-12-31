# S40 actual finite Native classification and checked constant sine

Actual required original `dev/src/sema/constant_floating.cpp`
advanced past stdexcept then refused <cmath> at 3:2 in
2.902799905 s, no object/link/target. Its real functions use
isnan/signbit/isfinite, plus ConstantSine float/double/x87 and
binary128 conversions. Existing SDK cmath facade uses include_next
and is not a Native implementation. Existing real math_trig.cpp
owns bounded binary32/binary64 approximation for |x|<=2^20 with
documented 2e-6f / 1e-12 absolute budgets, not arbitrary finite
sinl/correctly-rounded libm.

Finite selected <cmath> exposes real float/double/x87 classification
(isnan/isinf/isfinite/isnormal/signbit). Binary32/64 use actual
typed bit_cast, x87 runtime reads only ten meaningful canonical
target bytes using actual memcpy; this avoids using FP comparisons
as classification of NaN. x87 constexpr uses the actual CXC
classification evaluator on constant values. No noncanonical x87
encoding, explicit fenv/trap mode, integer overload, generic math
library or full Strict claim.

Actual existing binary64 reduced_pair body is moved unchanged to
the shared math_trig_reduction.hpp, preserving constants and
evaluation order for existing sin/cos/tan/sincos provider. Its
old explicit bounded errno/NaN semantics unchanged; bound equality
is checked. New extended reduction uses the same exact 33-bit high
pi/2 split, a full-precision low part, long double nearest
quadrant, and alternating sine/cosine degrees25/26. New
`cx::rt::try_sine` overloads explicitly reject nonfinite/outside
|x|<=2^20, preserving destination; preserve exact signed zero.
Float/double use the existing double working path, x87 returns a
bounded approximation. No standard sin symbol is offered by this
finite cmath header.

## Conservative distinction between approximation and constant

Under actual Linux x87 binary80, nearest-even, one rounding unit
u=2^-64. With argument |x|<=2^20, rounded 2/pi coefficient,
multiply and rounding of +/-0.5 can move quadrant selection by at
most about 3u*2^20; q is at most 20 bits and remainder magnitude
<0.8 even if a near-half boundary chooses either adjacent quadrant.
q*high is exact (33+20 significant bits), x-q*high exact by
Sterbenz for nonzero q (same sign, ratio within 2; zero q trivial).
Low-part constant/product errors below 2u*2^-13; final reduced
argument rounding below u. Thus reduced argument error below
2u, and sine/cosine Lipschitz bound preserves that absolute error.
For |r|<0.8, nonconstant cosine absolute terms sum below 0.34,
sine below 0.1. Squared/factor/term rounding combines at most
about 40u relative over 13 recurrence terms (small exact integer
denominators); absolute term contribution errors <14u cosine /
4u sine. At most 13 partial additions with sum magnitude <1.4
give <19u absolute rounding (tiny underflow terms far below u).
Alternating truncation at degrees25/26 <u; margin 64u
(2^-58L) conservatively covers argument, term, sum and neglected
tiny absolute rounding. This is a bounded nearest-even profile,
not general libm or a proof under a changed rounding mode.

The production Native ConstantSine does NOT publish that
approximation as an exact constant. The separate try_constant_sine
accepts signed zero or tiny identity: |sin x-x|<=|x|^3/6, below
half the smaller adjacent representable spacing for binary32
|x|<=2^-14, binary64 <=2^-29 or x87 <=2^-34 (subnormal spacing
no smaller relative to input). For other binary32/64 finite
bounded inputs, extended approximation +/-2^-57 enclosing interval
accounts for endpoint rounding; both endpoints must cast to the
same actual target value and zero sign. Otherwise explicit failure,
and existing ConstantInterpreter refusal remains visible. Wider
x87 inputs cannot be certified by an x87 approximation and refuse
constant fold; binary128 only exact signed zero, no pretend x87
conversion as binary128 proof. Existing hosted source branch
unchanged. Runtime approximation remains explicitly distinct.

Actual direct gate: independent 100-digit Decimal Machin pi and
alternating reference for 12 exact binary-valued arguments from
0.125 through +/-2^20 and near bound, exact independently rounded
f32/f64 bits; samples validate, not establish the above global error
argument. Actual runtime classification normal/subnormal/infinity,
quiet/signaling NaN and signed zero on all three types, positive/
negative domain and precision-refusal destination preservation,
tiny exact constant proof; physical x87 instructions and absence of
external libm/classify symbols in new actual object, genuine internal
link/run42. Actual changed existing trig provider separately compiled,
linked and exercised against the new shared reduction; existing
bounded errno/refusal retained. Unsupported full std::sin and Strict
proof fail closed. No actual self-bootstrap generation yet; actual
direct execution pending.

Actual first direct PASS all 12 recorded actions, outer1.653163002 s.
Independent 100-digit Decimal reference generation and exact fixture
match in 0.024497066 s (12 genuine binary-valued cases, including both
signs of 2^20 and near-boundary 1048575.75). Actual bounded math Native
TU compiled in 0.126153960 s to 32688 bytes, read-only actual symbol
and instruction inspections 0.183207941 / 0.091367784 s confirm the
required physical x87 operations and no external math/classification
symbols. Actual internal link0.218293164 s (2 objects,230 relocations,
20480-byte executable,22 archive members decoded/0 selected), target42
0.006232854 s and zero ambient output. Actual existing shared trig
provider regression separately compiled provider7936 B /0.051002497 s
and consumer8184 B /0.067679637 s; actual internal link0.283970455 s
(4 objects,137 relocations,12288-byte executable,22 archive entries
decoded/1 selected), real target42 0.006110749 s. Actual unsupported
full std::sin refused at unsupported.cpp:2:19 undeclared name,
rc1 0.026148708 s, no object; same-source Strict refusal rc1
0.173943843 s, 64 actual CXN0001 diagnostics, no object. This proves
the specified bounded classification/sine scope and affected shared
provider regression on the existing real compiler. No general libm,
selected SDK installation, original production constant evaluator
acceptance or full Native Strict product generation claimed.

Actual unique joint maintained candidate first pass 429 configured
dependent CXX actions + link in 170.150641367 s (real shared
lowir/program.h dependency change; not a full baseline build).
Compiler 39,401,136 B. First fresh selected combined runtime install
accepted in 591.910241 ms, total 39,786,378 B with actual 23 selected
freestanding headers 51,878 B. The four real math headers are
header-only, no external libm or new runtime archive. Actual
stdexcept prior exact physical archive remained 31,880 B object /
34,624 B archive. Genuine installed math consumer and actual
original constant_floating source probe remain separate gates.
Not a complete Native Strict self-bootstrap generation.

The matching actual selected installed bounded math positive gate
first PASS in 0.786218013 s, exactly three native process actions
and two read-only physical inventories. Actual installed compile
0.306958591 s, 32688-byte object, 12 physical identities / 21737 B /
33 probes including all four selected math headers. No source wrapper
overlay. Physical undefined-symbol and x87 inventories
0.039790649 / 0.042844414 s; no external libm/classifier dependency.
Actual internal link0.248644547 s (2 objects,230 relocations,20480 B
image,22 archive entries decoded/0 selected), target42 in
0.007529738 s. Prior independent reference, old provider direct
regression and negatives remain separately retained, not repeated.
The actual required sema original source now reaches genuine
Strict proof after crossing cmath, rather than missing header;
that separate source refusal is not accepted selfhost.
