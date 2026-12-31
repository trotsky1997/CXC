// SPDX-License-Identifier: Apache-2.0
#include "msvc_artifacts.hpp"

int main() {
    using cx::Json;
    const cx::string owner("p");
    const Json package(owner);
    if (package != owner || owner != package || !(owner == package) || !(package == owner)) return 1;
    const Json other(17);
    if (other == owner || owner == other || !(owner != other) || !(other != owner)) return 2;

    const Json identity{{"configuration", "release"}, {"standard", 23},
                        {"toolsetVersion", "14.4"}, {"runtime", "dynamic"}};
    const Json metadata{{"node", owner}, {"package", "pkg"}, {"target", "x64"}, {"version", "1"}};
    const Json target{{"output", "lib"}, {"kind", "static"}, {"abi", identity}, {"packageMetadata", metadata}};
    const Json module{{"name", "example"}, {"ifc", "example.ifc"}, {"imports", Json::array()}};
    const Json expected{{"package", owner}, {"moduleDelivery", module}};
    const Json unrelated{{"package", "other"}, {"moduleDelivery", module}};
    const auto products = Json::array({"lib", "example.ifc"});
    const Json action1{{"metadata", unrelated}, {"outputs", products}};
    const Json action2{{"metadata", expected}, {"outputs", products}};
    const Json plan{{"mode", "build"}, {"root", "."}, {"target", target},
                    {"actions", Json::array({action1, action2})}};
    const Json execution{{"success", true}, {"producedOutputs", products}};
    const Json report = cx::msvc::completed_artifact_report(plan, execution);
    if (!report.at("ok").get<bool>() || report.at("artifacts").size() != 1) return 3;
    const auto& modules = report.at("modules");
    if (modules.size() != 1 || modules.at(0).at("node") != owner ||
        modules.at(0).at("module_name") != "example") return 4;
    return 42;
}
