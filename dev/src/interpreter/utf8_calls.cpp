#include "utf8_calls.hpp"

#include <algorithm>
#include <array>
#include <limits>

namespace cxc { namespace interpret {
namespace {

bool is_scalar(std::uint32_t value) noexcept {
    return value <= 0x10ffffu && !(value >= 0xd800u && value <= 0xdfffu);
}

Result<std::uint8_t> read_byte(const Memory& memory, Address source,
                               std::size_t offset) {
    if (offset > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
        return Result<std::uint8_t>::failure(ErrorCode::bounds, "UTF-8 offset exceeds address range");
    }
    auto address = memory.advance(source, static_cast<std::int64_t>(offset));
    if (!address) return Result<std::uint8_t>::failure(address.error);
    auto value = memory.load(*address, lowir::TypeKind::U8);
    if (!value) return Result<std::uint8_t>::failure(value.error);
    return Result<std::uint8_t>::success(static_cast<std::uint8_t>(value->bits));
}

} // namespace

Result<Utf8DecodeResult> utf8_decode(const Memory& memory, Address source,
                                     std::size_t budget) {
    using R = Result<Utf8DecodeResult>;
    if (budget == 0) return R::success({Utf8Status::incomplete, 0, 0});

    auto first = read_byte(memory, source, 0);
    if (!first) return R::failure(first.error);
    const std::uint8_t lead = *first;
    if (lead == 0) return R::success({Utf8Status::nul, 0, 1});
    if (lead < 0x80u) return R::success({Utf8Status::scalar, lead, 1});

    std::size_t length;
    std::uint32_t value;
    if (lead >= 0xc2u && lead <= 0xdfu) {
        length = 2;
        value = lead & 0x1fu;
    } else if (lead >= 0xe0u && lead <= 0xefu) {
        length = 3;
        value = lead & 0x0fu;
    } else if (lead >= 0xf0u && lead <= 0xf4u) {
        length = 4;
        value = lead & 0x07u;
    } else {
        return R::success({Utf8Status::invalid, 0, 0});
    }

    // Inspect available bytes in order. An already invalid prefix is invalid
    // even when the remaining bytes lie outside the budget.
    for (std::size_t i = 1; i < length; ++i) {
        if (i >= budget) return R::success({Utf8Status::incomplete, 0, 0});
        auto next = read_byte(memory, source, i);
        if (!next) return R::failure(next.error);
        const std::uint8_t byte = *next;
        if ((byte & 0xc0u) != 0x80u ||
            (i == 1 && ((lead == 0xe0u && byte < 0xa0u) ||
                        (lead == 0xedu && byte >= 0xa0u) ||
                        (lead == 0xf0u && byte < 0x90u) ||
                        (lead == 0xf4u && byte >= 0x90u)))) {
            return R::success({Utf8Status::invalid, 0, 0});
        }
        value = (value << 6u) | (byte & 0x3fu);
    }
    if (!is_scalar(value)) return R::success({Utf8Status::invalid, 0, 0});
    return R::success({Utf8Status::scalar, value, length});
}

Result<std::size_t> utf8_encode(Memory& memory, Address destination,
                                std::uint32_t scalar, std::size_t budget) {
    using R = Result<std::size_t>;
    if (!is_scalar(scalar)) return R::failure(ErrorCode::malformed, "Invalid Unicode scalar");

    std::array<std::uint8_t, 4> bytes{};
    std::size_t length;
    if (scalar < 0x80u) {
        length = 1;
        bytes[0] = static_cast<std::uint8_t>(scalar);
    } else if (scalar < 0x800u) {
        length = 2;
        bytes[0] = static_cast<std::uint8_t>(0xc0u | (scalar >> 6u));
        bytes[1] = static_cast<std::uint8_t>(0x80u | (scalar & 0x3fu));
    } else if (scalar < 0x10000u) {
        length = 3;
        bytes[0] = static_cast<std::uint8_t>(0xe0u | (scalar >> 12u));
        bytes[1] = static_cast<std::uint8_t>(0x80u | ((scalar >> 6u) & 0x3fu));
        bytes[2] = static_cast<std::uint8_t>(0x80u | (scalar & 0x3fu));
    } else {
        length = 4;
        bytes[0] = static_cast<std::uint8_t>(0xf0u | (scalar >> 18u));
        bytes[1] = static_cast<std::uint8_t>(0x80u | ((scalar >> 12u) & 0x3fu));
        bytes[2] = static_cast<std::uint8_t>(0x80u | ((scalar >> 6u) & 0x3fu));
        bytes[3] = static_cast<std::uint8_t>(0x80u | (scalar & 0x3fu));
    }
    if (budget < length) return R::failure(ErrorCode::limit, "Insufficient UTF-8 byte budget");
    auto written = memory.write_bytes(destination, std::span<const std::uint8_t>(bytes.data(), length));
    if (!written) return R::failure(written.error);
    if (!*written) return R::failure(ErrorCode::trap, "UTF-8 write failed");
    return R::success(length);
}

Result<Utf8NulResult> utf8_find_nul(const Memory& memory, Address source,
                                   std::size_t budget) {
    using R = Result<Utf8NulResult>;
    const std::size_t limit = std::min(budget, memory.byte_limit());
    for (std::size_t i = 0; i < limit; ++i) {
        auto byte = read_byte(memory, source, i);
        if (!byte) return R::failure(byte.error);
        if (*byte == 0) return R::success({true, i});
    }
    return R::success({false, limit});
}

} } // namespace cxc::interpret
