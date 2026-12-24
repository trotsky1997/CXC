#include "frame.hpp"
#include "lowir/literals.h"

namespace cxc { namespace interpret {
namespace {
bool kind_matches(const RuntimeValue& v, lowir::TypeKind kind) {
    if (kind == lowir::TypeKind::Ptr)
        return std::holds_alternative<Address>(v) || std::holds_alternative<StackMark>(v);
    if (const auto* s = std::get_if<Scalar>(&v)) return s->kind == kind;
    return false;
}
Result<RuntimeValue> provide(Scalar value) {
    return Result<RuntimeValue>::success(RuntimeValue{value});
}
Result<RuntimeValue> provide(Address value) {
    return Result<RuntimeValue>::success(RuntimeValue{value});
}
}

Frame::~Frame() {
    for (auto slot : slots) (void)memory.release(slot);
}

Result<bool> Frame::initialize(const std::vector<RuntimeValue>& arguments) {
    if (arguments.size() != body.parameter_count || body.parameter_count > body.temps.size())
        return Result<bool>::failure(ErrorCode::malformed, "function parameter count mismatch");
    temporaries.resize(body.temps.size());
    for (std::size_t i = 0; i < arguments.size(); ++i) {
        if (!kind_matches(arguments[i], body.temps[i].type.kind()))
            return Result<bool>::failure(ErrorCode::type, "function argument type mismatch");
        temporaries[i] = arguments[i];
    }
    slots.reserve(body.slots.size());
    for (const auto& slot : body.slots) {
        const auto bytes = lowir::storage_bytes(slot.type);
        if (bytes > std::size_t(-1))
            return Result<bool>::failure(ErrorCode::limit, "slot storage exceeds host size range");
        auto address = memory.allocate(static_cast<std::size_t>(bytes));
        if (!address) return Result<bool>::failure(address.error);
        slots.push_back(*address);
    }
    return Result<bool>::success(true);
}

Result<RuntimeValue> Frame::operand(lowir::Value value, lowir::TypeKind expected) {
    using VK = lowir::ValueKind;
    using K = lowir::TypeKind;
    switch (value.kind) {
    case VK::Temp:
        if (value.index >= temporaries.size() || !temporaries[value.index])
            return Result<RuntimeValue>::failure(ErrorCode::uninitialized, "temporary is unavailable");
        if (expected != K::Void && !kind_matches(*temporaries[value.index], expected)) {
            // Source EH lowering records the selector in an i64 temporary,
            // then consumes its explicitly declared i32 instruction view.
            // This is that typed view only, not a general implicit narrowing
            // rule for ordinary temporaries or function arguments.
            const auto& temporary = body.temps[value.index];
            const auto* scalar = std::get_if<Scalar>(&*temporaries[value.index]);
            if (temporary.def < body.instructions.size() && scalar && integer_kind(scalar->kind)) {
                const auto& definition = body.instructions[temporary.def];
                if (definition.op == lowir::Opcode::ExceptionSelector && definition.type.kind() == expected && integer_kind(expected)) {
                    auto view = make_integer(expected, scalar->bits);
                    if (view) return provide(*view);
                }
            }
            return Result<RuntimeValue>::failure(ErrorCode::type, "temporary kind differs from operand context");
        }
        return Result<RuntimeValue>::success(*temporaries[value.index]);
    case VK::Slot:
        if (value.index >= slots.size())
            return Result<RuntimeValue>::failure(ErrorCode::bounds, "slot is outside the frame");
        if (expected != K::Ptr && expected != K::Void)
            return Result<RuntimeValue>::failure(ErrorCode::type, "slot address used as scalar");
        return provide(slots[value.index]);
    case VK::Integer:
    case VK::Float: {
        if (value.index >= body.literals.size())
            return Result<RuntimeValue>::failure(ErrorCode::bounds, "literal index outside body");
        const auto literal = body.literals[value.index];
        if (value.kind == VK::Integer && expected == K::Ptr) {
            if (literal.low == 0 && literal.high == 0) return provide(Address{});
            return Result<RuntimeValue>::failure(ErrorCode::unsupported, "non-null integer pointer literal");
        }
        Result<Scalar> scalar;
        if (value.kind == VK::Float) {
            scalar = from_literal(value.float_kind, literal);
            if (scalar && expected != K::Void && expected != value.float_kind) {
                if (!floating_kind(expected))
                    return Result<RuntimeValue>::failure(ErrorCode::type, "floating literal used as integer");
                scalar = make_float(expected, float_value(*scalar));
            }
        } else if (floating_kind(expected)) {
            const auto converted = lowir::integer_as_float(expected, literal);
            scalar = from_literal(expected, converted);
        } else {
            scalar = from_literal(expected == K::Void ? K::I64 : expected, literal);
        }
        if (!scalar) return Result<RuntimeValue>::failure(scalar.error);
        return provide(*scalar);
    }
    case VK::None:
        if (expected == K::Void) return provide(Scalar{});
        return Result<RuntimeValue>::failure(ErrorCode::type, "missing operand");
    case VK::Symbol: {
        if (!globals || (expected != K::Ptr && expected != K::Void))
            return Result<RuntimeValue>::failure(ErrorCode::unsupported, "symbol address is not available");
        auto address = globals->address(value.index);
        if (!address) return Result<RuntimeValue>::failure(address.error);
        return provide(*address);
    }
    case VK::Block:
        return Result<RuntimeValue>::failure(ErrorCode::type, "block label is not a runtime value");
    }
    return Result<RuntimeValue>::failure(ErrorCode::malformed, "invalid operand kind");
}

Result<bool> Frame::define(lowir::TempId id, RuntimeValue value) {
    if (id >= temporaries.size() || id >= body.temps.size())
        return Result<bool>::failure(ErrorCode::bounds, "temporary definition outside frame");
    if (!kind_matches(value, body.temps[id].type.kind()))
        return Result<bool>::failure(ErrorCode::type, "temporary definition type mismatch");
    temporaries[id] = std::move(value);
    return Result<bool>::success(true);
}
Result<Scalar> scalar_operand(Frame& frame, lowir::Value value, lowir::TypeKind expected) {
    auto result = frame.operand(value, expected);
    if (!result) return Result<Scalar>::failure(result.error);
    const auto* scalar = std::get_if<Scalar>(&*result);
    if (!scalar) return Result<Scalar>::failure(ErrorCode::type, "operand is not scalar");
    return Result<Scalar>::success(*scalar);
}
Result<Address> address_operand(Frame& frame, lowir::Value value) {
    auto result = frame.operand(value, lowir::TypeKind::Ptr);
    if (!result) return Result<Address>::failure(result.error);
    const auto* address = std::get_if<Address>(&*result);
    if (!address) return Result<Address>::failure(ErrorCode::type, "operand is not a virtual address");
    return Result<Address>::success(*address);
}
Result<StackMark> mark_operand(Frame& frame, lowir::Value value) {
    auto result = frame.operand(value, lowir::TypeKind::Ptr);
    if (!result) return Result<StackMark>::failure(result.error);
    const auto* mark = std::get_if<StackMark>(&*result);
    if (!mark) return Result<StackMark>::failure(ErrorCode::type, "operand is not a stack mark");
    return Result<StackMark>::success(*mark);
}
} } // namespace cxc::interpret
