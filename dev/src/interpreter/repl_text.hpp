#pragma once

#include "scalar.hpp"
#include <cstddef>
#include <string>
#include <string_view>

namespace cxc { namespace interpret {

Result<std::uint8_t> decode_repl_character_literal(std::string_view source);

// Owning UTF-8 byte sequence with byte-based indexing and a size limit.
class ReplText {
    std::string bytes_;
public:
    static constexpr std::size_t default_limit = 1024 * 1024;

    ReplText() = default;
    explicit ReplText(std::string bytes) : bytes_(std::move(bytes)) {}
    std::string_view bytes() const noexcept { return bytes_; }
    std::size_t size() const noexcept { return bytes_.size(); }
    Result<std::uint8_t> at(std::size_t index) const;

    static Result<ReplText> from_literal(std::string_view source,
                                         std::size_t max_bytes = default_limit);
    Result<ReplText> concat(const ReplText& other,
                            std::size_t max_bytes = default_limit) const;
    std::string display() const;
};

} } // namespace cxc::interpret
