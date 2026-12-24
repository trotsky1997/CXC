#include "read_bytes_calls.hpp"

#include <cstdint>
#include <limits>
#include <span>
#include <variant>

namespace cxc { namespace interpret {
namespace {

lowir::TypeKind target_size_kind(const Memory& memory) noexcept {
    return memory.pointer_width() == 4 ? lowir::TypeKind::U32 : lowir::TypeKind::I64;
}

Result<RuntimeValue> encode_target_size(const Memory& memory, std::size_t count) {
    const lowir::TypeKind kind = target_size_kind(memory);
    if (kind == lowir::TypeKind::U32) {
        if (count > std::numeric_limits<std::uint32_t>::max())
            return Result<RuntimeValue>::failure(ErrorCode::overflow, "cx_read_bytes return count exceeds U32");
    } else if (static_cast<std::uint64_t>(count) >
               static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
        return Result<RuntimeValue>::failure(ErrorCode::overflow, "cx_read_bytes return count exceeds I64");
    }
    auto value = make_integer(kind, static_cast<std::uint64_t>(count));
    if (!value) return Result<RuntimeValue>::failure(value.error);
    return Result<RuntimeValue>::success(RuntimeValue{*value});
}

Result<std::size_t> extract_byte_count(const RuntimeValue& arg, const Memory& memory) {
    const auto* size = std::get_if<Scalar>(&arg);
    if (!size || !integer_kind(size->kind))
        return Result<std::size_t>::failure(ErrorCode::type, "cx_read_bytes count must be an integer scalar");
    if ((size->kind == lowir::TypeKind::I32 &&
         static_cast<std::int32_t>(static_cast<std::uint32_t>(size->bits)) < 0) ||
        (size->kind == lowir::TypeKind::I64 &&
         static_cast<std::int64_t>(size->bits) < 0)) {
        return Result<std::size_t>::failure(ErrorCode::limit, "cx_read_bytes count cannot be negative");
    }
    if (size->bits > memory.byte_limit() ||
        size->bits > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max())) {
        return Result<std::size_t>::failure(ErrorCode::limit, "cx_read_bytes count exceeds limit");
    }
    return Result<std::size_t>::success(static_cast<std::size_t>(size->bits));
}

} // namespace

Result<std::size_t> read_bytes(Memory& memory,
                               Address destination,
                               std::size_t count,
                               const HostIO::ReadByte& read,
                               ReadByteBudget* budget) {
    if (count > memory.byte_limit())
        return Result<std::size_t>::failure(ErrorCode::limit, "cx_read_bytes count exceeds memory byte limit");
    if (count == 0) return Result<std::size_t>::success(0);

    // Reject null or dangling symbolic addresses before consuming host input.
    auto accessible = memory.range(destination,count);
    if (!accessible) return Result<std::size_t>::failure(accessible.error);
    if (!read)
        return Result<std::size_t>::failure(ErrorCode::external_call, "host input callback is not configured");

    Address cursor = destination;
    for (std::size_t bytes_read = 0; bytes_read < count; ++bytes_read) {
        if (budget && budget->used >= budget->limit)
            return Result<std::size_t>::failure(ErrorCode::limit, "host input byte budget exceeded");

        auto next = read();
        if (!next) return Result<std::size_t>::failure(next.error);
        if (*next == -1) return Result<std::size_t>::success(bytes_read);
        if (*next < 0 || *next > 255)
            return Result<std::size_t>::failure(ErrorCode::malformed, "host input callback returned an invalid byte");

        if (budget) ++budget->used;

        const auto byte = static_cast<std::uint8_t>(*next);
        auto written = memory.write_bytes(cursor, std::span<const std::uint8_t>(&byte, 1));
        if (!written) return Result<std::size_t>::failure(written.error);

        if (bytes_read + 1 < count) {
            auto advanced = memory.advance(cursor, 1);
            if (!advanced) return Result<std::size_t>::failure(advanced.error);
            cursor = *advanced;
        }
    }

    return Result<std::size_t>::success(count);
}

Result<RuntimeValue> read_bytes_call(Memory& memory,
                                     const std::vector<RuntimeValue>& args,
                                     const HostIO::ReadByte& read,
                                     ReadByteBudget* budget) {
    if (args.size() != 2)
        return Result<RuntimeValue>::failure(ErrorCode::malformed, "cx_read_bytes expects a buffer address and byte count");
    const auto* destination = std::get_if<Address>(&args[0]);
    if (!destination)
        return Result<RuntimeValue>::failure(ErrorCode::type, "cx_read_bytes requires an owned symbolic buffer address");
    auto count = extract_byte_count(args[1], memory);
    if (!count) return Result<RuntimeValue>::failure(count.error);
    auto bytes_read = read_bytes(memory, *destination, *count, read, budget);
    if (!bytes_read) return Result<RuntimeValue>::failure(bytes_read.error);
    return encode_target_size(memory, *bytes_read);
}

} } // namespace cxc::interpret
