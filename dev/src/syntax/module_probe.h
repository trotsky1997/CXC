// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "syntax/parse_token_stream.h"
#include <string>
#include <utility>

namespace syntax {
// An unsupported construct observed in the actual, preprocessed token stream.
// This does not claim a module identity or make any declarations visible.
struct NativeModuleSyntax {
    std::string kind, name;
    uint32_t location = 0;
    bool exported = false;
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
void reject_native_module_declaration(ParseTokenStream&);
}
