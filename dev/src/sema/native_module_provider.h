// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <unordered_set>

namespace syntax { struct ModuleIntentDocument; struct ModuleDeclarationIntent; struct TranslationUnit; }
namespace sema {
struct SemanticGraph;
struct FunctionEntity;
struct NativeStrictScopeResult;

// S17 closed scalar provider record. These stable tags are semantic ABI
// types, not source spellings or a general C++ type/BMI representation.
enum class NativeModuleScalar : uint8_t { Void=0, I32=1, U32=2, Bool=3 };
struct NativeModuleExport
{
    std::string name, symbol;
    NativeModuleScalar result = NativeModuleScalar::Void;
    std::vector<NativeModuleScalar> parameters;
    bool is_noexcept = false;
    uint32_t location = UINT32_MAX; // actual declared identifier
    const FunctionEntity* entity = nullptr; // borrowed actual semantic identity
};
struct NativeModuleProviderFinding
{
    uint32_t location = UINT32_MAX;
    std::string message;
};
struct NativeModuleProviderResult
{
    std::string module;
    std::vector<NativeModuleExport> exports;
    // Source checked definitions, not a promise of emission or importer visibility.
    std::vector<const FunctionEntity*> private_functions;
    uint64_t declarations_checked = 0, signature_checks = 0, private_fragment_definitions = 0,support_declarations = 0;
    bool has_private_fragment = false;
    std::vector<NativeModuleProviderFinding> findings;
    bool accepted() const { return findings.empty() && !module.empty() && !exports.empty(); }
};

// Only after genuine Native analysis of the same module-owned declaration
// AST and the prior Native Strict source check. Actual LowIR initialization,
// physical object/ABI, and BMI publication validation remain separate.
NativeModuleProviderResult CheckNativeModuleProvider(const syntax::ModuleIntentDocument&,
    const syntax::TranslationUnit&,const SemanticGraph&,const NativeStrictScopeResult&,
    uint32_t builtin_begin=0,uint32_t builtin_end=0,bool allow_imports=false,
    const std::unordered_set<const FunctionEntity*>* support_bindings=nullptr);
const FunctionEntity* NativeModuleSupportDeclaration(const syntax::ModuleDeclarationIntent&,const SemanticGraph&);
} // namespace sema
