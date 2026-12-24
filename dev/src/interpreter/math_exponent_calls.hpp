#pragma once

#include "memory.hpp"
#include "scalar.hpp"
#include <span>
#include <string_view>

namespace cxc { namespace interpret {

// The exponent argument and the exponent written by frexp have type I32.
Result<Scalar> math_ldexp(Scalar value, Scalar exponent);
Result<Scalar> math_scalbn(Scalar value, Scalar exponent);
Result<Scalar> math_ilogb(Scalar value);
Result<Scalar> math_frexp(Scalar value, Memory& memory, Address exponent);
Result<Scalar> math_modf(Scalar value, Memory& memory, Address integral);

// Dispatches the C names and their float variants. Address arguments are supplied
// separately from scalar arguments and are required only for frexp and modf.
Result<Scalar> math_exponent_call(std::string_view name,
    std::span<const Scalar> arguments, Memory* memory = nullptr,
    const Address* destination = nullptr);

} } // namespace cxc::interpret
