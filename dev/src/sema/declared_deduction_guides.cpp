#include "sema/analyzer.h"

namespace sema {

void Analyzer::deduction_guide_declaration(const syntax::DeductionGuideDecl& decl, Scope* scope)
{
	// Hosted C++11 headers have historically accepted guides as declarations
	// with no effect. Only C++17 performs class template argument deduction.
	if (!cxx17_)
		return;
	const LookupResult found = names_.unqualified(scope, decl.name, LookupFilter::Ordinary);
	ClassEntity* cls = found.found() && !found.ambiguous ? class_template_of(found.binding->entity) : nullptr;
	if (cls == nullptr || found.binding->kind != BindingKind::Type || cls->owner != declaration_scope(scope))
		error(decl.location, "a deduction guide must be declared in its class template's scope");
	if (cls->owner->kind == ScopeKind::Class)
	{
		const Access access = current_access_ == TokenKind::KW_PRIVATE ? Access::Private
			: current_access_ == TokenKind::KW_PROTECTED               ? Access::Protected
																	   : Access::Public;
		if (found.binding->access != access)
			error(decl.location, "a deduction guide must have its class template's access");
	}
	// [temp.deduct.guide]: the result is a simple-template-id naming this
	// same class template, not a pointer, alias or unrelated specialization.
	const syntax::TypeId& result = *decl.result;
	if (result.declarator != nullptr || result.specifiers.size != 1 ||
		result.specifiers[0].kind != syntax::DeclSpecKind::Name)
		error(decl.location, "a deduction guide requires a class template specialization result");
	const syntax::Name& name = *result.specifiers[0].name;
	if (name.components.size != 1 || name.last().identifier != decl.name || !name.last().has_arguments)
		error(decl.location, "a deduction guide result must name its class template");
	syntax::FunctionQualifier trailing = syntax::FunctionQualifier();
	trailing.kind = syntax::FunctionQualifierKind::TrailingReturn;
	trailing.trailing = decl.result;
	syntax::DeclaratorSuffix suffix = syntax::DeclaratorSuffix();
	suffix.kind = syntax::DeclaratorSuffixKind::Function;
	suffix.parameters = decl.parameters;
	suffix.qualifiers = syntax::Slice<syntax::FunctionQualifier>{ &trailing, 1 };
	const PendingPrototype saved = pending_prototype_;
	const Type* type = apply_suffix(suffix, auto_placeholder_, scope, decl.location, nullptr);
	pending_prototype_ = saved;
	if (class_template_of(ClassOf(type->element)) != cls)
		error(decl.location, "a deduction guide result must specialize its class template");
	FunctionEntity* guide = new_entity<FunctionEntity>(EntityKind::Function, decl.name, cls->owner, type);
	guide->signature = signature_of(type);
	guide->parameters = decl.parameters;
	guide->is_explicit = decl.is_explicit;
	guide->templated = template_list_ != nullptr && scope == template_scope_;
	if (decl.explicit_condition != nullptr && template_depth_ == 0)
		guide->is_explicit = explicit_value(*decl.explicit_condition, scope, true);
	else if (decl.explicit_condition != nullptr)
	{
		guide->is_explicit = false;
		explicit_index_.set(guide, static_cast<uint32_t>(explicits_.size()));
		explicits_.push_back(PendingExplicit{ decl.explicit_condition, scope });
	}
	if (guide->templated)
	{
		FunctionTemplateFacts* facts = function_template_facts(guide);
		facts->head = template_head(*template_list_, template_scope_, template_entities_);
		facts->head->shape = template_shape(facts->head->parameters, facts->head->count);
		facts->trailing_result = true;
		facts->deduction_guide = DeductionGuideKind::Declared;
	}
	record_default_arguments(guide, decl.parameters, scope);
	ClassDeductionSet& set = class_deduction_set(cls);
	// A templated guide's result is part of its signature, as a function
	// template's return type is (1.3.18): two with one parameter list and
	// template-head but different results are distinct guides. A
	// non-template guide is compared by its parameter list alone.
	const Type* key = guide->templated ? declared_type(type) : guide->signature;
	for (const FunctionEntity* previous : set.declared)
	{
		const Type* other = previous->templated ? declared_type(previous->type) : previous->signature;
		if (other == key && previous->templated == guide->templated &&
			(!guide->templated || HeadOf(previous)->shape == HeadOf(guide)->shape))
			error(decl.location, "equivalent deduction guides in one translation unit");
	}
	// Guides are kept with the class deduction facts, never entered into
	// the ordinary function/name table or emitted by lowering.
	set.declared.push_back(guide);
    // Observe only the actual declared one-type by-value guide for
    // the exact six-member class shape under investigation.
    const auto* cf=cls->templ;const auto* w=cf?cf->definition:nullptr;
    const auto* h=guide->templ?guide->templ->head:nullptr;
    const auto* ft=guide->type?guide->type->canonical:nullptr;
    if(w&&w->key==TokenKind::KW_CLASS&&w->members.size==6&&w->members[0]&&
       w->members[0]->kind==syntax::DeclKind::StaticAssert&&w->members[1]&&
       w->members[1]->kind==syntax::DeclKind::Simple&&w->members[2]&&
       w->members[2]->kind==syntax::DeclKind::Access&&w->members[3]&&
       w->members[3]->kind==syntax::DeclKind::SpecialMember&&w->members[4]&&w->members[5]&&
       w->members[4]->kind==syntax::DeclKind::Function&&w->members[5]->kind==syntax::DeclKind::Function&&
       !decl.is_explicit&&!decl.explicit_condition&&h&&h->count==1&&h->trailing_pack==1&&h->parameters&&
       h->parameters[0]&&h->parameters[0]->type&&ft&&ft->param_count==1&&!ft->variadic&&
       ft->params[0]->kind==TypeKind::TemplateParameter&&
       ft->params[0]->canonical==h->parameters[0]->type->canonical)
        graph_.unexpected_guide_observations.remember_written(cls,guide,&decl);

}

} // namespace sema
