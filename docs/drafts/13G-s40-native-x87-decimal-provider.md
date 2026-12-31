# S40 G1 actual selected x87 strtold provider, CP48 draft

Actual original CP47 number_literal.cpp21948 B crossed memchr to
std::strtold semantic undeclared at 571:29..31, rc1 2.336104981 s,
no object. The genuine existing selected cstdlib float_parse.obj has
strtof/strtod/atof only. Other actual original sources use strtold for
LowIR literal roundtrip/full consumption and MIR precision. Do not
substitute binary64 or host C library. Existing dev lexer interchange
parser accepts known grammar, not C endptr/errno/NaN semantics; no new
runtime dependency on compiler source.

The exact shared ASCII scanner, signed zero, decimal/hex lexical
consumption, incomplete exponent, inf/infinity, nan(payload) and
existing range/errno policy remain. Keep existing binary32/64 128-limb
810-digit decimal capacity and bit encoding/rounding path; only
parameterize fixed integer capacity and representation-specific
result policies. The x87 selected route is guarded Linux x86-64,
64-bit significand, max exponent macro16384, sizeof(long double)==16
and radix2. x86-64 is little endian. No other long double ABI or fenv
rounding claim. This is the selected C-locale nearest-even contract.

## Exact integer bound

x87 p64, bias/emax16383, min normal exponent -16382, least subnormal
2^-16445, least halfway boundary 2^-16446. Any positive finite
rounding midpoint is m*2^q, odd m < 2^65, q >= -16446 (including
max-to-infinity midpoint). If q<0, the exact terminating decimal
significand is m*5^(-q), at most ceil(65*.30103 +16446*.69898)=11515
digits. For q>=0 the integer has at most4933 digits, smaller.
Keeping 11520 significant digits with a nonzero sticky bit therefore
cannot straddle a midpoint except an exact retained-prefix tie; the
sticky bit resolves that tie. Retain hex128 digits (512 bits), much
more than the 65 significant halfway bits.

Let decimal top = power+significant-1. A positive value with top>4932
is certainly beyond x87 max; top<-4952 is certainly below half
min-subnormal. Keep the conservative closed interval [-4952,4932]
for exact ratio conversion. With significant<=11520, power>=-16471.
Integer kept digits require <=ceil(11520*3.322)=38270 bits. For negative
power denominator 5^16471 < 38247 bits (log2(5)<2.322). For positive
power, numerator <=10^4933 so <16388 bits. Ratio alignment and
subtraction/one-bit doubling add at most two bits: normalized
numerator <2*denominator, subtraction leaves <denominator and doubling
returns <2*denominator. Fixed 1280 32-bit words =40960 bits suffice,
no dynamic owner. Checked capacity and shifts; unexpected x87 bound
failure traps rather than silently return an approximate value.
Existing F32/F64 operations retain previous growth behavior and no
extra per-digit helper call.

x87 significand accumulates at most64 one-bit shifts; midpoint
comparison rounds nearest-even incl sticky. When rounding all-one
significand, explicitly carry into next exponent and restore integer
bit (no unsigned wrap mistaken for zero); range-check exponent.
Subnormal count reduction reaches count0 at half least subnormal;
rounded hidden/explicit integer bit becomes min-normal exponent1.
Pack sign+15-bit biased field and explicit integer significand in
actual valid 80-bit object representation, initialize sixteen bytes
with six zero padding bytes before copying into long double. ABI may
not preserve padding at the caller, test only its ten meaningful
bytes. Actual ABI must compile/link/execute before claiming support.

## Actual planned controls

28 x87 runtime checks: decimal precision beyond binary64, exact
halfway and just above, hex odd/even ties, finite max, carry overflow,
min normal, max subnormal, subnormal-to-normal halfway, least
subnormal/half/above, decimal coarse range, actual 1e4000 checked
integer reference from 5^4000*2^4000 (sig d1ba8323fe558c61, exp73e6),
inf/negative NaN, signed zero, end-pointer full/partial/no conversion,
incomplete exponent and invalid hex, null end/input selected contract.
Exact generated 5^16446 decimal coefficient (11496 significant
digits), 16446 fractional positions and 25 trailing zero digits:
first true halfway rounds to zero, mutate final digit 1 beyond
11520 retained-significant cap to exercise true sticky and round to
least subnormal. No floating reference conversion used in generating
the fixture. Source limits and actual test extents are explicit.

Include the unchanged actual prior binary32/64 fixture with only
its main symbol renamed; all14 existing controls run in same target.
Actual provider direct uses the installer CSTDLIB_MEMBERS exact
ordinary Native core+errno/no-EH/nostdinc flags, source runtime include;
physical actual symbols and relocations retained for precise selected
archive validator update, no provider duplication. Consumer same
matching SDK with only two source-owned changed headers overlaid;
actual internal link explicitly takes new provider object, not old
float_parse member. No original number_literal retry until actual
provider and matching installed package gate. No tests executed yet;
no Strict/full bootstrap claim.

Gate sequencing: initially use provider-only exact actual compile and
physical inventory; root/lane2 inspect real material before any consumer
link. On acceptance a separately authorized consumer gate reads retained
provider object/dependency/typed/physical receipt; it does not compile
the provider again. No coherent SDK inclusion until actual closure.

## Actual CP48 direct provider and retained closure PASS

Provider-only raw x87-decimal-provider-cp48: exact actual installed
CSTDLIB_MEMBERS flags (core+errno, no EH/stdinc, true source headers),
ordinary compile rc0 0.401269578 s / total0.505856546 s, 21128 B
object. Zero diagnostics, complete4 input identities18073 B/6 probes;
typed1829 walk,78 type rows154 entities126 declarations303 expressions,
15 direct calls/3 template instances. Actual lowered49 functions,
807 blocks,3139 instructions,67 symbols. Physical readelf four
strong FUNC exports strtof11B/strtod11B/atof13B/strtold21B, four GROUP
sections, sole named UND cx_errno_location (existing genuine selected
errno). Actual strtold at0x210 calls real parse<long double>,
fstpt/fldt ST0 return transport; actual x87_value clears16 bytes and
writes bytes before fldt. No consumer/link/target in provider-only gate.

Retained object closure raw x87-decimal-consumer-cp48 actual PASS3/3,
total2.870601797 s. Actual consumer compile1.146662054 s,25800 B,
complete11 input identities33498 B/33 probes, typed1078 walk,
97 declarations767 expressions570 conversions72 direct calls,
zero diagnostic; actual previous binary fixture included unchanged
except main symbol rename. Internal link1.438654081 s, actual
11 objects/610 relocations,13 selected archive inputs29 members
decoded8 selected, validated57600 B executable. Explicit retained
provider21128 B reused, existing old cstdlib archive0 selected;
actual errno1/output1/stdio6 selected and genuine TLS startup
(8 TLS relocs/112 memory bytes/144 block). Target exit42 0.058530418 s,
stdout exact historical NATIVE_DECIMAL_FLOAT_PASS controls=14
binary32=3 binary64=10 atof=1 line, stderr empty. All28 additional
x87 checks passed in same target, including actual exact 16446-place
half-minimum decimal tie, then true nonzero below11520 kept digits
(sticky) rounds to minimum subnormal. No provider recompilation or
host fallback. Ordinary Native exact selected x87 conversion closure;
not Strict or full S40 self-bootstrap. Actual matching physical
archive validation and installed-only consumer are next, then original
number_literal causal retry; do not count an unbuilt selected package.

## Actual matching installed runtime and original source advancement

Matching selected CP48 installed x87 positive PASS3/3, elapsed
2.180464127 s, raw x87-decimal-installed-cp48. Actual selected
consumer compile0.820373261 s, object25800 B; 11 dependency identities
33498 B/31 probes, actual same72 direct calls. Internal link1.068000684 s,
57600 B/11 objects610 checked relocations, actual new cstdlib float_parse
member selected1 (no explicit provider object); actual target42
0.053846277 s, exact prior binary stdout/no stderr, all42 controls
(28 x87+14 affected binary) passed, no direct provider or old negatives
replayed. Actual original number_literal now ordinary compile accepted
2.290273058 s,35112 B; authorized original text_literal ordinary
compile accepted2.677325977 s,23040 B. Both actual original source
objects retained, no link/target. Raw number-literal-x87-selected-cp48.
The completed selected x87 runtime is not acceptance of the complete
lexer/preprocessor, its real next prerequisites remain in the original
literal frontier document.
