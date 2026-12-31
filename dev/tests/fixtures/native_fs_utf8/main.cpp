// SPDX-License-Identifier: Apache-2.0
#include <filesystem>
#include <string>
#include <type_traits>

namespace fs = std::filesystem;
static_assert(std::is_same_v<decltype(fs::path{}.u8string()),std::u8string>);
static_assert(std::is_same_v<decltype(fs::path{}.generic_u8string()),std::u8string>);

int main() {
    const std::string bytes = "a//\xe6\x96\x87/\xf0\x9f\x93\x81/";
    const auto p = fs::u8path(bytes);
    const std::u8string native = p.u8string();
    const auto generic = p.generic_u8string();
    if (native != u8"a//文/📁/" || generic != u8"a/文/📁/") return 1;
    if (native.data()[native.size()] || generic.data()[generic.size()]) return 2;
    if (std::string(native.begin(),native.end()) != bytes ||
        std::string(reinterpret_cast<const char*>(native.data()),native.size()) != bytes) return 3;
    if (fs::path(native).native() != bytes || fs::path(u8"a//文/📁/").native() != bytes) return 4;
    if (fs::u8path(native.begin(),native.end()).native() != bytes ||
        fs::u8path(bytes.begin(),bytes.end()).native() != bytes) return 5;
    if (fs::u8path(bytes.c_str()).native() != bytes || fs::u8path(native).native() != bytes) return 6;
    const std::string counted("x\0y\xff",4);
    const auto raw = fs::u8path(counted).u8string();
    if (raw.size()!=4 || raw[1] || raw[3]!=255 || fs::path(raw).native()!=counted) return 7;
    if (!fs::u8path("").generic_u8string().empty()) return 8;
    return 42;
}
