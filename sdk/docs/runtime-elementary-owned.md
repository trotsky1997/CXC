# Elementary functions and owned value containers

This development batch adds self-owned scalar evaluation and two owning container templates to the freestanding SDK. The implementation is selected by ordinary standard headers and `import std`; hosted header branches continue to select the bundled hosted library.

## Scalar entrypoints

`<cmath>` and `<math.h>` expose C ABI `exp/expf`, `exp2/exp2f`, `log/logf`, `log2/log2f`, `sin/sinf`, `cos/cosf`, and `tan/tanf`. The implementations live in `sdk/runtime/math_exp.cpp`, `math_log.cpp`, and `math_trig.cpp`, registered in the `cxlibc` package.

The supported arithmetic profile is x86-64 IEEE binary32/binary64 with round-to-nearest, ties-to-even, gradual underflow, and ordinary correctly rounded primitive arithmetic. Long double and dynamic rounding modes are outside the profile. These routines do not claim correct rounding or a measured ULP maximum.

| Function | Supported finite input | Conservative error budget |
| --- | --- | --- |
| exp, exp2 | All finite float/double inputs; overflow/underflow produce range results | Normal finite output relative error at most 1e-12 double / 2e-6 float; subnormal absolute error at most two least-subnormal units |
| log, log2 | Positive finite inputs, including subnormals | Absolute error at most 1e-12 double / 2e-4 float |
| sin, cos | Absolute argument at most 2^20 radians | Absolute error at most 1e-12 double / 2e-6 float |
| tan | Same bounded argument interval | Where absolute cosine is at least 2^-12: absolute error at most 1e-8*(1+absolute tan) double / 1e-4*(1+absolute tan) float |

These are conservative analytical arithmetic budgets for the stated profile, not test measurements or a complete formal floating-point proof. Nearer a tangent pole, the quotient is still evaluated, but no accuracy budget is claimed. The bounded trigonometric interval deliberately avoids pretending to support arbitrary-magnitude argument reduction.

Exponentials reduce by a split log(2), evaluate a degree-20 exponential series on the small remainder, and scale by the self-owned scalbn. Logarithms normalize the IEEE significand, reduce it around one, and evaluate the odd-power series through degree 43. Trigonometric evaluation uses split pi/2 reduction with an exact high-part product over the supported interval, followed by degree-19 sine and degree-20 cosine series. The mathematical series are described by [NIST DLMF 4.6](https://dlmf.nist.gov/4.6) and [NIST DLMF 4.19](https://dlmf.nist.gov/4.19); the SDK range and error budgets are implementation-specific.

NaNs are quieted while retaining sign and payload. Exponential positive infinity returns positive infinity, negative infinity returns zero, and finite output overflow/underflow sets ERANGE. This profile reports a finite exponential that produces a subnormal as underflow even if that particular result is exact. Logarithm zero returns negative infinity with ERANGE; negative input returns quiet NaN with EDOM. Positive infinity passes through logarithms.

Sine and tangent preserve either zero sign; cosine of either zero is one. Infinite and unsupported large finite trigonometric input returns quiet NaN with EDOM. `cx_math_sincos(double,double*,double*)` exposes shared reduction with a boolean result, commits both outputs only on success, and rejects null outputs with EINVAL. It accepts finite input only.

## Owning std::array

`sdk/runtime/include/cx/array.hpp` is selected by the freestanding `<array>` overlay. Its public aggregate storage owns exactly N elements. Zero extent stores no T object and permits a T with a deleted default constructor.

The implementation provides aggregate initialization and deduction, pointer iterators, reverse iterators, size/data access, fill/swap, lexicographic equality and comparison, tuple_size/tuple_element/get, structured bindings, std::apply interoperability, and both lvalue-copy and rvalue-move to_array. Normal aggregate copy/move/destruction performs element lifetime operations. Data from array is borrowed from that array; a span does not extend its lifetime.

Invalid element access, including at(), traps in the existing SDK no-exception profile. Array storage has no dynamic allocation.

## Owning std::optional

`sdk/runtime/include/cx/optional.hpp` is selected by the freestanding `<optional>` overlay. It advertises the C++23 optional feature level 202110L. This batch supplies value optional, not reference optional or optional range/view extensions.

Optional stores a true union plus engagement state. Empty state does not construct T. Emplace destroys any old value before construction and marks the new object engaged only after construction completes. Reset is idempotent. Copy/move construction and assignment follow the payload's supported operations; trivial payloads retain trivial copy/destruction where required. Moving does not disengage the source.

The public subset includes in_place and initializer-list construction, converting optionals, value assignment, reset/emplace/swap, ref-qualified access, value_or, make_optional, comparisons, and hash for a hashable payload. Conversion to optional<bool> converts an engaged payload's value rather than accidentally converting the source's engagement. Nested optional values preserve their distinct outer/inner engagement.

C++23 and_then/transform support all four reference categories through invocation semantics, including member-function pointers. Transform directly constructs its result and therefore permits an immovable returned value. Or_else supports const-lvalue copy and rvalue move recovery and invokes the fallback only for empty state.

Missing-value access traps; this profile does not implement throwing bad_optional_access. Owning container headers reuse the bundled type traits, utility, comparison, construction and invocation foundations, while container storage and behavior are provided by cx.

## Source-only unit cases

New cases in `sdk/tests/run.py`:

- `cxlibc-math-exp` → `math_exp_unit.cpp`
- `cxlibc-math-log` → `math_log_unit.cpp`
- `cxlibc-math-trig` → `math_trig_unit.cpp`
- `cxlib-array-owned` → `array_owned_unit.cpp`
- `cxlib-optional-owned` → `optional_owned_unit.cpp`
- `cxlib-owned-math-module` → `runtime_owned_math_module_unit.cpp`

Scalar unit calls use volatile pointers to ordinary std entrypoints so their calls exercise linked C ABI implementations. Sources cover constants and reduced domains, exact powers of two, subnormals, signed zero, nonfinite input, errno, the trigonometric boundary, container lifetime counts, move-only and immovable values, zero extent, constexpr use, tuple/span interoperability, monadic calls, alignment, and module consumption.

Only source and test-source files were written. No compilation, program execution, test execution, hash work, baseline, cross-review, audit, or other validation was performed.
