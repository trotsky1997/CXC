# S40 selected Native fundamental numeric limits

Current actual original CXC entry first refuses `dev/cxc.cpp:14:2`
missing <limits>. Actual driver decimal guard compares the accumulated
value against (std::numeric_limits<unsigned long long>::max() - digit)/10.
Across the compiler actual size/offset/parser bounds need real signed
and unsigned integer limits; float parsing/lowering uses binary floating
precision, infinity, NaN and finite/subnormal endpoints. No existing
owned C++ limits header; existing true Native target predefines encode
actual x86-64 LP64 integer widths and binary32, binary64, x87 extended
format sizes, precision, exponents and typed hexadecimal values.

The selected finite header is the real owned
`sdk/runtime/include/cx/native_numeric_limits.hpp` with physical
`sdk/native-minimal/freestanding-headers/include/limits` forwarding to it.
No include_next, host C++ header, or default fallback. Only concrete
fundamental specializations (bool, char, signed/unsigned char, short,
int, long and long long, corresponding unsigned types, float/double/long
double) with explicit supported member API. Generic unsupported
types remain incomplete; no arbitrary T{}, fabricated zero limits or
full library conformance. Distinct LP64 int64/uint64 aliases use their
actual underlying specialization. Target size/precision checks are
compile-time guards rather than silently using constants on other
targets. Floating endpoint, precision, exponent and NaN/infinity
operations bind to actual producer predefines/intrinsics. Standard
member semantics reference: https://eel.is/c++draft/numeric.limits.members.

Focused actual direct gate before selected SDK packaging: real installed
current Native compiler, explicit two source include roots and no
default hosted C/C++ header, actual compile/internal link/execute of
integer typed constants, binary floating material, separate actual x87
body, unsupported arbitrary specialization refusal. Ordinary Native only;
actual Strict unsupported body/float/other rules must fail closed.
No broad standard conformance, pointer, heap or full selfhost claim.
Actual direct execution pending.

Actual direct gate passed all 8 observations on the existing verified
39,310,000-byte Core producer, without maintenance rebuild or a new
installed header profile. Whole elapsed time was 7.134625746 s.
The fundamental integer and binary floating TU compiled in
0.767473751 s to 5160 bytes; actual internal native link took
2.011566857 s (2 objects, 36 relocations, 8192-byte executable, text
839 / rodata 96 / BSS 24 bytes), and target returned 42 in
0.063402503 s. The separate x87-extended TU compiled in 0.363952761 s
to 3464 bytes; actual link 1.854757566 s (2 objects, 24 relocations,
8192-byte executable, text 727 / rodata 96 / BSS 24), and target
returned 42 in 0.120352619 s. Each link decoded the real two base
archive members and selected zero; the explicit source header roots
are not evidence of installed selected component consumption. The
unsupported arbitrary specialization returned 1 in 0.013512571 s
with no object; same-source Strict returned 1 in 0.522990769 s with
actual unproved declarations and no object. Both runtime targets
had empty stdout/stderr. Selected packaging and genuine original
selfhost remain later gates; no full Strict claim.

The separate actual selected-installed positive gate then passed all six
observations with the new matching 39,310,000-byte producer content and
explicit combined freestanding runtime profile in 1.083869724 s. No
project include roots, no repeat of the accepted direct negative gates.
The real depfile records both installed `freestanding-headers/include/limits`
and `freestanding-headers/include/cx/native_numeric_limits.hpp` under
the selected SDK sysroot in each TU; the fundamental TU has eight physical
dependency identities (including five base headers and source), x87
three. The fundamental compile took 0.045061436 s and produced 5160
bytes, internal link 0.351842013 s (2 objects, 36 relocations, 8192-byte
image), actual target 42 in 0.015659045 s. x87 compiled 3464 bytes in
0.057822548 s, linked in 0.363280227 s (2 objects, 24 relocations,
8192-byte image), returned 42 in 0.009556121 s. Each validated link
decoded 21 selected-profile archive members and selected none. These
are actual installed-header dependency and ordinary Native execution
observations, not full standard-library or Strict bootstrap admission.
