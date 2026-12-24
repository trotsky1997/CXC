#include "wide_float_parse_calls.hpp"

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace cxc { namespace interpret {
namespace {

class WideReader {
    Memory& memory_;
    Address source_;
    unsigned bytes_;
public:
    WideReader(Memory& memory, Address source, unsigned bytes)
        : memory_(memory), source_(source), bytes_(bytes) {}

    Result<Address> address(std::uint64_t offset) const {
        if (offset > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
            return Result<Address>::failure(ErrorCode::bounds, "wide floating text offset exceeds address range");
        if (offset == 0) return Result<Address>::success(source_);
        return memory_.advance(source_, static_cast<std::int64_t>(offset));
    }

    Result<std::uint32_t> unit(std::uint64_t offset) const {
        const auto limit = memory_.byte_limit();
        if (offset > limit || bytes_ > limit - offset)
            return Result<std::uint32_t>::failure(ErrorCode::bounds, "wide floating text scan exceeded memory byte limit");
        std::uint32_t value = 0;
        for (unsigned i = 0; i < bytes_; ++i) {
            auto at = address(offset + i);
            if (!at) return Result<std::uint32_t>::failure(at.error);
            auto byte = memory_.load(*at, lowir::TypeKind::U8);
            if (!byte) return Result<std::uint32_t>::failure(byte.error);
            value |= static_cast<std::uint32_t>(byte->bits & 0xffu) << (8 * i);
        }
        return Result<std::uint32_t>::success(value);
    }
};

} // namespace

Result<FloatParseResult> wide_parse_float(Memory& memory, Address source,
                                          unsigned wide_bytes, unsigned width) {
    using R = Result<FloatParseResult>;
    if ((wide_bytes != 2 && wide_bytes != 4) || (width != 32 && width != 64)) {
        FloatParseResult result;
        result.status = FloatParseStatus::invalid_width;
        result.end = source;
        return R::success(result);
    }

    WideReader reader(memory, source, wide_bytes);
    std::string text;
    for (std::uint64_t offset = 0;; offset += wide_bytes) {
        auto unit = reader.unit(offset);
        if (!unit) return R::failure(unit.error);
        if (*unit == 0) break;
        // Non-ASCII units cannot participate in the C-locale grammar.
        // Preserve their positions with a non-grammar ASCII character.
        text.push_back(*unit <= 0x7f ? static_cast<char>(*unit) : '?');
    }

    // Use isolated symbolic memory for the narrow parser. This leaves the
    // caller's allocations and initialization state unchanged.
    std::vector<std::uint8_t> bytes(text.begin(), text.end());
    bytes.push_back(0);
    Memory scratch(MemoryLimits{bytes.size(), 1});
    auto buffer = scratch.allocate(bytes.size());
    if (!buffer) return R::failure(buffer.error);
    auto written = scratch.write_bytes(*buffer, bytes);
    if (!written) return R::failure(written.error);
    auto parsed = parse_float(scratch, *buffer, width);
    if (!parsed) return R::failure(parsed.error);

    // The narrow result's address belongs to scratch; map its exact offset.
    const auto end_index=parsed->end.offset-buffer->offset;
    if (end_index > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) / wide_bytes)
        return R::failure(ErrorCode::bounds, "wide floating text end exceeds address range");
    auto end = reader.address(static_cast<std::uint64_t>(end_index) * wide_bytes);
    if (!end) return R::failure(end.error);
    parsed->end = *end;
    return parsed;
}

Result<FloatParseResult> wide_wcstof(Memory& memory, Address source, unsigned wide_bytes) {
    return wide_parse_float(memory, source, wide_bytes, 32);
}

Result<FloatParseResult> wide_wcstod(Memory& memory, Address source, unsigned wide_bytes) {
    return wide_parse_float(memory, source, wide_bytes, 64);
}

} } // namespace cxc::interpret
