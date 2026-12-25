#include "driver/named_module_rule.h"
#include <cassert>
#include <sstream>
int main() {
    syntax::ModuleIntentDocument doc{};
    auto encode = [&](){std::ostringstream out; driver::write_named_module_rule(out, doc, "x\".o"); return out.str();};
    auto text = encode();
    assert(text.find("x\\\".o") != text.npos && text.find("provides")==text.npos && text.find("requires")==text.npos);
    doc.introducer.kind="module-partition"; doc.introducer.name="M:detail";
    syntax::NativeModuleIntent import; import.name="M:other";
    doc.imports = {import,import}; text=encode();
    assert(text.find("\"is-interface\":false")!=text.npos && text.find("M:other")==text.rfind("M:other"));
    doc.introducer.kind="module-implementation"; doc.introducer.name="M"; text=encode();
    assert(text.find("provides")==text.npos && text.find("\"logical-name\":\"M\"")!=text.npos);
}
