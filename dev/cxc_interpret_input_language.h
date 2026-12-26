// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <string>

namespace cxc { namespace interpretation {
inline std::string input_plan_language(const std::string& source) {
    const std::size_t slash = source.find_last_of("/\\");
    const std::size_t dot = source.find_last_of('.');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return {};
    const std::string ext = source.substr(dot);
    if (ext == ".c") return "c";
    if (ext == ".C" || ext == ".cc" || ext == ".cpp" || ext == ".cxx" || ext == ".c++" || ext == ".CPP" ||
        ext == ".cppm" || ext == ".ixx" || ext == ".mpp" || ext == ".cxxm") return "c++";
    return {};
}
} }
