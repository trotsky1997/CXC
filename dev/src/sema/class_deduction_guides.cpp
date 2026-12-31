#include "sema/analyzer.h"

namespace sema {

TemplateHead* Analyzer::class_deduction_head(ClassEntity* owner, const TemplateHead* inner, TypeList& remap)
{
	const TemplateHead* outer = owner->templ->head;
	if (inner == nullptr)
		return const_cast<TemplateHead*>(outer);
	TemplateHead* head = static_cast<TemplateHead*>(arena_.allocate(sizeof(TemplateHead), alignof(TemplateHead)));
	*head = TemplateHead();
	head->count = outer->count + inner->count;
	head->ordinal = inner->ordinal;
	head->parameters = arena_.allocate_array<TemplateParameterEntity*>(head->count);
	head->defaults = arena_.allocate_array<const syntax::TypeId*>(head->count);
	head->default_values = arena_.allocate_array<const syntax::Expr*>(head->count);
	head->default_scopes = arena_.allocate_array<Scope*>(head->count);
	head->argument_defaults = inner->argument_defaults;
	const uint32_t depth = outer->count != 0 ? outer->parameters[0]->depth : 0;
	for (uint32_t i = 0; i < head->count; ++i)
	{
		const TemplateHead* source = i < outer->count ? outer : inner;
		const uint32_t position = i < outer->count ? i : i - outer->count;
		TemplateParameterEntity* parameter = source->parameters[position];
		if (i >= outer->count)
		{
			TemplateParameterEntity* renamed = new_entity<TemplateParameterEntity>(
				EntityKind::TemplateParameter, parameter->name, parameter->owner, nullptr);
			*renamed = *parameter;
			renamed->depth = static_cast<uint16_t>(depth);
			renamed->index = static_cast<uint16_t>(i);
			renamed->canonical = parameter->template_template
				? positional_template_parameter(depth, i, parameter->pack, parameter->template_head)
				: positional_parameter(depth, i, parameter->non_type, parameter->pack);
			renamed->type = types_.named(
				parameter->template_template ? TypeKind::TemplateTemplateParameter : TypeKind::TemplateParameter,
				renamed);
			parameter = renamed;
			const Type* argument = parameter->pack ? types_.expansion(parameter->type) : parameter->type;
			remap.push_back(parameter->pack ? types_.pack(&argument, 1) : argument);
		}
		head->parameters[i] = parameter;
		head->defaults[i] = source->defaults[position];
		head->default_values[i] = source->default_values[position];
		head->default_scopes[i] = source->default_scopes[position];
	}
	if (inner->count != 0)
	{
		const Substitution renamed = substitution_of(inner, remap.data());
		for (uint32_t i = outer->count; i < head->count; ++i)
		{
			TemplateParameterEntity* parameter = head->parameters[i];
			if (parameter->value_type != nullptr)
				parameter->value_type = substitute(parameter->value_type, renamed);
		}
	}
	head->trailing_pack = head->count != 0 && head->parameters[head->count - 1]->pack ? head->count - 1 : head->count;
	head->shape = template_shape(head->parameters, head->count);
	DeductionHeadOrigins* origins = static_cast<DeductionHeadOrigins*>(
		arena_.allocate(sizeof(DeductionHeadOrigins), alignof(DeductionHeadOrigins)));
	*origins = DeductionHeadOrigins{ owner, outer, inner };
	head->deduction_origins = origins;
	return head;
}

FunctionEntity* Analyzer::class_deduction_guide(ClassEntity* cls, const FunctionEntity* constructor, bool copy)
{
	const TemplateHead* outer = cls->templ->head;
	const TemplateHead* inner = constructor != nullptr && constructor->templated ? HeadOf(constructor) : nullptr;
	TypeList remap;
	TemplateHead* head = class_deduction_head(cls, inner, remap);
	TypeList parameters;
	bool variadic = false;
	if (copy)
		parameters.push_back(cls->type);
	else if (constructor != nullptr)
	{
		const Type* type = constructor->type->canonical;
		if (inner != nullptr && inner->count != 0)
			substitute_list(type->params, type->param_count, substitution_of(inner, remap.data()), parameters);
		else
			for (uint32_t i = 0; i < type->param_count; ++i)
				parameters.push_back(type->params[i]);
		variadic = type->variadic;
	}
	FunctionEntity* guide = new_entity<FunctionEntity>(EntityKind::Function, cls->name, cls->owner,
		types_.function(
			cls->type, parameters.data(), static_cast<uint32_t>(parameters.size()), variadic, 0, RefQualifier::None));
	guide->signature = guide->type;
	guide->templated = true;
	guide->is_explicit = constructor != nullptr && constructor->is_explicit;
	if (constructor != nullptr)
	{
		// Its implicit guide has the same explicit-specifier. Keep the
		// original condition and lexical scope until guide deduction
		// supplies both the class and the constructor template arguments.
		const uint32_t pending = explicit_index_.find(constructor);
		if (pending != PointerMap::kMissing)
		{
			const PendingExplicit condition = explicits_[pending];
			explicit_index_.set(guide, static_cast<uint32_t>(explicits_.size()));
			explicits_.push_back(condition);
		}
	}
	guide->default_arguments = constructor != nullptr ? constructor->default_arguments : nullptr;
	guide->parameters = constructor != nullptr ? constructor->parameters : nullptr;
	if (constructor != nullptr)
		class_deduction_defaults(guide, constructor);
	FunctionTemplateFacts* facts = function_template_facts(guide);
	facts->head = head;
	facts->class_deduction_parameters = outer->count;
	facts->deduction_guide = copy ? DeductionGuideKind::Copy
		: inner != nullptr        ? DeductionGuideKind::TemplateConstructor
								  : DeductionGuideKind::Constructor;
	return guide;
}

void Analyzer::class_deduction_defaults(FunctionEntity* guide, const FunctionEntity* constructor)
{
	// A class template's ordinary constructor keeps its defaults in the
	// parsed parameter clause until class instantiation. Its implicit guide
	// needs their presence for viability, without evaluating those defaults
	// or completing the class before deduction selects a specialization.
	if (guide->default_arguments != nullptr || constructor->parameters == nullptr)
		return;
	const syntax::Slice<syntax::ParameterDeclaration*>& parameters = constructor->parameters->parameters;
	if (parameters.size != guide->type->canonical->param_count)
		return;
	for (uint32_t i = 0; i < parameters.size; ++i)
	{
		const syntax::Initializer* initializer = parameters[i]->default_argument;
		if (initializer == nullptr || initializer->expression == nullptr)
			continue;
		if (guide->default_arguments == nullptr)
		{
			guide->default_arguments = arena_.allocate_array<const syntax::Expr*>(parameters.size);
			for (uint32_t j = 0; j < parameters.size; ++j)
				guide->default_arguments[j] = nullptr;
		}
		guide->default_arguments[i] = initializer->expression;
	}
}

Analyzer::ClassDeductionSet& Analyzer::class_deduction_set(ClassEntity* cls)
{
	uint32_t index = class_deduction_index_.find(cls);
	if (index == PointerMap::kMissing)
	{
		index = static_cast<uint32_t>(class_deduction_sets_.size());
		class_deduction_sets_.push_back(ClassDeductionSet());
		class_deduction_index_.set(cls, index);
	}
	return class_deduction_sets_[index];
}

void Analyzer::class_deduction_candidates(ClassEntity* cls, std::vector<FunctionEntity*>& out)
{
	ClassDeductionSet& set = class_deduction_set(cls);
	// A forward-declared primary has no member scope yet. Its declared
	// guides can still select a complete specialization. Keep the notional
	// default and copy candidates local until the primary is defined so
	// subsequent deductions see its actual constructors.
	std::vector<FunctionEntity*> provisional;
	std::vector<FunctionEntity*>& guides = cls->scope != nullptr ? set.implicit : provisional;
	if (guides.empty())
	{
		const NameEntry* entry = cls->scope != nullptr ? names_.find(cls->scope, constructor_key_) : nullptr;
		for (const FunctionList* node = entry != nullptr ? entry->functions : nullptr; node != nullptr;
			node = node->next)
			guides.push_back(
				class_deduction_guide(cls, static_cast<const FunctionEntity*>(node->binding->entity), false));
		if (guides.empty())
			guides.push_back(class_deduction_guide(cls, nullptr, false));
		guides.push_back(class_deduction_guide(cls, nullptr, true));
	}
	out = guides;
	out.insert(out.end(), set.declared.begin(), set.declared.end());
}

Analyzer::DeductionDefaultContext::DeductionDefaultContext(
	Analyzer& a, const DeductionHeadOrigins& origins, const Type* const* args, Scope* scope)
	: analyzer(a), previous(a.deduction_default_context_), pattern(origins.owner), arguments(args), frame(scope),
	  instance(nullptr)
{
	a.deduction_default_context_ = this;
}

Analyzer::DeductionDefaultContext::~DeductionDefaultContext()
{
	analyzer.deduction_default_context_ = previous;
}

LookupResult Analyzer::deduction_default_lookup(
	Scope* scope, const Identifier* name, LookupFilter filter, const LookupResult& found)
{
	for (DeductionDefaultContext* context = deduction_default_context_; context != nullptr; context = context->previous)
	{
		if (!found.found() || found.binding->declared_in != context->pattern->scope || !encloses(context->frame, scope))
			continue;
		// A direct use of a bound parameter needs no class completion. A
		// member helper does: select its entity in the canonical enclosing
		// specialization so its body and memo keys retain the outer arguments.
		if (context->instance == nullptr)
		{
			TypeList arguments;
			for (uint32_t i = 0; i < context->pattern->templ->head->count; ++i)
				arguments.push_back(context->arguments[i]);
			context->instance = class_specialization(context->pattern, arguments, 0, soft_substitution_ == 0);
		}
		ClassEntity* instance = context->instance;
		if (instance == nullptr || instance->templ->dependent || !complete_class(instance))
			return found;
		return names_.members(instance->scope, name, filter);
	}
	return found;
}

} // namespace sema
