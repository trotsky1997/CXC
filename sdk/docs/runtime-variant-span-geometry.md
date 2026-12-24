# Owned variant/span and geometric scalar functions

This batch adds self-owned freestanding std::variant and std::span. The existing ranges collection/closure implementation is reused. The public standard header overlays select the self-owned implementation for the freestanding profile and include_next for hosted programs.

## std::variant

`sdk/runtime/include/cx/variant.hpp` owns recursive union storage and one active index. It constructs only the selected alternative, destroys only a completed active value, updates the index after successful construction, and destroys the old value before emplace. Empty intermediate state is represented by variant_npos. It preserves trivial special members when the alternatives permit them and deletes unsupported copy/move operations.

The ordinary interface includes default and in_place_index/in_place_type construction, initializer-list construction, narrowing-aware converting construction and assignment, copy/move, emplace, index, valueless_by_exception, swap, monostate, variant_size/variant_alternative, get/get_if, holds_alternative, comparisons, and std::visit.

Type-based access requires a unique matching alternative; duplicate alternatives remain usable by index. get_if handles a null pointer without touching storage. Converting construction uses an overload set filtered by list-initialization rules, including the pointer-to-bool narrowing exclusion.

Visit dispatches any number of variants, including public unambiguous derived variants. It preserves argument/reference categories, accepts member-function pointers, supports explicit return conversion and void results, and enforces one exact deduced result type/category across the alternative combinations. Reference results remain borrowed from the visited owner. A moved-from variant retains its active alternative.

This is the SDK no-exception container profile: wrong get and visitation of a valueless object trap; throwing bad_variant_access is not implemented. The header advertises the C++23 fully-constexpr variant feature level, not the C++26 member-visit extension. Variant hash extensions are outside this batch.

## std::span

`sdk/runtime/include/cx/span.hpp` supplies static and dynamic extent. It is a borrowed view and never owns or extends the lifetime of element storage. Fixed extent stores the pointer plus an empty extent tag; dynamic extent stores a pointer and count.

Constructors accept compatible C arrays, std::array, contiguous iterator/count or sized-sentinel pairs, convertible spans, and contiguous sized ranges. Array-element conversion rules reject unsafe Derived[] to Base[] views and removal of const. A mutable span cannot borrow a temporary owning range; const-element construction follows the normal span contract and still does not extend the owner's lifetime.

The interface includes pointer/reverse iteration, element access, size_bytes, first/last/subspan in static and dynamic forms, as_bytes and as_writable_bytes for nonvolatile elements, and ranges enable_view/enable_borrowed_range. Zero-sized default views and zero-offset slicing avoid null-pointer arithmetic.

Invalid sizes, mismatched fixed extent, null nonempty storage, and out-of-range access/slices trap. The profile limits the represented byte range to PTRDIFF_MAX. It exposes the C++20 span feature level with at() as a trapping convenience; it does not advertise C++26 initializer-list span construction.

## Scalar C ABI

New sources registered in cxlibc:

- `sdk/runtime/math_geometry.cpp`: hypot/hypotf and pow/powf.
- `sdk/runtime/math_inverse.cpp`: asin/asinf, acos/acosf, atan/atanf, atan2/atan2f.

They have public cx headers, `<cmath>`/`<math.h>` declarations, and `import std` exports. Arithmetic follows the existing x86-64 IEEE binary32/binary64 nearest-even profile. Long double, dynamic floating environments, and correct-rounding claims remain outside the subset.

Hypot scales by the larger magnitude before squaring. Infinity takes precedence over NaN, either signed zero is treated by magnitude, and avoidable intermediate overflow is not introduced. Normal-output relative error budget is 1e-12 double / 2e-6 float. Subnormal calculations report ERANGE; the exact zero-other-argument path returns the absolute operand.

Pow implements zero, unity, NaN, infinity, signed-zero, negative-base, integral-exponent and odd/even exponent cases before ordinary evaluation. Integer classification is obtained from IEEE fields even when the represented exponent is too large to fit an integer type. Small integral powers use repeated multiplication with reciprocal-first handling for negative powers. Other real-domain finite inputs use the self-owned exp/log path. A negative finite base with a nonintegral exponent returns quiet NaN with EDOM; zero to a negative power returns the correctly signed infinity with ERANGE.

Pow's conservative normal-output relative budget is 1e-8 double / 1e-4 float for absolute exponent at most 1024. Other real-domain finite inputs are evaluated without a stated accuracy budget. Finite overflow/underflow sets ERANGE. This budget is an implementation claim for the stated arithmetic profile, not a measured maximum or a correct-rounding guarantee.

Atan uses interval reduction and an alternating small-argument series. Asin/acos use the self-owned sqrt and atan identities with factored differences near the endpoints. Atan2 chooses a bounded ratio and explicitly handles both zero signs, all infinity quadrants, and NaNs. Its both-zero cases follow IEEE signed-zero quadrants. Asin/acos reject magnitude above one with EDOM. Conservative absolute budget is 2e-12 double / 2e-6 float in the real domain. The reduction approach and inverse-function identities are described by [NIST DLMF 4.45](https://dlmf.nist.gov/4.45); IEEE special-value behavior follows the ordinary [pow](https://en.cppreference.com/c/numeric/math/pow) and [hypot](https://www.cppreference.com/c/numeric/math/hypot) contracts.

## Source unit entrypoints

Five cases are registered in sdk/tests/run.py:

- `cxlibc-math-geometry` / `math_geometry_unit.cpp`
- `cxlibc-math-inverse` / `math_inverse_unit.cpp`
- `cxlib-variant-owned` / `variant_owned_unit.cpp`
- `cxlib-span-owned` / `span_owned_unit.cpp`
- `cxlib-variant-span-module` / `runtime_variant_span_module_unit.cpp`

Sources cover IEEE special values and quadrants, real-domain errors, large/small hypot magnitudes, negative powers and exponent parity, owned lifetime counts, move-only values, duplicate alternative indices, converting-selection rejection, multiple/derived/reference-returning visit, constexpr operations, static/dynamic extent, const and array covariance rejection, byte views, ranges consumption, and ordinary module use.

Only implementation and unit-test source were written. No compilation, program/test execution, hashes, baseline, cross-review, proof task, audit, or validation was performed.
