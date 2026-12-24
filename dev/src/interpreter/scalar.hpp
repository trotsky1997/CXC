#pragma once
#include "lowir/program.h"
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace cxc { namespace interpret {

enum class ErrorCode { none, unsupported, malformed, type, division_by_zero, overflow,
                       bounds, uninitialized, invalid_address, limit, cancelled,
                       missing_symbol, external_call, trap, syntax,
                       thrown, uncaught_exception, terminated };
struct Error {
    ErrorCode code = ErrorCode::none;
    std::string message;
    lowir::SymbolId symbol = lowir::kNoId;
    lowir::InstId instruction = lowir::kNoId;
    lowir::DebugLocation location{};
    // Owned when the runtime has actual LowIR source metadata. It outlives the
    // Program name table; no diagnostic-text parsing supplies this filename.
    std::string source_file{};
};
template<class T> struct Result {
    std::optional<T> value;
    Error error;
    explicit operator bool() const noexcept { return value.has_value(); }
    T& operator*() & { return *value; }
    const T& operator*() const & { return *value; }
    T* operator->() { return &*value; }
    const T* operator->() const { return &*value; }
    static Result success(T v) { return {std::move(v), {}}; }
    static Result failure(ErrorCode code, std::string message) { return {std::nullopt, {code, std::move(message)}}; }
    static Result failure(Error e) { return {std::nullopt, std::move(e)}; }
};

struct Scalar {
    lowir::TypeKind kind = lowir::TypeKind::Void;
    std::uint64_t bits = 0;
};
bool integer_kind(lowir::TypeKind) noexcept;
bool floating_kind(lowir::TypeKind) noexcept;
std::uint64_t integer_mask(lowir::TypeKind) noexcept;
Result<Scalar> make_integer(lowir::TypeKind, std::uint64_t bits);
Result<Scalar> make_float(lowir::TypeKind, double value);
std::int64_t signed_value(Scalar) noexcept;
double float_value(Scalar) noexcept;
bool truth(Scalar) noexcept;
Result<Scalar> from_literal(lowir::TypeKind, lowir::Literal);

Result<Scalar> integer_binary(lowir::BinaryOp, Scalar, Scalar);
Result<Scalar> integer_unary(lowir::UnaryOp, Scalar);
Result<Scalar> integer_compare(lowir::ComparePredicate, Scalar, Scalar);
Result<Scalar> floating_binary(lowir::BinaryOp, Scalar, Scalar);
Result<Scalar> floating_unary(lowir::UnaryOp, Scalar);
Result<Scalar> floating_compare(lowir::ComparePredicate, Scalar, Scalar);
Result<Scalar> binary(lowir::BinaryOp, Scalar, Scalar);
Result<Scalar> unary(lowir::UnaryOp, Scalar);
Result<Scalar> compare(lowir::ComparePredicate, Scalar, Scalar);
Result<Scalar> convert(lowir::ConvertOp, Scalar, lowir::TypeKind);

} } // namespace cxc::interpret
