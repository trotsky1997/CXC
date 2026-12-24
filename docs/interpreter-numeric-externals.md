# Typed numeric external calls

The ordinary `Engine::external` path dispatches the unary float/double
names `sinh`, `cosh`, `tanh`, `asinh`, `acosh`, `atanh`, `exp`, `exp2`,
`expm1`, `log`, `log2`, `log10`, `log1p` and `cbrt`, including every `f`
suffix. The fixed LowIR signature, parameter table range, argument kind and
result kind must match the external name. Long-double and variadic forms
are outside this entry. Evaluation uses the host scalar math library of
the interpreter; this does not redirect the independent native SDK libm.
IEEE signed zeros, infinities and NaNs travel through the existing scalar
representation. Host errno and floating-environment state are not exposed
as target interpreter state.

`wcstol`, `wcstoul`, `wcstoll` and `wcstoull` read the interpreter's symbolic
memory, parse C-locale ASCII whitespace/digits and consume the complete
digit sequence even when saturation is required. The ordinary engine uses
the current CXC targets' 32-bit little-endian wchar representation; long
width comes from the target data layout and long long is 64 bits. An
optional non-null end pointer is written through the symbolic pointer cell
API. No conversion preserves the original source address; range overflow
returns the saturated target bit pattern, matching the existing narrow
integer parsing entry's behavior. Invalid bases become typed errors and
uninitialized, truncated or dead memory propagates its memory error. This
entry does not provide a target errno object or locale-dependent digits.

The public helpers in `wide_number_calls.hpp` also accept explicit 16-bit
little-endian wide units and destination widths from 1 through 64 bits.
They return `NumberParseResult`, including status and first unconsumed
symbolic address, independently of the engine dispatch.

The three production sources and their gtest sources are registered in
`dev/frontend_source_sets.mk` for `cxc-interpreter` and the existing optional
`cxc-interpreter-unit` target. Unit source covers both scalar kinds,
special values, wrong signatures, memory lifetimes, numeric saturation,
end pointers and real parsed LowIR calls. No build or test was executed.
