#include "sema/editor_facts_dump.h"

#include <sstream>
#include <string>

#include "sema/expression_facts.h"

namespace sema {

bool EditorFactsDumpUnitTest()
{
    std::ostringstream out;
    std::string text = "a\"\\\b\f\n\r\t";
    text.push_back('\0');
    text.push_back('\x1f');
    editor_dump_detail::WriteString(out, text);
    if (out.str() != "\"a\\\"\\\\\\b\\f\\n\\r\\t\\u0000\\u001f\"") return false;

    ExprFacts facts = {};
    Conversion conversion = {};
    if (editor_dump_detail::ExpectedType(facts)) return false;
    facts.conversion = &conversion;
    if (editor_dump_detail::ExpectedType(facts) != conversion.target) return false;
    return true;
}

} // namespace sema
