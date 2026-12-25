// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "syntax/module_declaration_origins.h"

namespace syntax {
// Negative-only early constraint. No value indicates legal or public export;
// even declarations with no written export may be implicit redeclarations.
enum class ModuleExportConstraint {
    UnknownOrigin,
    RequiresSemanticResolution,
    RejectExplicitStaticName,
    RejectExplicitUnnamedNamespace
};
struct ModuleExportConstraintResult {
    ModuleExportConstraint constraint = ModuleExportConstraint::UnknownOrigin;
    uint32_t location = 0;
};
// Only checks explicitly written, unambiguous namespace-level constructs.
// Does not classify namespace contents, redeclarations, canonical semantic
// bindings, module attachment, visibility, or type information.
ModuleExportConstraintResult check_written_module_export(
    const ModuleDeclarationOrigins&, const Decl*);
}
