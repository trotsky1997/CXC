#include "string_calls.hpp"

#include <vector>

namespace cxc { namespace interpret {
namespace {

struct Scan {
    std::vector<std::uint8_t> bytes;
    bool terminated = false;
};

Result<Scan> scan_string(Memory& memory, Address source, std::size_t cap) {
    Scan scan;
    scan.bytes.reserve(cap);
    for (std::size_t i = 0; i < cap; ++i) {
        auto at = memory.advance(source, static_cast<std::int64_t>(i));
        if (!at) return Result<Scan>::failure(at.error);
        auto value = memory.load(*at, lowir::TypeKind::U8);
        if (!value) return Result<Scan>::failure(value.error);
        const auto byte = static_cast<std::uint8_t>(value->bits);
        scan.bytes.push_back(byte);
        if (byte == 0) {
            scan.terminated = true;
            return Result<Scan>::success(std::move(scan));
        }
    }
    return Result<Scan>::success(std::move(scan));
}

Result<int> compare_strings(Memory& memory, Address left, Address right,
                            std::size_t count, bool stop_at_nul) {
    for (std::size_t i = 0; i < count; ++i) {
        auto la = memory.advance(left, static_cast<std::int64_t>(i));
        if (!la) return Result<int>::failure(la.error);
        auto ra = memory.advance(right, static_cast<std::int64_t>(i));
        if (!ra) return Result<int>::failure(ra.error);
        auto lv = memory.load(*la, lowir::TypeKind::U8);
        if (!lv) return Result<int>::failure(lv.error);
        auto rv = memory.load(*ra, lowir::TypeKind::U8);
        if (!rv) return Result<int>::failure(rv.error);
        const auto a = static_cast<std::uint8_t>(lv->bits);
        const auto b = static_cast<std::uint8_t>(rv->bits);
        if (a != b) return Result<int>::success(a < b ? -1 : 1);
        if (stop_at_nul && a == 0) return Result<int>::success(0);
    }
    return Result<int>::success(0);
}

} // namespace

Result<int> string_strcmp(Memory& memory, Address left, Address right) {
    return compare_strings(memory, left, right, memory.byte_limit(), true);
}

Result<int> string_strncmp(Memory& memory, Address left, Address right,
                           std::size_t count) {
    return compare_strings(memory, left, right, count, true);
}

Result<Address> string_strchr(Memory& memory, Address source, std::uint8_t byte) {
    byte = static_cast<std::uint8_t>(byte);
    for (std::size_t i = 0; i < memory.byte_limit(); ++i) {
        auto at = memory.advance(source, static_cast<std::int64_t>(i));
        if (!at) return Result<Address>::failure(at.error);
        auto value = memory.load(*at, lowir::TypeKind::U8);
        if (!value) return Result<Address>::failure(value.error);
        const auto current = static_cast<std::uint8_t>(value->bits);
        if (current == byte) return Result<Address>::success(*at);
        if (current == 0) return Result<Address>::success(Address{});
    }
    return Result<Address>::failure(ErrorCode::bounds, "string scan exceeded memory byte limit");
}

Result<Address> string_strrchr(Memory& memory, Address source, std::uint8_t byte) {
    byte = static_cast<std::uint8_t>(byte);
    Address found{};
    bool matched = false;
    for (std::size_t i = 0; i < memory.byte_limit(); ++i) {
        auto at = memory.advance(source, static_cast<std::int64_t>(i));
        if (!at) return Result<Address>::failure(at.error);
        auto value = memory.load(*at, lowir::TypeKind::U8);
        if (!value) return Result<Address>::failure(value.error);
        const auto current = static_cast<std::uint8_t>(value->bits);
        if (current == byte) { found = *at; matched = true; }
        if (current == 0) return Result<Address>::success(matched ? found : Address{});
    }
    return Result<Address>::failure(ErrorCode::bounds, "string scan exceeded memory byte limit");
}

Result<Address> string_strcpy(Memory& memory, Address destination, Address source) {
    auto scan = scan_string(memory, source, memory.byte_limit());
    if (!scan) return Result<Address>::failure(scan.error);
    if (!scan->terminated)
        return Result<Address>::failure(ErrorCode::bounds, "source string has no nul within memory byte limit");
    auto written = memory.write_bytes(destination, scan->bytes);
    if (!written) return Result<Address>::failure(written.error);
    return Result<Address>::success(destination);
}

Result<Address> string_strncpy(Memory& memory, Address destination, Address source,
                               std::size_t count) {
    std::vector<std::uint8_t> bytes;
    bytes.reserve(count);
    bool terminated = false;
    for (std::size_t i = 0; i < count; ++i) {
        std::uint8_t byte = 0;
        if (!terminated) {
            auto at = memory.advance(source, static_cast<std::int64_t>(i));
            if (!at) return Result<Address>::failure(at.error);
            auto value = memory.load(*at, lowir::TypeKind::U8);
            if (!value) return Result<Address>::failure(value.error);
            byte = static_cast<std::uint8_t>(value->bits);
            if (byte == 0) terminated = true;
        }
        bytes.push_back(byte);
    }
    auto written = memory.write_bytes(destination, bytes);
    if (!written) return Result<Address>::failure(written.error);
    return Result<Address>::success(destination);
}

} } // namespace cxc::interpret
