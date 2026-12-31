// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "syntax/module_intent_document.h"
#include "support/json_string.h"
#include <set>
namespace driver {
inline void write_named_module_rule(std::ostream& out, const syntax::ModuleIntentDocument& doc, const std::string& target,
                                    bool ordinary=false) {
    const auto& intro = doc.introducer;
    out << "{\"version\":1,\"revision\":0,\"rules\":[{\"primary-output\":";
    support::write_json_string(out, target);
    if (intro.kind=="module-interface" || intro.kind=="module-partition") {
        out << ",\"provides\":[{\"logical-name\":";
        support::write_json_string(out, intro.name);
        out << ",\"is-interface\":" << (intro.exported ? "true" : "false") << "}]";
    }
    // P1689's dependency set cannot distinguish a direct import from
    // a re-export. Only the explicitly requested CXC extension preserves
    // the ordered direct edges used by ordinary module compilation.
    if (ordinary) {
        out << ",\"x-cxc-imports\":[";
        bool comma=false;
        for (const auto& entry : doc.imports) {
            if (comma) out << ',';
            out << "{\"logical-name\":";
            support::write_json_string(out,entry.name);
            out << ",\"reexport\":" << (entry.exported?"true":"false") << '}';
            comma=true;
        }
        out << ']';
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
