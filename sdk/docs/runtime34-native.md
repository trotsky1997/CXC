# Runtime 34 native SDK interfaces

This batch connects the received SDK sources through ordinary headers, package
source lists, the compiled `std` module and the existing source-test harness.
No compiler, runtime, script or test was executed as part of the source change.

`<cmath>` and the native C `<math.h>` expose float/double `asinh`, `acosh`, and
`atanh` with their `f` C ABI variants. The implementation uses the existing self
runtime logarithm, log1p and square root. It handles signed zero, infinities,
NaNs and the implemented domain/pole errno cases. It retains the existing IEEE
binary32/binary64 approximation and nearest-rounding scope; there is no new
correct-rounding, measured ULP, dynamic-fenv or long-double claim.

The subsequent ilogb source now owns the single `ilogb/ilogbf` definition and
adds `ilogbl` to `<cmath>`, native `<math.h>` and `std`. The recognized long-double
representations are binary64, little-endian x87 and IEEE binary128; other
representations return the stated sentinel with CX_EINVAL. Special-value errno
uses the actual CX_EDOM enum constant. This exponent API does not extend the
float/double transcendental subset to general long-double arithmetic.

`<cstring>` and native `<string.h>` expose the actual self C ABI `memccpy` and
`memset_explicit`. The former copies through the first matching unsigned byte
and returns the next destination byte, or null without a match. The latter
performs volatile byte stores across the supplied range. Callers provide valid
ranges, and memccpy's ranges do not overlap. No host CRT fallback is involved.

`<expected>` retains the self `std::expected` implementation and exposes opt-in
`cx::and_then`, `or_else`, `transform` and `transform_error` adaptors and pipe
closures. The adaptors delegate value/error transitions to the existing member
operations, preserving their void, cv/ref, move-only and immovable-result
behavior. They do not define a second expected class or parallel storage model.
The additional source unit covers member categories, short-circuiting,
ownership, pipelines and immovable transform values/errors.

`<ranges>` adds enumerate, chunk-by and stride routes. If the bundled standard
view implementation is available it remains in use. Otherwise the supplied
owned views provide the declared subsets: indexed reference tuples for
enumerate, adjacent-predicate chunks with retained predicate state, and positive
stride input/forward iteration with sentinel termination and sized support.
Borrowed lvalue storage and owning rvalue bases follow their actual view types.
These wrappers do not claim a complete replacement of the bundled ranges
implementation or every bidirectional/random-access optimization.

`<cx/utf8_scalar_conversion.hpp>` provides a C-compatible prefixed scalar API,
and the native `<cuchar>`/compiled `std` surface also makes its CX interfaces
available. It converts bounded UTF-8 and Unicode scalar arrays without
allocation, reports consumed/written counts, and provides explicit streaming
decode/encode state and flush/finish operations. UTF-16 surrogate values,
overlong byte sequences and values beyond Unicode's scalar range are rejected.
The existing mbstate_t and UTF-16/32 standard APIs retain their own ABI; the
streaming scalar structs are not cast to an unrelated mbstate_t layout.

`<filesystem>` makes `cx::filesystem`'s explicit lexical spelling helpers
available. String-view overloads can select POSIX or Windows path spelling on
either native target, without filesystem I/O or canonicalization. Path overloads
delegate to the existing self `std::filesystem::path` lexical methods. Standard
weakly_canonical/relative/proximate continue through their existing actual
filesystem resolution path; this component does not replace them with lexical
string arithmetic. Use an explicit string_view and spelling for cross-target
strings, or an actual path object for native path behavior.

`math_inverse_hyperbolic.cpp`, `string_explicit_copy.cpp` and
`utf8_scalar_conversion.cpp` are in `cxlibc`; the string-owning lexical path
implementation is in `cxlibcpp`. Header-only views and expected adaptors use the
existing automatic public-header/overlay assembly. All eight component source
tests and `runtime_library34_module_unit.cpp` are registered in the ordinary SDK
runner. This compiled SDK module coverage does not imply that native source
interpretation supports named modules or `import std`.
