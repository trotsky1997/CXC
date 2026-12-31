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
// is represented here. Only the live parser's complete declaration tree
// can be analyzed. A scanner document never supplies semantic bindings.
struct ModuleSyntaxEntry { bool import; std::size_t index; };
// These bounds cover the explicit module syntax records, not arbitrary
// declarations nested inside an ordinary AST node.
constexpr std::size_t kModuleAstEntryBudget=4096;
constexpr std::size_t kModuleAstSpellingBudget=1024*1024;
struct OrdinaryModuleSyntax {
    uint32_t builtin_begin=0, builtin_end=0;
    std::vector<Decl*> prelude;
};
struct ModuleIntentDocument {
    NativeModuleIntent introducer;
    bool has_global_fragment = false, has_private_fragment = false;
    uint32_t global_fragment_location = 0, private_fragment_location = 0;
    std::vector<NativeModuleIntent> imports;
    std::vector<ModuleDeclarationIntent> declarations;
    std::vector<ModuleSyntaxEntry> order;
};
}
