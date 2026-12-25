// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "syntax/parse_token_stream.h"
#include <string>
#include <optional>
#include <utility>

namespace syntax {
// An unsupported construct observed in the actual, preprocessed token stream.
// This does not claim a module identity or make any declarations visible.
struct NativeModuleSyntax {
    std::string kind, name;
    uint32_t location = 0;
    bool exported = false;
};
// Keep the existing diagnostic payload/exception ABI unchanged.
enum class WrittenModuleFragment : uint8_t { Global, Purview, Private };
struct NativeModuleIntent : NativeModuleSyntax {
    std::string written_name;
    std::vector<std::vector<std::string>> attributes;
    WrittenModuleFragment fragment = WrittenModuleFragment::Purview;
    // How many genuine preprocessed tokens comprise the recognition.
    // Export-declaration and export-block are prefixes only, not parsed ASTs.
    uint32_t recognized_tokens = 0;
    bool complete_introducer = false;
};
class UnsupportedNativeModule : public ParseError {
public:
    explicit UnsupportedNativeModule(NativeModuleSyntax syntax)
        : ParseError(syntax.location,"native frontend does not yet load C++ modules; use ordinary declarations/headers or the explicit compiled module path"),
          syntax_(std::move(syntax)) {}
    const NativeModuleSyntax& syntax() const { return syntax_; }
private:
    NativeModuleSyntax syntax_;
};

// Called only at a C++20+ namespace declaration boundary. Peeks real tokens;
// it never erases module/import/export source or supplies invented declarations.
// Comments, inactive preprocessing branches, strings and function-local names
// are handled by the existing preprocessor/parser rather than a text scan.
bool native_module_introducer(const ParseToken&);
// Non-consuming recognizer. The result is purely syntactic and carries no
// semantic identity; the caller must still enforce the unsupported gate.
std::optional<NativeModuleIntent> inspect_native_module_intent(ParseTokenStream&);
void reject_native_module_declaration(ParseTokenStream&);
}
