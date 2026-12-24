#include "sema/editor_lifetime_facts.h"
#include "sema/semantic_graph.h"

namespace sema {
namespace {

class Collector : public EditorWalkVisitor
{
public:
	Collector(const EditorLifetimeSource& source,
		std::vector<EditorLifetimeObservation>& records)
		: source_(source), records_(records) {}

	void expression(const syntax::Expr& expr) override
	{
		EditorLifetimeObservation record = source_.observation(expr);
		if (record.kind == EditorLifetimeObservationKind::Unknown)
		{
			record.object = EditorLifetimeObjectId{};
			record.type.clear();
		}
		if (!record.point.known)
			record.point = EditorBytePoint{};
		records_.push_back(record);
	}

private:
	const EditorLifetimeSource& source_;
	std::vector<EditorLifetimeObservation>& records_;
};

} // namespace

const Entity* ClassifyEditorDanglingReturn(const syntax::ValueStmt& statement)
{
    const syntax::Expr* expression=statement.value;
    if(!expression || !expression->facts || !expression->facts->conversion)return nullptr;
    const auto& conversion=*expression->facts->conversion;
    if(conversion.form!=ConversionForm::Reference || conversion.temporary)return nullptr;
    const auto* target=conversion.target;
    if(!target || (target->kind!=TypeKind::LValueReference && target->kind!=TypeKind::RValueReference))return nullptr;
    while(expression && expression->kind==syntax::ExprKind::Paren)
        expression=static_cast<const syntax::ParenExpr*>(expression)->inner;
    if(!expression || expression->kind!=syntax::ExprKind::Id || !expression->facts)return nullptr;
    const auto* entity=expression->facts->entity;
    if(!entity || entity->kind!=EntityKind::Variable || !entity->owner || !entity->type)return nullptr;
    if(entity->type->kind==TypeKind::LValueReference || entity->type->kind==TypeKind::RValueReference)return nullptr;
    if(entity->owner->kind!=ScopeKind::Block && entity->owner->kind!=ScopeKind::Function)return nullptr;
    const auto& variable=*static_cast<const VariableEntity*>(entity);
    if(variable.is_static || variable.is_extern || variable.is_thread_local || variable.member ||
       variable.structured_binding || variable.init_capture)return nullptr;
    return entity;
}

std::vector<EditorLifetimeObservation> CollectEditorLifetimeObservations(
	const syntax::TranslationUnit& unit, const EditorLifetimeSource& source,
	EditorWalkOptions options)
{
	std::vector<EditorLifetimeObservation> records;
	Collector collector(source, records);
	WalkEditorFacts(unit, collector, options);
	return records;
}

} // namespace sema
