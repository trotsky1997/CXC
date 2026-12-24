# Native numeric, text and source utilities

The standard headers cwctype/wctype.h, strings.h, stdbit.h, stdckdint.h,
ratio, source_location, numeric and charconv select the SDK's native surfaces
for freestanding consumers. Hosted overlays retain their underlying standard
header selection. cx/std.hpp and the std module expose the C++ entry points;
the module also exports the POSIX strings functions in the global namespace.
C header macros are used by including those headers; modules expose the named
cx::rt stdbit functions and cx::checked_add/sub/mul instead of macros.

wctype supplies deterministic ASCII/C-classic classification and case mapping
for wint_t, including class/transform descriptors and WEOF behavior. Other
Unicode code units are unchanged by case mapping and are not ASCII letters or
digits. Descriptor values belong to this runtime. wctype.cpp and strings.cpp
are assigned to the cxlibc package. Their public C ABI headers use compiler
scalar typedefs and can be compiled by the runtime's nostdinc source path.
There is no hosted wchar or locale runtime dependency in these implementations.

strings.h supplies ffs/ffsl/ffsll, ASCII case-insensitive comparisons, bcmp,
overlap-safe bcopy and bzero. Memory operations call the existing self runtime
memcmp/memmove/memset primitives. Zero-length operations do not touch pointers.
These are POSIX/BSD entry names and are not added to namespace std.

stdbit.h supplies all fourteen C23 operation families, with unsigned-char,
short, int, long and long-long suffixes plus type-generic macros. The first-bit
operations use one-based positions and return zero when the selected bit does
not exist. The header also provides C23 version and native-endian macros.
C++ helpers reuse the self bit implementation. The representability condition
on bit_ceil remains a precondition; C++ helpers trap before an invalid shift.

stdckdint.h supplies single-evaluation checked addition, subtraction and
multiplication with mixed integer operands/destinations. Native GNU/Clang
targets use overflow intrinsics; fallback arithmetic uses unsigned magnitudes
within uintmax_t's width. Overflow reports true and stores the target-width
low bits. The C++ named helpers are constexpr and do not allocate. C source
fixtures stdbit_c_owned_unit.c and stdckdint_c_owned_unit.c accompany the C++
fixtures; the current SDK runner registrations target its C++ native lane.

ratio supplies normalized compile-time rational types, add/subtract/multiply/
divide, integral_constant comparison traits and their _v forms, plus the
representable SI prefixes. Wide integer intermediates are reduced before the
result is narrowed to intmax_t; nonrepresentable reduced results and zero
denominators are rejected during instantiation. The implementation requires
the supported targets' __int128 compile-time arithmetic. The bundled chrono
duration types consume the same public ratio types.

numeric supplies sequential accumulate/inner_product/partial_sum/adjacent_
difference, reduce/transform_reduce, iota and the scan families. gcd/lcm keep
each operand's unsigned magnitude before conversion to their common type;
lcm detects nonrepresentable results. Integer midpoint computes unsigned
distance without overflowing signed subtraction and rounds toward its first
argument, including descending unsigned ranges. Floating midpoint avoids
overflowing sums and avoids dividing tiny inputs unnecessarily. Overflow of
gcd/lcm's required representable magnitudes/results remains a standard
precondition and traps. Execution-policy overloads, saturating arithmetic and
range-based numeric algorithms are outside this subset.

source_location owns no text or allocation: it stores compiler-provided static
file/function strings and source coordinates. current() uses call-site builtins
in default parameters. An unavailable column is zero. Default construction
has empty strings and zero line/column.

charconv_float.hpp is the formal float/double entry into the existing self
decimal.hpp engine, also used by print/format/streams. The charconv overlay
includes that entry, with integer charconv unchanged. Binary32/64 conversion
supports decimal and hexadecimal modes, shortest round-trip output, explicit
precision, bounded writes and bounded-range parsing. Hex input omits a 0x
prefix; a leading "0x" parses only its leading zero. No new cpp file is needed
and no second set of std::to_chars/from_chars definitions is introduced.
Long-double and locale conversion remain outside this ABI.

The eight *_owned_unit.cpp source fixtures in sdk/tests and the combined
special/runtime_library26_module_unit.cpp are registered in sdk/tests/run.py.
The implementation and test sources were written only; no compilation,
execution, hash work or validation was performed.
