// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace driver { struct NativeModuleBmiRecord; }
namespace syntax { struct CallExpr; }
namespace sema {
struct Binding;
struct ExprFacts;
struct SemanticGraph;

// Borrow actual decoded interface records throughout semantic analysis.
// No provider body, trusted executable identity, or Strict safety certificate
// is conveyed by this signature-only interface.
struct NativeModuleImportSpec {
    const driver::NativeModuleBmiRecord* record=nullptr;
    uint32_t location=UINT32_MAX;
};
struct NativeModuleImportBinding {
    const driver::NativeModuleBmiRecord* record=nullptr;
    const Binding* binding=nullptr;
    uint32_t location=UINT32_MAX;
};
struct NativeModuleImportCall {
    const syntax::CallExpr* expression=nullptr;
    const ExprFacts* facts=nullptr;
};
struct NativeModuleImportFinding {
    uint32_t location=UINT32_MAX;
    std::string message;
};
struct NativeModuleImportResult {
    std::vector<NativeModuleImportFinding> findings;
    std::vector<std::string> imported_symbols;
    uint64_t typed_bindings=0, imported_calls=0;
    uint64_t typed_signature_checks=0, visible_binding_checks=0;
    bool accepted() const {return findings.empty() && typed_bindings!=0;}
};

// Validate the actual global lookup entries and selected calls after Native
// semantic analysis. Input module/version/target/order and non-direct uses
// are rejected at their respective parser/reader/analyzer boundaries.
NativeModuleImportResult CheckNativeModuleImport(
    const std::vector<NativeModuleImportBinding>&,
    const std::vector<NativeModuleImportCall>&,
    const SemanticGraph&,uint32_t edition);
}
