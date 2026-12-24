#include "repl_script_arguments.hpp"

#include <string>
#include <utility>

namespace cxc { namespace interpret {

ReplScriptArguments::ReplScriptArguments(ReplScriptArguments&& other) noexcept
    : arguments_(std::move(other.arguments_)) {
    other.reset();
}

ReplScriptArguments& ReplScriptArguments::operator=(ReplScriptArguments&& other) noexcept {
    if (this != &other) {
        arguments_ = std::move(other.arguments_);
        other.reset();
    }
    return *this;
}

Result<bool> ReplScriptArguments::set(const std::vector<std::string_view>& arguments) {
    if (arguments.size() > max_arguments)
        return Result<bool>::failure(ErrorCode::limit, "script argument count limit exceeded");

    std::size_t total = 0;
    for (std::string_view argument : arguments) {
        if (argument.size() > max_total_bytes - total)
            return Result<bool>::failure(ErrorCode::limit, "script argument byte limit exceeded");
        total += argument.size();
    }

    std::vector<ReplText> owned;
    owned.reserve(arguments.size());
    for (std::string_view argument : arguments) {
        // ReplText's public string constructor preserves the supplied bytes,
        // including embedded NULs, quotes and backslashes.
        owned.emplace_back(std::string(argument));
    }
    arguments_.swap(owned);
    return Result<bool>::success(true);
}

Result<ReplText> ReplScriptArguments::get(std::size_t index) const {
    if (index >= arguments_.size())
        return Result<ReplText>::failure(ErrorCode::bounds, "script argument index out of range");
    return Result<ReplText>::success(arguments_[index]);
}

} } // namespace cxc::interpret
