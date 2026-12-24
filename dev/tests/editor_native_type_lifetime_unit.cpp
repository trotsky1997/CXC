#include "sema/editor_type_spelling.h"
#include "sema/editor_result_contract.h"
#include "sema/editor_call_context.h"
#include "sema/editor_constraint_observations.h"
#include "sema/editor_reference_contract.h"
#include "sema/editor_declaration_facts.h"
#include "sema/editor_exception_facts.h"
#include "sema/editor_inlay_facts.h"
#include "sema/semantic_graph.h"
#include <cassert>
int main(){
    using namespace sema;
    assert(SpellEditorType(nullptr).status==EditorTypeSpellingStatus::NullType);
    Type fundamental{};fundamental.kind=TypeKind::Fundamental;
    Type pointer{};pointer.kind=TypeKind::Pointer;pointer.element=&fundamental;
    auto spelling=SpellEditorType(&pointer);
    assert(spelling.status==EditorTypeSpellingStatus::Supported && spelling.spelling.find('*')!=std::string::npos);
    Type value{};value.kind=TypeKind::Value;value.element=&fundamental;value.bound=1;
    Type type{};type.kind=TypeKind::Function;type.owner=&value;
    FunctionEntity fn{};fn.type=&type;
    auto noexcept_fact=GetEditorExceptionFacts(fn);
    assert(noexcept_fact.noexcept_value==EditorNoexcept::NonThrowing);
    value.bound=0;assert(GetEditorExceptionFacts(fn).noexcept_value==EditorNoexcept::PotentiallyThrowing);
    assert(EditorInlayFactsUnitTest());
    assert(EditorDeclarationFactsUnitTest());
    assert(EditorResultContractUnit());
    assert(EditorCallContextFactsUnitTest());
    assert(EditorConstraintObservationsUnitTest());
    assert(EditorReferenceContractUnitTest());
}
