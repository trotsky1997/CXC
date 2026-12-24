#pragma once

#include "scalar.hpp"

namespace cxc { namespace interpret {

// The result kind is the integer type required by the caller's signature.
// Predicate results are represented as integer zero or one. Classification
// results use the host C++ FP_* constants, converted to the requested kind.
Result<Scalar> float_signbit(Scalar value, lowir::TypeKind result_kind);
Result<Scalar> float_isfinite(Scalar value, lowir::TypeKind result_kind);
Result<Scalar> float_isnan(Scalar value, lowir::TypeKind result_kind);
Result<Scalar> float_isinf(Scalar value, lowir::TypeKind result_kind);
Result<Scalar> float_isnormal(Scalar value, lowir::TypeKind result_kind);
Result<Scalar> float_fpclassify(Scalar value, lowir::TypeKind result_kind);

} } // namespace cxc::interpret
