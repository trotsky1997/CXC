// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <string>
#include <vector>

namespace cxc { namespace interpretation {
struct InputLowering {
    std::string source;
    std::string lowir;
    std::vector<std::string> argv;
};

struct InputPlan {
    std::vector<InputLowering> files;
    std::string language;
    std::string error;
    bool supported() const { return error.empty() && !files.empty(); }
};
} }
