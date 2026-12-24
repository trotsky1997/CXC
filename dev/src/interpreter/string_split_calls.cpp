#include "string_split_calls.hpp"

#include <array>
#include <cstdint>

namespace cxc { namespace interpret {
namespace {

bool is_null(Address address) noexcept {
    return address.allocation == lowir::kNoId;
}

// Read bytes through the interpreter's scalar interface.
Result<std::uint8_t> read_byte(Memory& memory, Address address) {
    auto value = memory.load(address, lowir::TypeKind::U8);
    if (!value) return Result<std::uint8_t>::failure(value.error);
    return Result<std::uint8_t>::success(
        static_cast<std::uint8_t>(value->bits & 0xffu));
}

Result<Address> next(Memory& memory, Address address) {
    return memory.advance(address, 1);
}

Result<std::array<bool, 256>> delimiter_set(Memory& memory, Address delimiters) {
    using SetResult = Result<std::array<bool, 256>>;
    std::array<bool, 256> set{};
    Address cursor = delimiters;
    for (std::size_t scanned = 0; scanned < memory.byte_limit(); ++scanned) {
        auto byte = read_byte(memory, cursor);
        if (!byte) return SetResult::failure(byte.error);
        if (*byte == 0) return SetResult::success(set);
        set[*byte] = true;
        auto advanced = next(memory, cursor);
        if (!advanced) return SetResult::failure(advanced.error);
        cursor = *advanced;
    }
    return SetResult::failure(ErrorCode::limit, "delimiter scan limit exceeded");
}

} // namespace

Result<Address> string_strtok_r(Memory& memory, Address source,
                                Address delimiters, Address saveptr) {
    using AddressResult = Result<Address>;
    auto set_result = delimiter_set(memory, delimiters);
    if (!set_result) return AddressResult::failure(set_result.error);
    const auto& set = *set_result;

    Address cursor = source;
    if (is_null(cursor)) {
        auto saved = memory.load_pointer(saveptr);
        if (!saved) return AddressResult::failure(saved.error);
        cursor = *saved;
    }
    if (is_null(cursor)) return AddressResult::success(Address{});

    // strtok_r discards any leading delimiter sequence.
    bool token_start = false;
    for (std::size_t scanned = 0; scanned < memory.byte_limit(); ++scanned) {
        auto byte = read_byte(memory, cursor);
        if (!byte) return AddressResult::failure(byte.error);
        if (*byte == 0) {
            auto stored = memory.store_pointer(saveptr, Address{});
            if (!stored) return AddressResult::failure(stored.error);
            return AddressResult::success(Address{});
        }
        if (!set[*byte]) {
            token_start = true;
            break;
        }
        auto advanced = next(memory, cursor);
        if (!advanced) return AddressResult::failure(advanced.error);
        cursor = *advanced;
    }
    if (!token_start) {
        return AddressResult::failure(ErrorCode::limit, "delimiter skip limit exceeded");
    }

    const Address token = cursor;
    for (std::size_t scanned = 0; scanned < memory.byte_limit(); ++scanned) {
        auto byte = read_byte(memory, cursor);
        if (!byte) return AddressResult::failure(byte.error);
        if (*byte == 0) {
            auto stored = memory.store_pointer(saveptr, Address{});
            if (!stored) return AddressResult::failure(stored.error);
            return AddressResult::success(token);
        }
        if (set[*byte]) {
            auto zeroed = memory.store(cursor, Scalar{lowir::TypeKind::U8, 0});
            if (!zeroed) return AddressResult::failure(zeroed.error);
            auto after = next(memory, cursor);
            if (!after) return AddressResult::failure(after.error);
            auto stored = memory.store_pointer(saveptr, *after);
            if (!stored) return AddressResult::failure(stored.error);
            return AddressResult::success(token);
        }
        auto advanced = next(memory, cursor);
        if (!advanced) return AddressResult::failure(advanced.error);
        cursor = *advanced;
    }
    return AddressResult::failure(ErrorCode::limit, "token scan limit exceeded");
}

Result<Address> string_strsep(Memory& memory, Address stringp,
                              Address delimiters) {
    using AddressResult = Result<Address>;
    auto set_result = delimiter_set(memory, delimiters);
    if (!set_result) return AddressResult::failure(set_result.error);
    const auto& set = *set_result;

    auto current_result = memory.load_pointer(stringp);
    if (!current_result) return AddressResult::failure(current_result.error);
    Address cursor = *current_result;
    if (is_null(cursor)) return AddressResult::success(Address{});

    const Address token = cursor;
    for (std::size_t scanned = 0; scanned < memory.byte_limit(); ++scanned) {
        auto byte = read_byte(memory, cursor);
        if (!byte) return AddressResult::failure(byte.error);
        if (*byte == 0) {
            auto stored = memory.store_pointer(stringp, Address{});
            if (!stored) return AddressResult::failure(stored.error);
            return AddressResult::success(token);
        }
        if (set[*byte]) {
            auto zeroed = memory.store(cursor, Scalar{lowir::TypeKind::U8, 0});
            if (!zeroed) return AddressResult::failure(zeroed.error);
            auto after = next(memory, cursor);
            if (!after) return AddressResult::failure(after.error);
            auto stored = memory.store_pointer(stringp, *after);
            if (!stored) return AddressResult::failure(stored.error);
            return AddressResult::success(token);
        }
        auto advanced = next(memory, cursor);
        if (!advanced) return AddressResult::failure(advanced.error);
        cursor = *advanced;
    }
    return AddressResult::failure(ErrorCode::limit, "token scan limit exceeded");
}

} } // namespace cxc::interpret
