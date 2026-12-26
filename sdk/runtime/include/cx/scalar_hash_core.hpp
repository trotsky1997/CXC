// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>

namespace cx::rt {

// The finite Native LP64 scalar hash prerequisite for the actual vendor
// bool, int64_t, uint64_t and uint8_t cases. This deterministic mapping
// uses the language-defined conversion to the unsigned size result;
// no salt, crypto, distribution or general std::hash claim.
static_assert(sizeof(std::size_t) == 8, "scalar hash prerequisite requires the Native LP64 size model");

template<class T> struct scalar_hash; // Other types deliberately unsupported.

template<> struct scalar_hash<bool> {
    constexpr std::size_t operator()(bool value) const noexcept {
        return static_cast<std::size_t>(value);
    }
};
template<> struct scalar_hash<std::int64_t> {
    constexpr std::size_t operator()(std::int64_t value) const noexcept {
        return static_cast<std::size_t>(value);
    }
};
template<> struct scalar_hash<std::uint64_t> {
    constexpr std::size_t operator()(std::uint64_t value) const noexcept {
        return static_cast<std::size_t>(value);
    }
};
template<> struct scalar_hash<std::uint8_t> {
    constexpr std::size_t operator()(std::uint8_t value) const noexcept {
        return static_cast<std::size_t>(value);
    }
};

} // namespace cx::rt
