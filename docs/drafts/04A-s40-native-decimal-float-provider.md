# S40 CP24 real locale-independent float provider prerequisite

Actual CX original source crossed JSON byte profile to
vendor nlohmann/json.hpp:7030:2 <clocale>. Lexer uses
localeconv to rewrite decimal dot for C conversion; current
default binary32/64 serializer already uses genuine Grisu2.
RFC 8259 section 6 https://www.rfc-editor.org/rfc/rfc8259.html
requires ASCII dot in JSON number grammar. No fake locale
API, no ambient locale mutation or Native host fallback.

Existing SDK source float_parse.cpp, float_parse.hpp and
math_binary.hpp already implement fixed 128-limb exact
binary32/64 ratio-to-nearest-even conversion, decimal
and hexadecimal syntax, precise end pointer, actual errno
for out-of-range and signed zero/subnormal/overflow. Scoped
direct CP23-selected Native provider compile and actual
consumer link/run before any selected archive changes.
Controlled decimal bit patterns and midpoint neighbors,
subnormal minimum/overflow/signed-zero, exact end pointer,
comma remains unconsumed, errno preservation, no conversion,
and existing atof. Actual ELF exports/relocations/raw
physical closure retained. This is real conversion provider
only, not complete vendor JSON parser/serialization or
general long double. Package only on genuine actual result.

Actual direct current coherent CP23 selected Native provider
PASS4/4 first 2.495963538 s. Raw decimal-float-source:
existing provider compile .665885563 s, 12464-byte ELF,
4 actual inputs; consumer compile .689206952 s, 4280-byte
ELF, 11 actual inputs; actual internal link .848127937 s,
11 objects/475 relocations/32928-byte executable, selected
errno1 and output1, EH0; target42 .020332638 s, actual
14 controls marker. Real decimal midpoint ties/neighbors,
binary32/64 subnormal and signed zero, overflow, max double,
comma end pointer and errno verified as authored. Physical
provider 18 sections, 30 symbols, strong strtof11B,
strtod11B, atof13B, only undefined cx_errno_location.
Actual four weak function COMDAT groups: from_bits<float>
26B, quiet_nan<float>25B, from_bits<double>27B,
quiet_nan<double>37B; corresponding quiet_nan groups each
own matching same-width from_bits relocation. Local string
literals14B, no data/TLS/lifecycle. Direct actual internal
link proves this object, not automatic archive acceptance.
Selected package must validate exact material or use a
genuinely scoped internal-linkage implementation; no broad
COMDAT waiver or CP24 unrelated runtime fix.
