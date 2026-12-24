#include "string_search.hpp"

#include <array>
#include <vector>

namespace cxc { namespace interpret {
namespace {

struct Scan {
    std::vector<std::uint8_t> bytes;
    bool terminated = false;
};

Result<std::uint8_t> load_byte(Memory& memory, Address base, std::size_t offset) {
    auto at = memory.advance(base, static_cast<std::int64_t>(offset));
    if (!at) return Result<std::uint8_t>::failure(at.error);
    auto value = memory.load(*at, lowir::TypeKind::U8);
    if (!value) return Result<std::uint8_t>::failure(value.error);
    return Result<std::uint8_t>::success(static_cast<std::uint8_t>(value->bits));
}

Result<Scan> scan_string(Memory& memory, Address source, std::size_t limit) {
    Scan scan;
    for (std::size_t i = 0; i < limit; ++i) {
        auto value = load_byte(memory, source, i);
        if (!value) return Result<Scan>::failure(value.error);
        scan.bytes.push_back(*value);
        if (*value == 0) {
            scan.terminated = true;
            return Result<Scan>::success(std::move(scan));
        }
    }
    return Result<Scan>::success(std::move(scan));
}

Result<std::array<bool, 256>> scan_set(Memory& memory, Address set) {
    std::array<bool, 256> members{};
    for (std::size_t i = 0; i < memory.byte_limit(); ++i) {
        auto value = load_byte(memory, set, i);
        if (!value) return Result<std::array<bool, 256>>::failure(value.error);
        if (*value == 0) return Result<std::array<bool, 256>>::success(members);
        members[*value] = true;
    }
    return Result<std::array<bool, 256>>::failure(
        ErrorCode::bounds, "character set has no nul within memory byte limit");
}

Result<std::size_t> scan_source(Memory& memory, Address source,
                                const std::array<bool, 256>& members,
                                bool invert) {
    for (std::size_t i = 0; i < memory.byte_limit(); ++i) {
        auto value = load_byte(memory, source, i);
        if (!value) return Result<std::size_t>::failure(value.error);
        if (*value == 0 || (members[*value] == invert))
            return Result<std::size_t>::success(i);
    }
    return Result<std::size_t>::failure(
        ErrorCode::bounds, "source string has no nul within memory byte limit");
}

Result<std::size_t> destination_length(Memory& memory, Address destination) {
    for (std::size_t i = 0; i < memory.byte_limit(); ++i) {
        auto value = load_byte(memory, destination, i);
        if (!value) return Result<std::size_t>::failure(value.error);
        if (*value == 0) return Result<std::size_t>::success(i);
    }
    return Result<std::size_t>::failure(
        ErrorCode::bounds, "destination string has no nul within memory byte limit");
}

Result<Address> concatenate(Memory& memory, Address destination, Address source,
                            std::size_t count, bool limited) {
    auto length = destination_length(memory, destination);
    if (!length) return Result<Address>::failure(length.error);

    std::vector<std::uint8_t> suffix;
    const std::size_t scan_limit = limited && count < memory.byte_limit()
        ? count : memory.byte_limit();
    bool terminated = false;
    for (std::size_t i = 0; i < scan_limit; ++i) {
        auto value = load_byte(memory, source, i);
        if (!value) return Result<Address>::failure(value.error);
        if (*value == 0) {
            terminated = true;
            break;
        }
        suffix.push_back(*value);
    }
    if (!limited && !terminated)
        return Result<Address>::failure(
            ErrorCode::bounds, "source string has no nul within memory byte limit");

    if (*length > memory.byte_limit() || suffix.size() >= memory.byte_limit() - *length)
        return Result<Address>::failure(ErrorCode::bounds,
                                        "concatenated string exceeds memory byte limit");

    std::vector<std::uint8_t> staged;
    staged.reserve(suffix.size() + 1);
    staged.insert(staged.end(), suffix.begin(), suffix.end());
    staged.push_back(0);
    auto target = memory.advance(destination, static_cast<std::int64_t>(*length));
    if (!target) return Result<Address>::failure(target.error);
    auto written = memory.write_bytes(*target, staged);
    if (!written) return Result<Address>::failure(written.error);
    return Result<Address>::success(destination);
}

} // namespace

Result<Address> string_strstr(Memory& memory, Address source, Address needle) {
    auto pattern = scan_string(memory, needle, memory.byte_limit());
    if (!pattern) return Result<Address>::failure(pattern.error);
    if (!pattern->terminated)
        return Result<Address>::failure(ErrorCode::bounds,
                                        "needle has no nul within memory byte limit");
    if (pattern->bytes.size() == 1) return Result<Address>::success(source);

    for (std::size_t i = 0; i < memory.byte_limit(); ++i) {
        auto first = load_byte(memory, source, i);
        if (!first) return Result<Address>::failure(first.error);
        if (*first == 0) return Result<Address>::success(Address{});
        if (*first != pattern->bytes[0]) continue;
        bool match = true;
        for (std::size_t j = 1; j + 1 < pattern->bytes.size(); ++j) {
            if (i > memory.byte_limit() - 1 - j) { match = false; break; }
            auto value = load_byte(memory, source, i + j);
            if (!value) return Result<Address>::failure(value.error);
            if (*value == 0 || *value != pattern->bytes[j]) { match = false; break; }
        }
        if (match) {
            auto result = memory.advance(source, static_cast<std::int64_t>(i));
            if (!result) return Result<Address>::failure(result.error);
            return Result<Address>::success(*result);
        }
    }
    return Result<Address>::failure(ErrorCode::bounds,
                                    "source string has no nul within memory byte limit");
}

Result<std::size_t> string_strspn(Memory& memory, Address source, Address accept) {
    auto members = scan_set(memory, accept);
    if (!members) return Result<std::size_t>::failure(members.error);
    return scan_source(memory, source, *members, false);
}

Result<std::size_t> string_strcspn(Memory& memory, Address source, Address reject) {
    auto members = scan_set(memory, reject);
    if (!members) return Result<std::size_t>::failure(members.error);
    return scan_source(memory, source, *members, true);
}

Result<Address> string_strpbrk(Memory& memory, Address source, Address accept) {
    auto members = scan_set(memory, accept);
    if (!members) return Result<Address>::failure(members.error);
    for (std::size_t i = 0; i < memory.byte_limit(); ++i) {
        auto value = load_byte(memory, source, i);
        if (!value) return Result<Address>::failure(value.error);
        if (*value == 0) return Result<Address>::success(Address{});
        if ((*members)[*value]) {
            auto result = memory.advance(source, static_cast<std::int64_t>(i));
            if (!result) return Result<Address>::failure(result.error);
            return Result<Address>::success(*result);
        }
    }
    return Result<Address>::failure(ErrorCode::bounds,
                                    "source string has no nul within memory byte limit");
}

Result<Address> string_strcat(Memory& memory, Address destination, Address source) {
    return concatenate(memory, destination, source, 0, false);
}

Result<Address> string_strncat(Memory& memory, Address destination, Address source,
                               std::size_t count) {
    return concatenate(memory, destination, source, count, true);
}

} } // namespace cxc::interpret
