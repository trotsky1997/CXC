#include "frame.hpp"
#include "memory_ops.hpp"
#include <limits>

namespace cxc { namespace interpret {
namespace {
using K = lowir::TypeKind;
using Op = lowir::Opcode;
using Evaluation = Result<std::optional<RuntimeValue>>;
Evaluation value(RuntimeValue v) { return Evaluation::success(std::move(v)); }
Evaluation scalar(Result<Scalar> r) {
    if (!r) return Evaluation::failure(r.error);
    return value(RuntimeValue{*r});
}
Evaluation effect(Result<bool> result) {
    if (!result) return Evaluation::failure(result.error);
    return Evaluation::success(std::nullopt);
}
Evaluation fail(ErrorCode code, const char* message) { return Evaluation::failure(code, message); }
bool same_address(Address a, Address b) {
    return a.allocation == b.allocation && a.generation == b.generation && a.offset == b.offset;
}
Result<std::size_t> byte_count(Scalar s) {
    if (!integer_kind(s.kind))
        return Result<std::size_t>::failure(ErrorCode::type, "byte count must be integer");
    const auto n = signed_value(s);
    if (n < 0 || static_cast<std::uint64_t>(n) > std::size_t(-1))
        return Result<std::size_t>::failure(ErrorCode::bounds, "invalid byte count");
    return Result<std::size_t>::success(static_cast<std::size_t>(n));
}
}

Result<std::optional<RuntimeValue>> evaluate_instruction(Frame& frame, const lowir::Instruction& i) {
    const auto kind = i.type.kind();
    switch (i.op) {
    case Op::Const:
    case Op::Copy: {
        auto source = frame.operand(i.ops[0], kind);
        if (!source) return Evaluation::failure(source.error);
        return value(*source);
    }
    case Op::Unary: {
        auto a = scalar_operand(frame, i.ops[0], kind);
        if (!a) return Evaluation::failure(a.error);
        return scalar(unary(static_cast<lowir::UnaryOp>(i.sub), *a));
    }
    case Op::Compare:
        if (kind == K::Ptr) {
            const auto predicate = static_cast<lowir::ComparePredicate>(i.sub);
            if (predicate != lowir::ComparePredicate::Eq && predicate != lowir::ComparePredicate::Ne)
                return fail(ErrorCode::unsupported, "ordered pointer comparison is unsupported");
            auto a = address_operand(frame, i.ops[0]);
            if (!a) return Evaluation::failure(a.error);
            auto b = address_operand(frame, i.ops[1]);
            if (!b) return Evaluation::failure(b.error);
            const bool equal = same_address(*a, *b);
            const bool result = predicate == lowir::ComparePredicate::Eq ? equal : !equal;
            return value(RuntimeValue{Scalar{K::I64, static_cast<unsigned>(result)}});
        }
        [[fallthrough]];
    case Op::Binary: {
        auto a = scalar_operand(frame, i.ops[0], kind);
        if (!a) return Evaluation::failure(a.error);
        auto b = scalar_operand(frame, i.ops[1], kind);
        if (!b) return Evaluation::failure(b.error);
        return i.op == Op::Binary
            ? scalar(binary(static_cast<lowir::BinaryOp>(i.sub), *a, *b))
            : scalar(compare(static_cast<lowir::ComparePredicate>(i.sub), *a, *b));
    }
    case Op::Select: {
        auto condition = scalar_operand(frame, i.ops[0], K::Void);
        if (!condition) return Evaluation::failure(condition.error);
        auto selected = frame.operand(truth(*condition) ? i.ops[1] : i.ops[2], kind);
        if (!selected) return Evaluation::failure(selected.error);
        return value(*selected);
    }
    case Op::Convert: {
        const auto from = lowir_model::convert_source_type(i);
        auto source = scalar_operand(frame, i.ops[0], from.kind());
        if (!source) return Evaluation::failure(source.error);
        return scalar(convert(static_cast<lowir::ConvertOp>(i.sub), *source, kind));
    }
    case Op::Addr: {
        auto address = address_operand(frame, i.ops[0]);
        if (!address) return Evaluation::failure(address.error);
        return value(RuntimeValue{*address});
    }
    case Op::Load: {
        auto address = address_operand(frame, i.ops[0]);
        if (!address) return Evaluation::failure(address.error);
        if (kind == K::Ptr) {
            auto pointer = frame.memory.load_pointer(*address);
            if (!pointer) return Evaluation::failure(pointer.error);
            return value(RuntimeValue{*pointer});
        }
        return scalar(frame.memory.load(*address, kind));
    }
    case Op::Store: {
        if (kind == K::Ptr) {
            auto pointer = address_operand(frame, i.ops[0]);
            if (!pointer) return Evaluation::failure(pointer.error);
            auto address = address_operand(frame, i.ops[1]);
            if (!address) return Evaluation::failure(address.error);
            return effect(frame.memory.store_pointer(*address, *pointer));
        }
        auto source = scalar_operand(frame, i.ops[0], kind);
        if (!source) return Evaluation::failure(source.error);
        auto address = address_operand(frame, i.ops[1]);
        if (!address) return Evaluation::failure(address.error);
        return effect(frame.memory.store(*address, *source));
    }
    case Op::Index: {
        auto base = address_operand(frame, i.ops[0]);
        if (!base) return Evaluation::failure(base.error);
        auto index = scalar_operand(frame, i.ops[1], K::Void);
        if (!index) return Evaluation::failure(index.error);
        if (!integer_kind(index->kind)) return fail(ErrorCode::type, "index must be integer");
        const auto displacement = signed_value(*index);
        const auto size = lowir::storage_bytes(i.type);
        if (size > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
            return fail(ErrorCode::overflow, "index element size overflow");
        const auto stride = static_cast<std::int64_t>(size);
        if (stride && (displacement > std::numeric_limits<std::int64_t>::max() / stride ||
                       displacement < std::numeric_limits<std::int64_t>::min() / stride))
            return fail(ErrorCode::overflow, "index displacement overflow");
        auto result = frame.memory.advance(*base, displacement * stride);
        if (!result) return Evaluation::failure(result.error);
        return value(RuntimeValue{*result});
    }
    case Op::StackAlloc: {
        auto size = scalar_operand(frame, i.ops[0], K::Void);
        if (!size) return Evaluation::failure(size.error);
        auto bytes = byte_count(*size);
        if (!bytes) return Evaluation::failure(bytes.error);
        if (i.immediate < 0 || static_cast<std::uint64_t>(i.immediate) > std::size_t(-1))
            return fail(ErrorCode::bounds, "invalid stack alignment");
        const auto alignment = i.immediate ? static_cast<std::size_t>(i.immediate) : 1;
        auto address = frame.stack.allocate(*bytes, alignment);
        if (!address) return Evaluation::failure(address.error);
        return value(RuntimeValue{*address});
    }
    case Op::StackSave: {
        auto mark = frame.stack.checkpoint();
        if (!mark) return Evaluation::failure(mark.error);
        return value(RuntimeValue{*mark});
    }
    case Op::StackRestore: {
        auto mark = mark_operand(frame, i.ops[0]);
        if (!mark) return Evaluation::failure(mark.error);
        return effect(frame.stack.restore(*mark));
    }
    case Op::CopyObject: {
        if (i.immediate < 0 || static_cast<std::uint64_t>(i.immediate) > std::size_t(-1))
            return fail(ErrorCode::bounds, "invalid object copy length");
        const auto bytes = static_cast<std::size_t>(i.immediate);
        if (!bytes) return Evaluation::success(std::nullopt);
        // LowIR copyobj orders source before destination (like store).
        // The Memory helper takes destination first.
        auto source = address_operand(frame, i.ops[0]);
        if (!source) return Evaluation::failure(source.error);
        auto destination = address_operand(frame, i.ops[1]);
        if (!destination) return Evaluation::failure(destination.error);
        return effect(memory_copy(frame.memory, *destination, *source, bytes));
    }
    case Op::ZeroInit: {
        auto address = address_operand(frame, i.ops[0]);
        if (!address) return Evaluation::failure(address.error);
        if (i.immediate < 0 || static_cast<std::uint64_t>(i.immediate) > std::size_t(-1))
            return fail(ErrorCode::bounds, "invalid zero initialization length");
        return effect(frame.memory.zero(*address, static_cast<std::size_t>(i.immediate)));
    }
    default:
        return Evaluation::failure(ErrorCode::unsupported,
                                   std::string("unsupported interpreter instruction: ") +
                                   lowir::spelling(i.op));
    }
}

} } // namespace cxc::interpret
