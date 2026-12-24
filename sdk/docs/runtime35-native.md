# Native direction stepping, integer magnitude, and range algorithms

`<cmath>` / `<math.h>` expose the self runtime `nexttoward`, `nexttowardf`,
and `nexttowardl` C ABI. The first two compare against the original long double
direction before choosing a binary32/binary64 step; the direction is not
prematurely narrowed. The long double implementation uses radix-two representable
spacing, including the smaller step below an exact power of two, subnormals,
signed zero, NaN, infinity and finite overflow. Its supported native environment
is radix-two IEEE binary64, x87 extended, or IEEE binary128 arithmetic with
gradual underflow and nearest-even rounding. Range transitions set self `errno`
to `ERANGE`; this does not add a floating-environment exception implementation.

`<cx/integer_magnitude.hpp>` exposes `cx::integer_magnitude(T)` as the matching
unsigned type, including the magnitude of a signed minimum. `cx::checked_abs(T)`
returns `std::expected<T, cx::integer_magnitude_error>` and reports `overflow`
when a signed magnitude cannot fit in the original type. Unsigned values pass
through. These are C++ extension APIs; the existing standard `abs`, `labs` and
`llabs` retain their normal precondition that the result is representable.

The native `<algorithm>` and `<ranges>` overlays expose `std::ranges::fold_left`
and `fold_left_first` when the bundled headers lack them. Their owning
accumulator is moved between calls; input iterators and distinct sentinels work,
and an empty `fold_left_first` returns an empty optional. The independent
`cx::ranges` and `cx` spellings remain available through
`<cx/ranges_fold_left.hpp>`. Other standard fold variants are not added here.

The native `<ranges>` overlay supplies the two-forward-range
`std::views::cartesian_product` subset when absent from the bundled headers.
Iteration yields tuples of references, traverses the right-hand range fastest,
and is empty if either range is empty. `views::all` supplies ownership for
rvalue containers and borrows lvalue ranges. The fallback does not claim
variadic, random-access, bidirectional, or sized product APIs.

All of these interfaces are exported from `import std`. Sources are assigned
to the ordinary cxlibc/cxlibcpp manifests. The SDK runner includes
`math_nexttoward_owned_unit.cpp`, `integer_magnitude_owned_unit.cpp`,
`ranges_fold_left_owned_unit.cpp`, `ranges_cartesian_product_owned_unit.cpp`, and
`runtime_library35_module_unit.cpp`. They were authored and registered as source;
no compilation or test execution was performed for this delivery.
