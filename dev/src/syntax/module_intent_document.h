// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "syntax/module_probe.h"
#include <cstddef>
#include <vector>

namespace syntax {
struct Decl;
enum class WrittenExportForm : uint8_t { None, Direct, Block };
struct ModuleDeclarationIntent {
    const Decl* declaration = nullptr;
    uint32_t export_location = 0;
    WrittenExportForm form = WrittenExportForm::None;
    WrittenModuleFragment fragment = WrittenModuleFragment::Purview;
};

// Internal syntax-only inspection record. AST pointers live in the caller's
// parser arena. No semantic module identity, import resolution or visibility
// is represented here. Never feed this document into ordinary semantic analysis.
struct ModuleSyntaxEntry { bool import; std::size_t index; };
// These bounds cover the explicit module syntax records, not arbitrary
// declarations nested inside an ordinary AST node.
constexpr std::size_t kModuleAstEntryBudget=4096;
constexpr std::size_t kModuleAstSpellingBudget=1024*1024;
struct ModuleIntentDocument {
    NativeModuleIntent introducer;
    bool has_global_fragment = false, has_private_fragment = false;
    uint32_t global_fragment_location = 0, private_fragment_location = 0;
    std::vector<NativeModuleIntent> imports;
    std::vector<ModuleDeclarationIntent> declarations;
    std::vector<ModuleSyntaxEntry> order;
};
}
