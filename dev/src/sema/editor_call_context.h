#pragma once
#include "sema/editor_type_identity.h"
#include <string>
#include <vector>
namespace sema {
struct ExprFacts;
struct EditorCallParameter {
    uint32_t position = 0;
    uint32_t type = 0;
    std::string name;
};
struct EditorCallContextFact {
    bool available = false;
    bool arity_known = false;
    bool variadic = false;
    uint32_t return_type = 0;
    std::vector<EditorCallParameter> parameters;
};
// Uses the selected direct function and the report's single shared type table.
EditorCallContextFact DescribeEditorCall(const ExprFacts&, EditorTypeTable&);
bool EditorCallContextFactsUnitTest();
}
