// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "syntax/module_intent_document.h"
#include "syntax/ast_printer.h"
#include <sstream>
namespace syntax {
// A view of the real borrowed declaration AST. Never a BMI, type, or
// visibility report; spelling and fragment labels describe written syntax.
inline void PrintModuleIntentDocument(const ModuleIntentDocument& doc,std::ostream& out) {
    auto fragment=[](WrittenModuleFragment p){
        return p==WrittenModuleFragment::Global ? "global" : p==WrittenModuleFragment::Private ? "private" : "purview";
    };
    auto intent=[&](const NativeModuleIntent& x) {
        out << "  " << x.kind << ' ' << (x.written_name.empty()?x.name:x.written_name)
            << " fragment=" << fragment(x.fragment) << (x.exported?" export":"") << '\n';
        for(const auto& group:x.attributes){
            out << "    attribute-specifier";
            for(const auto& token:group)out << ' ' << token;
            out << '\n';
        }
    };
    auto declaration=[&](const ModuleDeclarationIntent& entry){
        out << "  declaration fragment=" << fragment(entry.fragment) << " export="
            << (entry.form==WrittenExportForm::Direct?"direct":entry.form==WrittenExportForm::Block?"block":"none") << '\n';
        auto decl=const_cast<Decl*>(entry.declaration);
        TranslationUnit subtree{{&decl,1}};
        std::ostringstream text;
        PrintTranslationUnit(subtree,text);
        std::istringstream lines(text.str());
        for(std::string line;std::getline(lines,line);)out << "    " << line << '\n';
    };
    auto group=[&](WrittenModuleFragment p){
        for(const auto& entry:doc.order) {
            if(entry.import) {
                const auto& i=doc.imports[entry.index];
                if(i.fragment==p)intent(i);
            } else {
                const auto& d=doc.declarations[entry.index];
                if(d.fragment==p)declaration(d);
            }
        }
    };
    out << "module-translation-unit\n";
    if(doc.has_global_fragment){out << "  global-module-fragment\n";group(WrittenModuleFragment::Global);}
    if(!doc.introducer.name.empty())intent(doc.introducer);
    group(WrittenModuleFragment::Purview);
    if(doc.has_private_fragment){out << "  private-module-fragment\n";group(WrittenModuleFragment::Private);}
}
}
