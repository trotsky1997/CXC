// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "syntax/module_probe.h"
#include <vector>

namespace syntax {
struct Decl;
enum class WrittenExportForm : uint8_t { None, Direct, Block };
struct ModuleDeclarationIntent {
    const Decl* declaration = nullptr;
    uint32_t export_location = 0;
    WrittenExportForm form = WrittenExportForm::None;
};

// Internal syntax-only inspection record. AST pointers live in the caller's
// parser arena. No semantic module identity, import resolution or visibility
// is represented here. Never feed this document into ordinary semantic analysis.
struct ModuleIntentDocument {
    NativeModuleIntent introducer;
    std::vector<NativeModuleIntent> imports;
    std::vector<ModuleDeclarationIntent> declarations;
};
}
