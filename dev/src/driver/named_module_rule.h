// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "syntax/module_intent_document.h"
#include "support/json_string.h"
#include <set>
namespace driver {
inline void write_named_module_rule(std::ostream& out, const syntax::ModuleIntentDocument& doc, const std::string& target) {
    const auto& intro = doc.introducer;
    out << "{\"version\":1,\"revision\":0,\"rules\":[{\"primary-output\":";
    support::write_json_string(out, target);
    if (intro.kind=="module-interface" || intro.kind=="module-partition") {
        out << ",\"provides\":[{\"logical-name\":";
        support::write_json_string(out, intro.name);
        out << ",\"is-interface\":" << (intro.exported ? "true" : "false") << "}]";
    }
    std::set<std::string> required;
    if (intro.kind=="module-implementation") required.insert(intro.name);
    for (const auto& entry : doc.imports) required.insert(entry.name);
    if (!required.empty()) {
        out << ",\"requires\":[";
        bool comma=false;
        for (const auto& name: required) {
            if (comma) out << ',';
            out << "{\"logical-name\":"; support::write_json_string(out,name); out << '}';
            comma=true;
        }
        out << ']';
    }
    out << "}]}\n";
}
}
