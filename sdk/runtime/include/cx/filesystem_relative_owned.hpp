// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "filesystem.hpp"
#include <string>
#include <string_view>

namespace cx::filesystem {

enum class path_spelling : unsigned char {
    native,
    posix,
    windows
};

constexpr path_spelling native_path_spelling() noexcept {
#if defined(_WIN64) || defined(_WIN32)
    return path_spelling::windows;
#else
    return path_spelling::posix;
#endif
}

std::string lexically_normal(std::string_view p,
                             path_spelling spelling = path_spelling::native);

std::string lexically_relative(std::string_view p,
                               std::string_view base,
                               path_spelling spelling = path_spelling::native);

std::string lexically_proximate(std::string_view p,
                                std::string_view base,
                                path_spelling spelling = path_spelling::native);

std::wstring lexically_normal(std::wstring_view p,
                              path_spelling spelling = path_spelling::native);

std::wstring lexically_relative(std::wstring_view p,
                                std::wstring_view base,
                                path_spelling spelling = path_spelling::native);

std::wstring lexically_proximate(std::wstring_view p,
                                 std::wstring_view base,
                                 path_spelling spelling = path_spelling::native);

std::filesystem::path lexically_normal(const std::filesystem::path& p);

std::filesystem::path lexically_relative(const std::filesystem::path& p,
                                         const std::filesystem::path& base);

std::filesystem::path lexically_proximate(const std::filesystem::path& p,
                                          const std::filesystem::path& base);

} // namespace cx::filesystem
