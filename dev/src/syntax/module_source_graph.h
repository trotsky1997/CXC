// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "syntax/module_intent_document.h"
#include "syntax/syntax_unit.h"
#include <memory>
#include <string>
#include <vector>

namespace syntax {
// Caller explicitly identifies eligible local source paths. No filename guessing,
// default search, BMI, or semantic module identity.
struct ModuleSourceCandidate {
    std::string requested_spelling;
    std::string path;
};
struct ModuleSourceNode {
    std::string path;
    std::unique_ptr<SyntaxUnit> syntax;
    ModuleIntentDocument document;
    // Source candidate edges, NOT imported semantic name lookup.
    std::vector<size_t> source_edges;
};
struct ModuleSourceGraph {
    std::vector<std::unique_ptr<ModuleSourceNode>> nodes;
};
// Candidate spelling must match target's actual parsed named-interface spelling.
// Any missing candidate, duplicate key, mismatch, cycle or parse failure leaves
// result empty. No TranslationUnit is created for semantic analysis.
bool inspect_module_source_graph(const PreprocessorOptions&,
    const std::vector<ModuleSourceCandidate>&, const std::string& root,
    ModuleSourceGraph& result, std::string& error);
}
