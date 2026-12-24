#pragma once

#include "repl_text.hpp"
#include <cstddef>
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

// Owns the arguments of one script invocation. Arguments are raw byte strings
// supplied by the caller, with no literal parsing or UTF-8 normalization.
class ReplScriptArguments {
    std::vector<ReplText> arguments_;

public:
    static constexpr std::size_t max_arguments = 4096;
    static constexpr std::size_t max_total_bytes = ReplText::default_limit;

    ReplScriptArguments() = default;
    ReplScriptArguments(const ReplScriptArguments&) = default;
    ReplScriptArguments& operator=(const ReplScriptArguments&) = default;
    ReplScriptArguments(ReplScriptArguments&& other) noexcept;
    ReplScriptArguments& operator=(ReplScriptArguments&& other) noexcept;

    // Replace the store on success. On failure, the previous arguments remain
    // available. Input views need only remain valid for the duration of the call.
    Result<bool> set(const std::vector<std::string_view>& arguments);
    void reset() noexcept { arguments_.clear(); }
    std::size_t size() const noexcept { return arguments_.size(); }
    Result<ReplText> get(std::size_t index) const;
};

} } // namespace cxc::interpret
