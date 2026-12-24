#include "sema/editor_reference_contract.h"
#include "sema/semantic_graph.h"
#include "syntax/ast_statements.h"

namespace sema {
namespace {

struct OwnerLocationFixture
{
    const Scope* owner;
    uint32_t location;
};

EditorReferenceOwnerLocation LocateFixtureOwner(const Scope& owner, const void* context)
{
    const auto* fixture = static_cast<const OwnerLocationFixture*>(context);
    if (!fixture || fixture->owner != &owner)
        return {};
    return {fixture->location, true};
}

bool EmptyObservation(const EditorLocalReferenceReturn& observation)
{
    return !observation.known() &&
        observation.result == EditorReferenceResultKind::Unknown &&
        !observation.result_type && !observation.origin && !observation.owner &&
        !observation.owner_location.known && observation.owner_location.location == 0;
}

} // namespace

bool EditorReferenceContractUnitTest()
{
    Scope block{};
    block.kind = ScopeKind::Block;
    Scope function{};
    function.kind = ScopeKind::Function;
    Type value_type{};
    Type lvalue_type{};
    lvalue_type.kind = TypeKind::LValueReference;
    Type rvalue_type{};
    rvalue_type.kind = TypeKind::RValueReference;

    VariableEntity local{};
    local.kind = EntityKind::Variable;
    local.owner = &block;
    local.type = &value_type;

    Conversion conversion{};
    conversion.form = ConversionForm::Reference;
    conversion.target = &lvalue_type;
    conversion.temporary = false;

    ExprFacts id_facts{};
    id_facts.entity = &local;
    syntax::Expr id{};
    id.kind = syntax::ExprKind::Id;
    id.facts = &id_facts;

    ExprFacts paren_facts{};
    paren_facts.conversion = &conversion;
    syntax::ParenExpr paren{};
    paren.kind = syntax::ExprKind::Paren;
    paren.inner = &id;
    paren.facts = &paren_facts;

    syntax::ValueStmt statement{};
    statement.kind = syntax::StmtKind::Return;
    statement.value = &paren;
    const OwnerLocationFixture location{&block, 42};
    auto observation = ObserveEditorLocalReferenceReturn(statement, LocateFixtureOwner, &location);
    if (!observation.known() || observation.origin != &local || observation.owner != &block ||
        observation.result != EditorReferenceResultKind::LValueReference ||
        observation.result_type != &lvalue_type || !observation.owner_location.known ||
        observation.owner_location.location != 42)
        return false;

    conversion.target = &rvalue_type;
    local.owner = &function;
    observation = ObserveEditorLocalReferenceReturn(statement, LocateFixtureOwner, &location);
    if (observation.origin != &local || observation.owner != &function ||
        observation.result != EditorReferenceResultKind::RValueReference ||
        observation.result_type != &rvalue_type || observation.owner_location.known)
        return false;

    // The same syntax must cease to establish a local origin when the graph
    // does not establish automatic local storage.
    local.is_static = true;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    local.is_static = false;
    local.is_extern = true;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    local.is_extern = false;
    local.is_thread_local = true;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    local.is_thread_local = false;
    local.member = true;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    local.member = false;
    local.structured_binding = true;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    local.structured_binding = false;
    local.init_capture = true;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    local.init_capture = false;

    local.type = &lvalue_type;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    local.type = &value_type;
    local.owner = nullptr;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    local.owner = &block;

    conversion.temporary = true;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    conversion.temporary = false;
    conversion.target = &value_type;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    conversion.target = nullptr;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    conversion.target = &lvalue_type;

    id_facts.entity = nullptr;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    id_facts.entity = &local;
    id.facts = nullptr;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    id.facts = &id_facts;
    paren_facts.conversion = nullptr;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    paren_facts.conversion = &conversion;
    statement.kind = syntax::StmtKind::Throw;
    if (!EmptyObservation(ObserveEditorLocalReferenceReturn(statement)))
        return false;
    statement.kind = syntax::StmtKind::Return;
    statement.value = nullptr;
    return EmptyObservation(ObserveEditorLocalReferenceReturn(statement));
}

} // namespace sema
