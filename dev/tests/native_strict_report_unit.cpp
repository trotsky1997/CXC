// SPDX-License-Identifier: Apache-2.0
#include "driver/native_strict_report.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <sstream>

int main(int argc, char** argv) {
    assert(argc == 2);
    driver::NativeStrictReport report;
    assert(!report.accepted());
    report.functions = 2;
    report.cxx_edition = 26;
    report.edition_feature_checks = 3;
    report.source_functions_checked = 3;
    report.constant_only_functions = 1;
    report.initialized_functions = 1;
    assert(!report.accepted());
    report.initialized_functions = 2;
    report.initialization_partitions = 2;
    report.conversion_checks = 7;
    report.selected_call_checks = 3;
    report.template_instance_checks = 2;
    report.template_call_checks = 5;
    report.template_instance_reuses = 3;
    report.constraint_selection_checks = 2;
    report.specialization_checks = 1;
    report.normalized_constraint_selection_checks = 1;
    report.constant_value_checks = 3;
    report.constant_call_checks = 2;
    assert(report.accepted());
    std::ostringstream out;
    assert(report.write(out));
    assert(out.str().find("\"sourceFunctionsChecked\":3") != std::string::npos);
    assert(out.str().find("\"constantOnlyFunctions\":1") != std::string::npos);
    assert(out.str().find("\"cxxEdition\":26") != std::string::npos);
    assert(out.str().find("\"editionFeatureChecks\":3") != std::string::npos);
    assert(out.str().find("\"accepted\":true") != std::string::npos);
    assert(out.str().find("\"frontend\":\"CXCfronted\"") != std::string::npos);
    assert(out.str().find("\"scope\":\"native-language-edition-scope-v1\"") != std::string::npos);
    assert(out.str().find("\"fullStrict\":false") != std::string::npos);
    assert(out.str().find("\"conversionChecks\":7") != std::string::npos);
    assert(out.str().find("\"selectedCallChecks\":3") != std::string::npos);
    assert(out.str().find("\"templateInstanceChecks\":2") != std::string::npos);
    assert(out.str().find("\"templateCallChecks\":5") != std::string::npos);
    assert(out.str().find("\"templateInstanceReuses\":3") != std::string::npos);
    assert(out.str().find("\"constraintSelectionChecks\":2") != std::string::npos);
    assert(out.str().find("\"specializationChecks\":1") != std::string::npos);
    assert(out.str().find("\"normalizedConstraintSelectionChecks\":1") != std::string::npos);
    assert(out.str().find("\"constantValueChecks\":3") != std::string::npos);
    assert(out.str().find("\"constantCallChecks\":2") != std::string::npos);
    report.findings.push_back({"CXN0001","unknown \"quoted\"\nfield","x\\name.cpp",5,9,true});
    assert(!report.accepted());
    const auto path = std::filesystem::path(argv[1]) / "strict.jsonl";
    assert(report.publish(path.string()));
    std::ifstream input(path);
    std::string all{std::istreambuf_iterator<char>(input),{}};
    assert(all.find("\"unsupported\":true") != std::string::npos);
    assert(all.find("unknown \\\"quoted\\\"\\u000afield") != std::string::npos);
    assert(all.find("\"accepted\":false") != std::string::npos);
    const auto alias = std::filesystem::path(argv[1]) / "alias.jsonl";
    std::filesystem::create_symlink(path,alias);
    assert(!report.publish(alias.string()));
}
