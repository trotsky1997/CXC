// SPDX-License-Identifier: Apache-2.0
#include "driver/native_strict_module_program.h"

int main(int argc, char** argv) {
    if (argc != 8) return 1;
    std::vector<std::string> outputs;
    for (int i = 2; i <= 4; ++i) outputs.emplace_back(argv[i]);
    driver::NativeStrictModuleProgram result;
    std::string error;
    const bool accepted = driver::read_strict_module_program(argv[1], outputs, result, error);
    if (*argv[5]) {
        if (accepted || error != argv[5]) return 2;
        if (result.providers || result.manifest_bytes || !result.units.empty() ||
            !result.sources_by_module.empty()) return 3;
        return 42;
    }
    if (!accepted || !error.empty() || std::to_string(result.manifest_bytes) != argv[6]) return 4;
    std::string order;
    size_t providers = 0, supports = 0;
    for (const auto& unit : result.units) {
        if (!order.empty()) order += ",";
        if (unit.provider) {
            order += unit.module;
            ++providers;
            if (result.sources_by_module.at(unit.module) != unit.source) return 5;
        } else if (unit.support) {
            order += "support";
            ++supports;
        } else order += "importer";
    }
    if (result.providers != providers || result.sources_by_module.size() != providers ||
        result.support_units != supports || result.source_groups != (supports != 0)) return 6;
    return order == argv[7] ? 42 : 7;
}
