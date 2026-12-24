#pragma once

#include "scalar.hpp"
#include <utility>

namespace cxc { namespace interpret {

// The caller supplies the signed target ABI width in bits. Widths from 1
// through 64 are supported. Scalar bits are interpreted as two's complement
// at that width. Results retain the input scalar kind.
//
// These entry points model abs(int), labs(long), and llabs(long long).
// The caller is responsible for selecting the corresponding target width.
Result<Scalar> integer_c_abs(Scalar value, unsigned width);
Result<Scalar> integer_c_labs(Scalar value, unsigned width);
Result<Scalar> integer_c_llabs(Scalar value, unsigned width);

// The first scalar is the quotient and the second is the remainder.
// Division truncates toward zero. Both operands must have the same kind.
// Division by zero and an unrepresentable quotient return typed errors.
using IntegerCDivResult = std::pair<Scalar, Scalar>;
Result<IntegerCDivResult> integer_c_div(Scalar numerator, Scalar denominator, unsigned width);
Result<IntegerCDivResult> integer_c_ldiv(Scalar numerator, Scalar denominator, unsigned width);
Result<IntegerCDivResult> integer_c_lldiv(Scalar numerator, Scalar denominator, unsigned width);

} } // namespace cxc::interpret
