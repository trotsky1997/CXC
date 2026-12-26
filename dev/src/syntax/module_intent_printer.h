// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "syntax/module_intent_document.h"
#include "syntax/ast_printer.h"
#include "syntax/ast.h"
#include "support/byte_output.h"
namespace syntax {
// Real syntax-only borrowed view. Subtree bytes are streamed with the
// original physical-line prefix; no intermediate string or input stream.
inline bool PrintModuleIntentDocument(const ModuleIntentDocument& doc,cxc::support::DumpOutput& out) {
    using cxc::support::byte_output::write_report;
    auto fragment=[](WrittenModuleFragment p){
        return p==WrittenModuleFragment::Global ? "global" : p==WrittenModuleFragment::Private ? "private" : "purview";
    };
    auto intent=[&](const NativeModuleIntent& x) {
        if(!write_report(out,"  ",x.kind,' ',(x.written_name.empty()?x.name:x.written_name),
            " fragment=",fragment(x.fragment),(x.exported?" export":""),'\n'))return false;
        for(const auto& group:x.attributes){
            if(!write_report(out,"    attribute-specifier"))return false;
            for(const auto& token:group)if(!write_report(out,' ',token))return false;
            if(!write_report(out,'\n'))return false;
        }
        return true;
    };
    auto declaration=[&](const ModuleDeclarationIntent& entry){
        if(!write_report(out,"  declaration fragment=",fragment(entry.fragment)," export=",
            (entry.form==WrittenExportForm::Direct?"direct":entry.form==WrittenExportForm::Block?"block":"none"),'\n'))return false;
        auto decl=const_cast<Decl*>(entry.declaration);
        TranslationUnit subtree{{&decl,1}};
        return PrintTranslationUnit(subtree,out,cxc::support::DumpIndent::module_subtree);
    };
    auto group=[&](WrittenModuleFragment p){
        for(const auto& entry:doc.order) {
            if(entry.import) {
                const auto& i=doc.imports[entry.index];
                if(i.fragment==p&&!intent(i))return false;
            } else {
                const auto& d=doc.declarations[entry.index];
                if(d.fragment==p&&!declaration(d))return false;
            }
        }
        return true;
    };
    if(!write_report(out,"module-translation-unit\n"))return false;
    if(doc.has_global_fragment&&(!write_report(out,"  global-module-fragment\n")||!group(WrittenModuleFragment::Global)))return false;
    if(!doc.introducer.name.empty()&&!intent(doc.introducer))return false;
    if(!group(WrittenModuleFragment::Purview))return false;
    if(doc.has_private_fragment&&(!write_report(out,"  private-module-fragment\n")||!group(WrittenModuleFragment::Private)))return false;
    return cxc::support::byte_output::good(out);
}
}
