# S40 G1 selected Native Linux x86-64 float limits

Actual CX TOML formatter original source reaches vendored toml.hpp1388
include of cfloat, with real radix assertion at1417. Add paired minimal
base SDK float.h/cfloat headers, not a single-macro facade or vendor
patch. C float.h defines floating representation limits; C N1570
sections5.2.4.2.2 and7.7 describe these macros
(https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1570.pdf).
The C++ cfloat synopsis follows the C header contract
(https://eel.is/c++draft/cfloat.syn). This bounded C11/C++23 core
profile is not an assertion of later C/C++ versions' new macro coverage.

Target-specific predefines already emitted by Native
preprocess/preprocessor.cpp for Linux LP64 with x87 extended:
binary radix2, binary32/binary64/x87 significand widths24/53/64,
decimal precision6/15/18, exponent ranges and exact typed hex endpoints,
true subnormal minima and representation flags. The physical x87
storage is16B but its significand64, not binary128; no x87 arithmetic
or dynamic floating environment support is implied. The header checks
the target predefine shape and uses its actual values. Decimal
round-trip digits9/17/21 for the guarded significands. FLT_ROUNDS and
FLT_EVAL_METHOD explicitly report indeterminable (-1, allowed by C),
not a fabricated fixed near-even or excess-precision claim. No dynamic
fenv, IEC conformance macro, or unsupported version advertisement.

The existing base SDK owns both headers just like limits.h/climits.
Installer and physical discovery list count8→10; archive count
unchanged. Update affected exact base count/fixture membership tests
only (not independently selected legacy component counts). Package
a fresh coherent selected SDK; never mutate the installed CP144
or mix old retained objects with new package by assumption.

Actual test after matching install: inspect actual fresh base10,
compile real C++23 macro and expression type assertions, materialize
twelve global typed endpoints independently verify actual ELF32/64
bits and x87 80-bit representation (report padding, no claim).
No floating arithmetic or runtime link needed for the macro proof.
Actual Native Strict refusal and missing-guard predefine refusal
must retain actual diagnostics and no object. Stop first actual
failure; no host, fake x87 arithmetic, vendor rewrite, or relaxed
Strict. No prior positive replay. Actual original formatter is a
separate causal compile only on new matching SDK after this gate.

## Measured result

CP159 maintenance bridge (not a Native selfhost generation): exact
configured 716 dependency receipts show three affected TUs (entry/cxc,
driver/toolchain, driver/native_sdk_discovery). Initial dry-run with
FORCE stamp recipes falsely scheduled all 716; stopped before any
compiler. Actual existing three stamp-target recipes completed rc0
in1.018278430s; all three contents, device/inode/size/mtime identical.
Then dry planning ONLY with those stamps treated old rc0/.618046324s
showed exact three CXX plus one link. Actual normal make without -o
completed rc0/25.092868906s, exactly those three CXX and one link,
stamps still unchanged. Fresh actual selected install rc0/.716692332s,
compiler37768272B exact configured bytes, SDK38517345B, base headerFiles10,
headerBytes13653, archiveMembers2, same16 components. New root
installed-g1-cp159-selected-float-limits-runtime, not the old CP144.
The three build receipts include exact actual argv/stdout/stderr and rc.

First actual inspect rc0/.032333004s, accepted base10. First ordinary
attempt rc1/.065752185s before parsing: "a freestanding environment
is supported only for C input". Actual selected compile argv had
omitted --sdk-component=freestanding-runtime. Retained discovery
revalidated by exact input/output identity, no repeat; only runner
corrected to actual prior selected C++23 profile, no producer or
SDK change. Fresh three source actions, cumulative selected4/4
(all actual processes):

* Corrected ordinary rc0/.265320595s. ELF1104B, exact dependency
  receipt1636B (fixture and both actual selected headers), diagnostics385B
  and zero diagnostics. Twelve strong actual global endpoints, section1,
  addresses relative section 0/4/8/12,16/24/32/40,48/64/80/96.
  Actual binary32 bits 00800000/7f7fffff/34000000/00000001;
  binary64 0010000000000000/7fefffffffffffff/3cb0000000000000/
  0000000000000001; x87 actual significand/exponent pairs
  8000000000000000:0001, ffffffffffffffff:7ffe,
  8000000000000000:3fc0, 0000000000000001:0000.
  Each x87 has six observed zero padding bytes in this image, not an
  asserted padding guarantee.
* Actual Strict rc1/.315618051s; 27 CXN0001 unsupported declarations
  or global objects, safety24910B, no object. No weakened Strict.
* Actual missing-predefine guard rc1/.214996839s, exact selected header
  target guard refusal, no object. Each selected action one exec and
  zero network/proxy processes. No compile replay of discovery, no
  link or target. No x87 arithmetic or fenv support claim.

Actual raw native-local receipt roots:
work/cp159-selected-float-limits-maintenance-native/receipts (overlay,
initial stopped dry-run, actual stamp refresh/identity, verified dry
plan, normal build and fresh install), work/cp159-native-float-limits-direct/receipts
(retained inspect and original failed invocation), and
work/cp159-native-float-limits-profile-correction/receipts (missing-only
actual repaired compile, Strict/guard controls, full physical
observations). The actual original TOML source is a separate causal
action on this new selected SDK; no claim of old/new object interchange
or complete formatter, Native Strict or self-bootstrap.
