// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <string>

namespace cxc::interpretation {
// Caller supplies the nonempty private directory already checked by the plan.
inline std::string input_plan_lowir_path(const std::string& temporary_directory,std::size_t n) {
    return temporary_directory + (temporary_directory.back() == '/' || temporary_directory.back() == '\\' ? "" : "/") +
        "program-" + std::to_string(n) + ".lowir";
}
}
