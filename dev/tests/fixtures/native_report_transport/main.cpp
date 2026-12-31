// SPDX-License-Identifier: Apache-2.0
#include "driver/native_strict_report.h"

int main() {
    driver::NativeStrictReport report;
    report.cxx_edition = 29;
    report.findings.push_back({"CXN0001", std::string("A\0B\n\t\x1f", 6), "a\\b\"c", 4294967296ULL, 17, true});
    if (report.accepted() || report.provisional_complete()) return 1;
    if (!report.publish("report.jsonl")) return 2;
    if (report.publish("missing/report.jsonl")) return 3;
    driver::NativeOutputTransaction file("unused");
    if (!file.open()) return 4;
    std::array<std::string, 2> sources = {"a.cpp", "b.cpp"};
    if (report.grouped_expected_ownership.write(file.output(), sources, 29, "out", 1)) return 5;
    return 42;
}
