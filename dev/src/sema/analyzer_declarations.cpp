#include "sema/analyzer.h"
#include "syntax/generic_parameters.h"
#include "sema/template_packs.h"

#include <algorithm>
#include <cstring>
#include <string>

#include "asm/registers.h"
#include "lex/identifier_table.h"
#include "preprocess/preprocessor.h"
#include "sema/string_literals.h"
#include "support/internal_error.h"
#include "syntax/ast_render.h"

namespace sema {

const char* LiteralOperatorSuffix(const FunctionEntity* function)
{
	return function->name->spelling + sizeof kLiteralOperatorPrefix - 1;
}

namespace {

// A name walk shared with the existing template dependency collectors:
// identify a directly named enclosing template parameter, rather than
// treating any dependence on the friend template's own parameters as
// outer dependence. The collector does not expand anything.
class OuterFriendParameterNames : public syntax::PackExpander
{
public:
	OuterFriendParameterNames(NameLookup& names, Arena& arena, Scope* lookup, const Scope* own,
		bool follow_types = true)
		: names_(names), arena_(arena), lookup_(lookup), own_(own), follow_types_(follow_types) {}

	int32_t pack_length(const Identifier* name) override
	{
		const LookupResult result = names_.unqualified(lookup_, name, LookupFilter::Ordinary);
		if (!result.found() || result.ambiguous)
			return -1;
		const Binding* binding = result.binding;
		if (binding->entity != nullptr && binding->entity->kind == EntityKind::TemplateParameter)
		{
			for (const Scope* outer = own_->parent; outer != nullptr; outer = outer->parent)
				if (outer->kind == ScopeKind::TemplateParameters && binding->declared_in == outer)
					found_ = true;
		}
		// An alias or a named function parameter may carry an enclosing
		// template parameter through its type without spelling it in
		// the constraint. Only proven parameter identity is counted,
		// not general dependence (which can be on the friend's own
		// parameters instead).
		else if (follow_types_ && (binding->kind == BindingKind::TypeAlias || binding->kind == BindingKind::Parameter) &&
			binding->type != nullptr)
			found_ = found_ || outer_parameter_type(binding->type);
		else if (follow_types_ && binding->kind == BindingKind::Variable && binding->entity != nullptr &&
			binding->entity->kind == EntityKind::Variable)
			found_ = found_ || outer_constexpr_member(binding);
		return -1;
	}
	const Identifier* element_name(const Identifier* name, uint32_t) override { return name; }
	void mismatch(uint32_t) override {}
	void observe_sizeof_pack(const Identifier* name) override { (void)pack_length(name); }
	bool found() const { return found_; }

private:
	bool outer_constexpr_member(const Binding* binding) const
	{
		// A constexpr static data member in an enclosing class can
		// derive its value from a template parameter without naming it
		// in the friend constraint. Examine its retained in-class
		// initializer for direct outer names, not a speculative
		// constant evaluation or a recursive chain of member values.
		const auto* variable = static_cast<const VariableEntity*>(binding->entity);
		if (!variable->is_constexpr || !variable->is_static || variable->owner == nullptr ||
			variable->owner->kind != ScopeKind::Class || variable->member_initializer == nullptr)
			return false;
		bool enclosing = false;
		for (const Scope* scope = own_->parent; scope != nullptr; scope = scope->parent)
			enclosing = enclosing || scope == variable->owner;
		if (!enclosing)
			return false;
		OuterFriendParameterNames observer(names_, arena_, variable->owner, own_, false);
		syntax::SyntaxCloner cloner(arena_, true, &observer);
		std::vector<const Identifier*> direct, nested;
		const auto* init = variable->member_initializer;
		const uint32_t saved = names_.limit();
		names_.set_limit(binding->ordinal);
		if (init->kind == syntax::InitializerKind::Assign || init->kind == syntax::InitializerKind::Braced)
			cloner.collect_packs(init->expression, direct, &nested);
		else if (init->kind == syntax::InitializerKind::Parenthesized)
			for (const syntax::Expr* expr : init->arguments)
				cloner.collect_packs(expr, direct, &nested);
		names_.set_limit(saved);
		return observer.found();
	}

	bool outer_placeholder_expression(const TemplateParameterEntity* parameter) const
	{
		// An unresolved decltype or value placeholder retains the
		// defining expression and its lookup scope. Check direct outer
		// names there, not the scope of the later alias use. A pending
		// substitution may already have changed those dependencies;
		// do not infer a dependency from that placeholder's old scope.
		if (parameter->expression == nullptr || parameter->expression_scope == nullptr ||
			parameter->pending != nullptr || parameter->fixed)
			return false;
		OuterFriendParameterNames observer(names_, arena_, parameter->expression_scope, own_, false);
		syntax::SyntaxCloner cloner(arena_, true, &observer);
		std::vector<const Identifier*> direct, nested;
		const uint32_t saved = names_.limit();
		names_.set_limit(parameter->ordinal);
		cloner.collect_packs(parameter->expression, direct, &nested);
		names_.set_limit(saved);
		return observer.found();
	}

	bool outer_parameter_type(const Type* type) const
	{
		// A named type can also retain a dependent class-template-id,
		// including type argument packs and nested specializations.
		// Follow its actual argument graph, not its definition or any
		// arbitrary dependence flag. Dependent member qualifiers
		// retain a type link; unresolved expression placeholders
		// retain a definition-scope name walk. Do not recursively
		// infer indirect value dependencies from that name walk.
		SmallList<const Type*, 16> pending;
		PointerMap visited;
		pending.push_back(type);
		while (!pending.empty())
		{
			type = pending.back();
			pending.pop_back();
			if (type == nullptr)
				continue;
			type = type->unqualified;
			if (visited.find(type) != PointerMap::kMissing)
				continue;
			visited.set(type, 1);
			switch (type->kind)
			{
			case TypeKind::Pointer:
			case TypeKind::LValueReference:
			case TypeKind::RValueReference:
			case TypeKind::Array:
			case TypeKind::Expansion:
			case TypeKind::BoundPack:
				pending.push_back(type->element);
				break;
			case TypeKind::Pack:
				for (uint32_t i = 0; i < type->param_count; ++i)
					pending.push_back(type->params[i]);
				break;
			case TypeKind::Class:
			{
				const auto* cls = static_cast<const ClassEntity*>(type->entity);
				const ClassTemplateFacts* facts = cls != nullptr ? cls->templ : nullptr;
				if (facts != nullptr && !facts->alias_stand_in && facts->arguments != nullptr)
					for (uint32_t i = 0; i < facts->argument_count; ++i)
						pending.push_back(facts->arguments[i]);
				break;
			}
			case TypeKind::TemplateParameter:
			case TypeKind::TemplateTemplateParameter:
			{
				const auto* parameter = static_cast<const TemplateParameterEntity*>(type->entity);
				if (parameter == nullptr)
					break;
				// A dependent member type (typename T::member) carries
				// its qualifier as a type placeholder. Follow that
				// existing qualifier identity, including nested member
				// qualifiers, without attempting member lookup or
				// substituting a decltype/expression placeholder.
				if (parameter->qualifier != nullptr)
				{
					pending.push_back(parameter->qualifier);
					break;
				}
				if (IsPlaceholder(parameter))
				{
					if (outer_placeholder_expression(parameter))
						return true;
					break;
				}
				for (const Scope* outer = own_->parent; outer != nullptr; outer = outer->parent)
				{
					if (outer->kind != ScopeKind::TemplateParameters)
						continue;
					for (const Binding* binding = outer->bindings; binding != nullptr; binding = binding->next)
					{
						if (binding->entity == nullptr || binding->entity->kind != EntityKind::TemplateParameter)
							continue;
						const auto* candidate = static_cast<const TemplateParameterEntity*>(binding->entity);
						if (candidate == parameter ||
							(parameter->canonical != nullptr && candidate->canonical == parameter->canonical))
							return true;
					}
				}
				break;
			}
			default:
				break;
			}
		}
		return false;
	}

	NameLookup& names_;
	Arena& arena_;
	Scope* lookup_;
	const Scope* own_;
	bool follow_types_;
	bool found_ = false;
};

// A local class, including a class nested in it, inhabits this block.
// Namespace-scope classes have no such enclosing block.
Scope* LocalFriendBlock(Scope* scope)
{
	for (; scope != nullptr && scope->kind != ScopeKind::Namespace; scope = scope->parent)
	{
		if (scope->kind == ScopeKind::Block)
			return scope;
	}
	return nullptr;
}

// Declarations of one variable agree on its type, except that an array's
// major bound may be omitted in some (3.5p10, 3.9p3).
bool CompatibleVariableTypes(const Type* a, const Type* b)
{
	if (a->canonical == b->canonical)
		return true;
	return a->kind == TypeKind::Array && b->kind == TypeKind::Array && a->element->canonical == b->element->canonical &&
		(!a->has_array_bound() || !b->has_array_bound());
}

bool IncompleteCEnum(const Type* type)
{
	return type->kind == TypeKind::Enum && static_cast<const EnumEntity*>(type->entity)->underlying == nullptr;
}

bool IncompleteCTentativeType(const Type* type)
{
	if (type->kind == TypeKind::Array && !type->has_array_bound())
		return true;
	if (const ClassEntity* record = ClassOf(type))
		return !record->complete;
	return IncompleteCEnum(type);
}

const syntax::Name* DeclaratorId(const syntax::Declarator* declarator)
{
	for (; declarator != nullptr; declarator = declarator->nested)
	{
		if (declarator->name != nullptr)
			return declarator->name;
	}
	return nullptr;
}

// The first alignment-specifier (7.6.2) of an attribute list, GNU aligned
// apart.
const syntax::Attribute* AlignmentSpecifier(const syntax::Attribute* list)
{
	for (; list != nullptr; list = list->next)
	{
		if (list->kind == syntax::AttributeKind::Alignas && !list->gnu)
			return list;
	}
	return nullptr;
}

// Whether an attribute list, or a declarator's (its parts'), holds the
// standard `[[noreturn]]` (GNU noreturn apart).
bool StandardNoReturn(const syntax::Attribute* list)
{
	for (; list != nullptr; list = list->next)
	{
		if (list->kind == syntax::AttributeKind::NoReturn && list->standard)
			return true;
	}
	return false;
}

bool StandardNoReturn(const syntax::Declarator* declarator)
{
	for (; declarator != nullptr; declarator = declarator->nested)
	{
		if (StandardNoReturn(declarator->attributes))
			return true;
	}
	return false;
}

const syntax::Attribute* DeclarationAttribute(
	const syntax::Attribute* leading, const syntax::Declarator* declarator, syntax::AttributeKind kind)
{
	for (const syntax::Attribute* attribute = leading; attribute != nullptr; attribute = attribute->next)
		if (attribute->kind == kind)
			return attribute;
	for (const syntax::Declarator* part = declarator; part != nullptr; part = part->nested)
		for (const syntax::Attribute* attribute = part->attributes; attribute != nullptr; attribute = attribute->next)
			if (attribute->kind == kind)
				return attribute;
	return nullptr;
}

bool HasDefaultArgument(const syntax::ParameterClause* clause)
{
	for (uint32_t i = 0; clause != nullptr && i < clause->parameters.size; ++i)
	{
		if (clause->parameters[i]->default_argument != nullptr)
			return true;
	}
	return false;
}

bool IsClassObjectType(const Type* type)
{
	if (type->is_reference())
		type = type->element;
	while (type->kind == TypeKind::Array)
		type = type->element;
	return type->unqualified->kind == TypeKind::Class;
}

} // namespace

// ------------------------------------------------------------------ names

DeclaredName Analyzer::declared_name(const syntax::Name& name, Scope* target)
{
	const syntax::NameComponent& last = name.last();
	DeclaredName result = DeclaredName{ nullptr, nullptr, last.kind };
	if (last.has_arguments)
	{
		if (last.kind != syntax::NameComponentKind::Destructor || target->kind != ScopeKind::Class)
			error(name.location, "template-ids are not supported here");
		if (last.identifier != target->entity->name)
			error(last.location, "destructor must use the enclosing class name");
		const LookupResult found = names_.qualified(target, last.identifier, LookupFilter::Elaborated);
		const Binding* named = found.found() ? template_id_binding(found.binding, last, target) : nullptr;
		if (named == nullptr || binding_type(named, last.location)->unqualified != target->entity->type->unqualified)
			error(last.location, "destructor template-id does not name the enclosing class");
	}
	switch (last.kind)
	{
	case syntax::NameComponentKind::Identifier:
		result.key = last.identifier;
		// A constructor is declared with its class's name (12.1p1).
		if (target->kind == ScopeKind::Class && target->entity->name == last.identifier)
		{
			result.key = constructor_key_;
			result.label = last.identifier->spelling;
		}
		return result;
	case syntax::NameComponentKind::Decltype:
		error(name.location, "a decltype-specifier does not name a declaration");
	default:
		break;
	}
	syntax::Name unqualified = syntax::Name();
	unqualified.components = syntax::Slice<syntax::NameComponent>{ const_cast<syntax::NameComponent*>(&last), 1 };
	unqualified.location = last.location;
	std::string label = syntax::RenderName(unqualified);
	// The course dump spells a conversion function's name as its tokens
	// run together (`operatorconstBase&`).
	if (last.kind == syntax::NameComponentKind::Conversion)
		label.erase(std::remove(label.begin(), label.end(), ' '), label.end());
	result.label = copy_label(label.data(), label.size());
	switch (last.kind)
	{
	case syntax::NameComponentKind::Destructor:
		result.key = destructor_key_;
		break;
	case syntax::NameComponentKind::Conversion:
		result.key = conversion_key_;
		break;
	case syntax::NameComponentKind::Operator:
	{
		// Keyed by the operator itself, not by how it was spelled
		// (`operator and` is `operator&&`).
		std::string key = std::string("operator") + TokenKindSpelling(last.op) + (last.array_form ? "[]" : "");
		result.key = special_key(key.c_str());
		break;
	}
	default:
		// A literal operator: `operator""` and its ud-suffix identifier.
		result.key = special_key((std::string(kLiteralOperatorPrefix) + last.identifier->spelling).c_str());
		break;
	}
	return result;
}

Scope* Analyzer::declarator_target(const syntax::Name& name, Scope* qualifier, Scope* scope, uint32_t location)
{
	(void)name;
	// A qualified declarator-id declares a member of the named class or
	// namespace, from a namespace scope enclosing it (7.3.1.2p2, 9.3p2).
	Scope* where = declaration_scope(scope);
	if (where->kind != ScopeKind::Namespace)
		error(location, "qualified name in a declaration outside namespace scope");
	if (!encloses(where, qualifier))
		error(location, "qualified definition in a scope that does not enclose the member");
	return qualifier;
}

void Analyzer::check_parameter_redeclaration(const Identifier* name, Scope* scope, uint32_t location)
{
	// A name declared in the outermost block of a function body, a handler
	// or a controlled statement cannot redeclare a parameter, exception
	// declaration or condition variable of the enclosing construct (3.3.3p2,
	// 3.3.3p4), nor one a selection statement's init-statement declares,
	// there or in its condition (C++17 [stmt.if]p3, [basic.scope.block]p3:
	// the condition's block is guarded then, its parent the init-
	// statement's).
	if (scope->kind != ScopeKind::Block || !scope->guarded)
		return;
	const NameEntry* entry = names_.find(scope->parent, name);
	const Scope* construct = scope->parent;
	if ((entry == nullptr || entry->value == nullptr) && construct->kind == ScopeKind::Block && construct->guarded &&
		construct->parent->selection_init)
		entry = names_.find(construct->parent, name);
	if (entry != nullptr && entry->value != nullptr)
		error(location, "redeclaration of a name of the enclosing construct");
}

void Analyzer::check_type_name_conflict(Scope* target, const Identifier* name, const Entity* entity, uint32_t location)
{
	if (c_source_)
		return;
	// A class or enumeration name may share its scope with one variable,
	// function or enumerator (which hides it, 3.3.10p2) but not with a
	// typedef-name for another type, a namespace or a template parameter.
	const NameEntry* entry = names_.find(target, name);
	if (entry == nullptr || entry->type == nullptr || entry->type->invisible)
		return;
	// A new class or enumeration (`entity` null) meets no typedef-name for
	// itself (3.3.1p4, 7.1.3p6: `typedef int S; struct S;` is ill-formed).
	const Binding* type = entry->type;
	if (type->entity == entity)
		return;
	if (type->kind == BindingKind::TypeAlias && entity != nullptr && type->type->unqualified == entity->type)
		return;
	error(location, "type name conflicts with an earlier declaration");
}

// ------------------------------------------------------ simple declarations

struct Analyzer::AlignmentRequest
{
	uint64_t bytes;
	const syntax::Attribute* specifier;
	uint32_t standard;
};

void Analyzer::simple_declaration(const syntax::SimpleDecl& decl, Scope* scope)
{
	Specifiers specifiers;
	const bool lone = decl.declarators.empty();
	Scope* saved_class = declaration_class_;
	Scope* saved_deferral = access_deferral_;
	if (!lone && scope->kind == ScopeKind::Namespace)
		declaration_class_ = member_declaration_class(decl.declarators[0].declarator, scope);
	const size_t pending = lone ? pending_access_.size() : begin_declaration_access(scope);
	const bool saved_owner_specifiers = owner_specifiers_;
	Scope* saved_home = placeholder_home_;
	owner_specifiers_ = template_owner_ != nullptr && scope == template_scope_;
	placeholder_home_ = nullptr;
	if (!lone && scope == template_scope_)
		qualifying_template(decl, scope, &placeholder_home_);
	const syntax::Attribute* saved_lone = lone_class_attributes_;
	lone_class_attributes_ = lone ? decl.attributes : nullptr;
	if (c_source_)
		c_declaration_specifiers(decl, scope, specifiers);
	else
		this->specifiers(decl.specifiers, scope, specifiers, lone, cxx17_ && !lone);
	lone_class_attributes_ = saved_lone;
	owner_specifiers_ = saved_owner_specifiers;
	placeholder_home_ = saved_home;
	declaration_class_ = saved_class;
	// A deferred reserved builtin call in a decltype-specifier (see
	// deferrable_statement).
	if (deferred_reserved_call())
	{
		access_deferral_ = saved_deferral;
		return;
	}
	const size_t shared = pending_access_.size();
	if (lone)
	{
		// 7.1.1p1: storage requires a declarator.
		const bool storage = specifiers.is_static || specifiers.is_extern || specifiers.is_thread_local ||
			specifiers.is_mutable || specifiers.is_register;
		if (storage)
		{
			// 9.5p6: anonymous unions retain the namespace/block exception,
			// but have no storage-class-specifier in a class scope.
			const ClassEntity* cls = specifiers.declared != nullptr && specifiers.declared->kind == EntityKind::Class
				? static_cast<const ClassEntity*>(specifiers.declared)
				: nullptr;
			if (cls == nullptr || !cls->anonymous || cls->key != TokenKind::KW_UNION ||
				declaration_scope(scope)->kind == ScopeKind::Class)
				error(decl.location, "storage-class-specifier in a declaration without a declarator");
		}
		if (specifiers.declared == nullptr && specifiers.is_friend && specifiers.type != nullptr)
		{
			// 11.3p3: `friend simple-type-specifier ;` and `friend
			// typename-specifier ;` befriend the class type they designate and
			// are ignored for any other type. One that depends on a template
			// parameter waits for the instantiations, which analyze it again.
			if (declaration_scope(scope)->kind != ScopeKind::Class)
				error(decl.location, "friend declaration outside a class");
			if (specifiers.type == auto_placeholder_)
				error(decl.location, "auto in a friend declaration");
			// 14p1, 14.5.4: this merely names a friend type. A friend
			// template must declare a class or function, not a type alias.
			if (template_scope_ != nullptr && scope == template_scope_)
				error(decl.location, "a friend type template requires an elaborated type specifier");
			check_type_packs(specifiers.type, decl.location);
			const Type* type = specifiers.type->unqualified;
			if (type->kind == TypeKind::Class && (template_depth_ == 0 || !dependent_type(type)))
				befriend_class(static_cast<ClassEntity*>(type->entity), scope);
			return;
		}
		// No declarator: the declaration must declare a class or
		// enumeration, or be an anonymous union (7p3, 9.5p5), without a
		// function-specifier (7.1.2p1).
		const ClassEntity* record = c_ms_anonymous_structs_ && scope->kind == ScopeKind::Class &&
				specifiers.type != nullptr
			? ClassOf(specifiers.type)
			: nullptr;
		const bool named_anonymous = record != nullptr && !(specifiers.defines && record->anonymous);
		if (specifiers.declared == nullptr && !named_anonymous)
			error(decl.location, "declaration does not declare anything");
		if (specifiers.is_virtual)
			error(decl.location, "virtual in a declaration that declares no function");
		// 7.1.5p1: constexpr only on a variable's definition or a function's
		// or static data member's declaration (`constexpr struct S {...};`
		// declares a type).
		if (specifiers.is_constexpr)
			error(decl.location, "constexpr in a declaration that declares no variable or function");
		const syntax::Attribute* alignment_specifier = c_source_ ? AlignmentSpecifier(decl.attributes) : nullptr;
		uint64_t alignment = 0;
		if (alignment_specifier != nullptr)
		{
			bool packed = false, no_inline = false;
			alignment = attribute_alignment(decl.attributes, scope, packed, no_inline);
		}
		if (named_anonymous)
			c_named_anonymous_member(specifiers.type, scope, decl.location, alignment, alignment_specifier);
		else if (specifiers.declared->kind == EntityKind::Class && specifiers.defines &&
			static_cast<ClassEntity*>(specifiers.declared)->anonymous)
			anonymous_union(static_cast<ClassEntity*>(specifiers.declared), specifiers, scope, decl.location, alignment,
				alignment_specifier);
		else if (specifiers.declared->kind == EntityKind::Enum && specifiers.defines &&
			static_cast<EnumEntity*>(specifiers.declared)->name == nullptr)
			name_unnamed_type(specifiers, nullptr, scope);
		return;
	}
	if (specifiers.type == nullptr)
		error(decl.location, "declaration without a type");
	if (decl.decomposition)
	{
		// C++17's structured binding declaration (analyzer_bindings.cpp).
		const Type* saved_auto = auto_deduced_;
		auto_deduced_ = nullptr;
		structured_binding_declaration(decl, specifiers, scope);
		auto_deduced_ = saved_auto;
		settle_declaration_access(pending, pending, nullptr);
		access_deferral_ = saved_deferral;
		return;
	}
	if (specifiers.declared != nullptr && specifiers.defines && specifiers.declared->name == nullptr)
	{
		const syntax::Name* id = DeclaratorId(decl.declarators[0].declarator);
		const bool simple = id != nullptr && !id->qualified() &&
			id->last().kind == syntax::NameComponentKind::Identifier;
		name_unnamed_type(specifiers, simple ? id->last().identifier : nullptr, scope);
		// Semantics mode: a class a simple-declaration's declarators name
		// gets its stable identity (an alias-declaration's keeps its label).
		if (specifiers.declared->kind == EntityKind::Class)
			name_local_type(static_cast<ClassEntity*>(specifiers.declared));
	}
	bool packed = false, no_inline = false;
	uint32_t c_standard_alignment = 0;
	const uint64_t alignment = decl.attributes != nullptr && template_depth_ == 0
		? attribute_alignment(
			  decl.attributes, scope, packed, no_inline, false, c_source_ ? &c_standard_alignment : nullptr)
		: 0;
	const syntax::Attribute* declaration_alignment = AlignmentSpecifier(decl.attributes);
	if (c_source_ && specifiers.is_register && declaration_alignment != nullptr)
		error(declaration_alignment->location, "an alignment specifier on a register object");
	// The declaration's own declarators deduce one auto (7.1.6.4p7); an
	// initializer's nested declarations (a lambda's body) their own.
	const Type* saved_auto = auto_deduced_;
	auto_deduced_ = nullptr;
	const auto* bit_fields = decl.kind == syntax::DeclKind::BitField ? &static_cast<const syntax::BitFieldDecl&>(decl)
																	 : nullptr;
	uint32_t next_width = 0;
	for (uint32_t i = 0; i < decl.declarators.size; ++i)
	{
		const syntax::InitDeclarator& init = decl.declarators[i];
		const syntax::Expr* width = bit_fields == nullptr ? nullptr : bit_fields->take_width(i, next_width);
		// 7p1, 8.3p1: the attributes before the declaration and those after
		// its declarator-id appertain to the declared entity (as GNU ones
		// after an array suffix do for GCC).
		uint64_t entity_alignment = alignment;
		bool entity_no_inline = no_inline;
		bool entity_packed = packed;
		bool has_attributes = decl.attributes != nullptr;
		const syntax::Attribute* specifier = declaration_alignment;
		for (const syntax::Declarator* part = init.declarator; part != nullptr; part = part->nested)
		{
			has_attributes = has_attributes || part->attributes != nullptr;
			if (part->attributes != nullptr && template_depth_ == 0)
				entity_alignment = std::max(
					entity_alignment, attribute_alignment(part->attributes, scope, entity_packed, entity_no_inline));
			if (specifier == nullptr)
				specifier = AlignmentSpecifier(part->attributes);
		}
		const size_t retained = i + 1 == decl.declarators.size ? pending : shared;
		if (width != nullptr)
		{
			if (specifier != nullptr)
				error(specifier->location, "an alignment-specifier on a bit-field");
			bit_field_member(specifiers, init, *width, scope, decl.location, entity_alignment, entity_packed);
			// A deferred reserved builtin call (see deferrable_statement).
			if (deferred_reserved_call())
				break;
			settle_declaration_access(pending, retained, init.declared);
			continue;
		}
		const AlignmentRequest request{ entity_alignment, specifier, c_standard_alignment };
		declare_declarator(specifiers, init, scope, decl.location,
			c_source_ && entity_alignment != 0 ? &request : nullptr, decl.attributes);
		// A deferred reserved builtin call (see deferrable_statement): the
		// declaration is analyzed again, names only.
		if (deferred_reserved_call())
			break;
		settle_declaration_access(pending, retained, init.declared);
		// 7.6.2p1: an alignment-specifier applies to a variable or data
		// member, not a typedef or function.
		Entity* entity = init.declared != nullptr ? init.declared->entity : nullptr;
		const bool variable = !specifiers.is_typedef && (entity == nullptr || entity->kind == EntityKind::Variable);
		if (specifier != nullptr && !variable)
			error(specifier->location, "an alignment-specifier on a typedef or function declaration");
		if ((!c_source_ || specifiers.is_typedef) &&
			(specifiers.alias_alignment != 0 || (specifiers.is_typedef && entity_alignment != 0)) &&
			init.declared != nullptr && template_depth_ == 0)
			record_alias_alignment(specifiers, init.declared, specifiers.is_typedef ? entity_alignment : 0);
		if (entity != nullptr && entity->kind == EntityKind::Variable)
		{
			if (c_source_ && semantic())
				if (const syntax::Attribute* cleanup = DeclarationAttribute(
						decl.attributes, init.declarator, syntax::AttributeKind::Cleanup))
					c_scope_cleanup(static_cast<VariableEntity*>(entity), *cleanup, scope);
			if (!c_source_)
				request_alignment(static_cast<VariableEntity*>(entity), entity_alignment, specifier);
			if (has_attributes && scope->kind == ScopeKind::Block)
				static_cast<VariableEntity*>(entity)->uninitialized =
					DeclarationAttribute(decl.attributes, init.declarator, syntax::AttributeKind::Uninitialized) !=
					nullptr;
			overlapping_attribute(static_cast<VariableEntity*>(entity), decl.attributes, init.declarator);
			// GNU packed on a non-static data member: the member alone is
			// packed (alignment 1 unless it requests one), as a packed
			// class's members are.
			if (entity_packed && static_cast<VariableEntity*>(entity)->data_member != nullptr)
				const_cast<DataMember*>(static_cast<VariableEntity*>(entity)->data_member)->packed = true;
		}
		// GNU noinline depends on nothing a template parameter supplies: a
		// member template keeps it for its specializations.
		if (template_depth_ != 0)
		{
			for (const syntax::Attribute* a = decl.attributes; a != nullptr; a = a->next)
				entity_no_inline = entity_no_inline || a->kind == syntax::AttributeKind::NoInline;
			for (const syntax::Declarator* part = init.declarator; part != nullptr; part = part->nested)
				for (const syntax::Attribute* a = part->attributes; a != nullptr; a = a->next)
					entity_no_inline = entity_no_inline || a->kind == syntax::AttributeKind::NoInline;
		}
		if (entity != nullptr && entity->kind == EntityKind::Function && entity_no_inline)
			static_cast<FunctionEntity*>(entity)->no_inline = true;
		// 7.6.3p1, 7.6.1p5: the standard noreturn appertains to a
		// function's declarator-id only (GNU's is ignored elsewhere).
		if ((specifiers.is_typedef || (entity != nullptr && entity->kind == EntityKind::Variable)) &&
			(StandardNoReturn(decl.attributes) || StandardNoReturn(init.declarator)))
			error(decl.location, "noreturn attribute requires a function");
		if (specifiers.is_typedef && init.declared != nullptr &&
			(has_may_alias(decl.attributes) || has_may_alias(init.declarator)))
			note_may_alias(init.declared->type);
		if (entity != nullptr && entity->kind == EntityKind::Function)
			effect_attributes(static_cast<FunctionEntity*>(entity), decl.attributes, init.declarator);
		if (entity != nullptr)
			symbol_attributes(entity, decl.attributes, init.declarator, decl.pragma_visibility);
	}
	auto_deduced_ = saved_auto;
	access_deferral_ = saved_deferral;
}

void Analyzer::c_scope_cleanup(VariableEntity* variable, const syntax::Attribute& attribute, Scope* scope)
{
	if (variable->is_static || variable->is_extern || variable->is_thread_local ||
		variable->owner->kind != ScopeKind::Block)
		return;
	if (variable->c_register_storage)
		error(attribute.location, "a GNU cleanup attribute cannot take the address of a register variable");
	const syntax::Expr& name = *attribute.expression;
	if (name.kind != syntax::ExprKind::Id || typed(name, scope) == nullptr)
		error(attribute.location, "a GNU cleanup attribute requires a function name");
	resolve_lone_function(name);
	const Entity* entity = facts_of(name)->entity;
	if (entity == nullptr || entity->kind != EntityKind::Function)
		error(attribute.location, "a GNU cleanup attribute requires a function name");
	auto* function = static_cast<FunctionEntity*>(const_cast<Entity*>(entity));
	const Type* signature = function->type->canonical;
	const Operand address{ types_.pointer(variable->type), ValueCategory::PRValue, 0 };
	Conversion conversion{};
	if (signature->param_count != 1 || signature->params[0]->kind != TypeKind::Pointer ||
		!conversions_.implicit(address, signature->params[0], false, conversion))
		error(attribute.location, "a GNU cleanup function must accept a pointer to the variable");
	variable->c_scope_cleanup = true;
	graph_.set_scope_cleanup(variable, function);
	odr_use(function, true);
}

namespace {

// A section name of the token-safe Linux subset (pa27 README 9, pa8's
// section metadata): one or more plain "..." pieces, together nonempty,
// of ASCII letters, digits, `_` and `.` (no prefix, escape or other
// character). Returns false otherwise.
bool TokenSafeSection(const TokenSpelling& spelling, std::string& name)
{
	bool inside = false;
	for (uint32_t i = 0; i < spelling.length; ++i)
	{
		const char c = spelling.text[i];
		if (c == '"')
			inside = !inside;
		else if (inside &&
			((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.'))
			name.push_back(c);
		else if (inside || (c != ' ' && c != '\t' && c != '\n'))
			return false;
	}
	return !name.empty();
}

const Entity* CSymbolAttributeTarget(const Entity* entity, bool c_source)
{
	// A block-scope C function declaration has its own visible type but
	// contributes linkage attributes to the function it denotes.
	if (c_source && entity->kind == EntityKind::Function)
		if (const FunctionEntity* target = static_cast<const FunctionEntity*>(entity)->denotes)
			return target;
	return entity;
}

} // namespace

void Analyzer::symbol_attributes(
	Entity* entity, const syntax::Attribute* leading, const syntax::Declarator* declarator, VisibilityPragma visibility)
{
	if (target_model::is_wasm(graph_.types.target()))
		wasm_binding_attributes(entity, leading, declarator);
	// GNU weak and section (or their [[gnu::...]] forms), before the
	// declaration, after its declarator-id or (GNU ones) after a function
	// declarator's parameter clause. weak: a function or variable with
	// external linkage (GCC: a weak declaration must be public). A section
	// places a static-duration object or an ELF function, using one safe
	// name across its declarations (PA27).
	const auto apply = [&](const syntax::Attribute* list) {
		for (const syntax::Attribute* attribute = list; attribute != nullptr; attribute = attribute->next)
		{
			if (attribute->kind == syntax::AttributeKind::Used && c_source_ && entity->kind == EntityKind::Variable &&
				(entity->owner->kind == ScopeKind::Namespace ||
					static_cast<const VariableEntity*>(entity)->is_static) &&
				!(attribute->standard && attribute->on_type))
			{
				graph_.own_symbol_attributes(entity).used = true;
				continue;
			}
			if (attribute->kind == syntax::AttributeKind::ObjectAlias)
			{
				object_alias_attribute(entity, *attribute);
				continue;
			}
			if (attribute->kind == syntax::AttributeKind::Startup || attribute->kind == syntax::AttributeKind::Shutdown)
			{
				startup_attribute(entity, *attribute);
				continue;
			}
			if (attribute->kind == syntax::AttributeKind::Visibility)
			{
				if (!attribute->on_class && !(attribute->standard && attribute->on_type) &&
					(entity->kind == EntityKind::Function || entity->kind == EntityKind::Variable))
					record_visibility(CSymbolAttributeTarget(entity, c_source_), *attribute);
				continue;
			}
			if ((attribute->kind != syntax::AttributeKind::Weak && attribute->kind != syntax::AttributeKind::Section) ||
				(attribute->standard && attribute->on_type))
				continue;
			const bool variable = entity->kind == EntityKind::Variable;
			if (!variable && entity->kind != EntityKind::Function)
			{
				if (attribute->kind == syntax::AttributeKind::Section)
					error(attribute->location, "a section attribute on a declaration of no object");
				continue;
			}
			if (!variable && attribute->kind == syntax::AttributeKind::Section &&
				target_model::describe(types_.target()).object_format != target_model::ObjectFormat::Elf)
				continue;
			const VariableEntity* object = variable ? static_cast<const VariableEntity*>(entity) : nullptr;
			const bool internal = variable ? object->internal_linkage
										   : static_cast<const FunctionEntity*>(entity)->internal_linkage;
			const ScopeKind home = entity->owner->kind;
			const bool static_storage = !variable || home == ScopeKind::Namespace || object->is_static ||
				object->is_extern || object->is_thread_local;
			if (attribute->kind == syntax::AttributeKind::Weak)
			{
				if (internal || !static_storage ||
					(variable && home != ScopeKind::Namespace && home != ScopeKind::Class))
					error(attribute->location, "a weak declaration of an entity without external linkage");
				graph_.own_symbol_attributes(CSymbolAttributeTarget(entity, c_source_)).weak = true;
				continue;
			}
			if (!static_storage)
				error(attribute->location, "a section attribute on a variable without static storage duration");
			if (variable && object->is_thread_local)
				error(attribute->location, "a section attribute on a thread-local variable is not supported");
			std::string name;
			if (!TokenSafeSection(static_cast<const syntax::LiteralExpr*>(attribute->expression)->spelling, name))
				error(attribute->location, "a section name outside ASCII letters, digits, `_` and `.`");
			SemanticGraph::SymbolAttributes& own = graph_.own_symbol_attributes(entity);
			if (own.section != nullptr && name != own.section)
				error(attribute->location, "a section attribute conflicting with an earlier declaration's");
			if (own.section == nullptr)
				own.section = copy_label(name.data(), name.size());
		}
	};
	apply(leading);
	for (const syntax::Declarator* part = declarator; part != nullptr; part = part->nested)
		apply(part->attributes);
	if (visibility.specified && entity->owner->kind == ScopeKind::Namespace &&
		(entity->kind == EntityKind::Variable || entity->kind == EntityKind::Function))
		graph_.default_symbol_visibility(entity, visibility.value);
	// GNU abi_tag: on a function or a variable (not a data member or
	// typedef, as GCC and Clang reject; a block-scope object's are moot).
	std::vector<std::string> tags;
	collect_abi_tags(leading, false, tags);
	for (const syntax::Declarator* part = declarator; part != nullptr; part = part->nested)
		collect_abi_tags(part->attributes, false, tags);
	if (tags.empty())
		return;
	const bool data_member = entity->kind == EntityKind::Variable && static_cast<const VariableEntity*>(entity)->member;
	if ((entity->kind != EntityKind::Function && entity->kind != EntityKind::Variable) || data_member)
		error(declarator != nullptr ? declarator->location : 0,
			"an ABI tag on a declaration of no function, variable or class");
	declare_abi_tags(entity, tags, redeclared_, declarator != nullptr ? declarator->location : 0);
}

namespace {

// An abi_tag argument (pa28): plain or u8 "..." pieces, together an
// identifier (GCC's rule: a tag is mangled as a <source-name>). Returns
// false otherwise.
bool AbiTagName(const TokenSpelling& spelling, std::string& name)
{
	bool inside = false;
	for (uint32_t i = 0; i < spelling.length; ++i)
	{
		const char c = spelling.text[i];
		if (c == '"')
			inside = !inside;
		else if (inside &&
			((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (c >= '0' && c <= '9' && !name.empty())))
			name.push_back(c);
		else if (!inside && c == 'u' && i + 2 < spelling.length && spelling.text[i + 1] == '8' &&
			spelling.text[i + 2] == '"')
			++i;
		else if (inside || (c != ' ' && c != '\t' && c != '\n'))
			return false;
	}
	return !name.empty();
}

} // namespace

void Analyzer::collect_abi_tags(
	const syntax::Attribute* list, bool on_class, std::vector<std::string>& tags, const Identifier* implied)
{
	// The abi_tag arguments among `list` (those after an elaborated
	// type's class-key when `on_class`); abi_tag without arguments names
	// `implied` (an inline namespace's name, as GCC and Clang take it) and
	// is an error elsewhere. Of several abi_tag attributes on a
	// declaration the first one's are its tags (Clang's rule, `tags`
	// holding an earlier list's; GCC keeps the last attribute's).
	bool skipped = false;
	for (const syntax::Attribute* attribute = list; attribute != nullptr; attribute = attribute->next)
	{
		if (attribute->kind != syntax::AttributeKind::AbiTag || attribute->on_class != on_class)
			continue;
		if (!attribute->continued)
			skipped = !tags.empty();
		if (skipped)
			continue;
		if (attribute->expression == nullptr)
		{
			if (implied == nullptr)
				error(attribute->location, "an ABI tag attribute without arguments outside an inline namespace");
			tags.push_back(implied->spelling);
			continue;
		}
		std::string name;
		if (!AbiTagName(static_cast<const syntax::LiteralExpr*>(attribute->expression)->spelling, name))
			error(attribute->location, "an ABI tag that is no identifier");
		tags.push_back(name);
	}
}

void Analyzer::declare_abi_tags(
	const void* owner, std::vector<std::string>& tags, bool redeclaration, uint32_t location)
{
	// The first declaration gives an entity its ABI tags; a later one may
	// repeat some (GCC and Clang reject one adding a tag). The table keeps
	// them sorted and unique, the order of their <abi-tag>s.
	std::sort(tags.begin(), tags.end());
	tags.erase(std::unique(tags.begin(), tags.end()), tags.end());
	const SemanticGraph::AbiTags* known = graph_.abi_tags(owner);
	if (redeclaration)
	{
		for (const std::string& tag : tags)
		{
			bool found = false;
			for (uint32_t i = 0; known != nullptr && i < known->count && !found; ++i)
				found = tag == known->tags[i];
			if (!found)
				error(location, "a redeclaration adding an ABI tag");
		}
		return;
	}
	if (known != nullptr)
	{
		for (uint32_t i = 0; i < known->count; ++i)
			tags.push_back(known->tags[i]);
		std::sort(tags.begin(), tags.end());
		tags.erase(std::unique(tags.begin(), tags.end()), tags.end());
	}
	const char** copy = arena_.allocate_array<const char*>(tags.size());
	for (size_t i = 0; i < tags.size(); ++i)
		copy[i] = copy_label(tags[i].data(), tags[i].size());
	graph_.set_abi_tags(owner, SemanticGraph::AbiTags{ copy, static_cast<uint32_t>(tags.size()) });
}

void Analyzer::record_visibility(const Entity* entity, const syntax::Attribute& attribute)
{
	const TokenSpelling& literal = static_cast<const syntax::LiteralExpr*>(attribute.expression)->spelling;
	std::string name;
	ir_model::SymbolVisibility visibility = ir_model::SV_DEFAULT;
	if (!TokenSafeSection(literal, name) || !ir_model::source_visibility(name.data(), name.size(), &visibility))
		error(attribute.location, "visibility must be default, internal, hidden or protected");
	SemanticGraph::SymbolAttributes& own = graph_.own_symbol_attributes(entity);
	if (own.has_visibility && own.visibility != visibility)
		error(attribute.location, "a visibility attribute conflicting with an earlier declaration's");
	own.has_visibility = true;
	own.visibility = visibility;
}

void Analyzer::visibility_attributes(const Entity* entity, const syntax::Attribute* list, bool on_class)
{
	for (const syntax::Attribute* attribute = list; attribute != nullptr; attribute = attribute->next)
		if (attribute->kind == syntax::AttributeKind::Visibility && attribute->on_class == on_class &&
			!(attribute->standard && attribute->on_type))
			record_visibility(entity, *attribute);
}

void Analyzer::class_linkage_attributes(
	const Entity* entity, const syntax::Attribute* list, bool on_class, bool redeclaration, uint32_t location)
{
	// A class's (or enumeration's) ABI tags, after the class-key of its
	// definition or of a declaration declaring it alone; ignored once it
	// is defined (GCC and Clang warn).
	if (list == nullptr)
		return;
	visibility_attributes(entity, list, on_class);
	std::vector<std::string> tags;
	collect_abi_tags(list, on_class, tags);
	const bool defined = entity->kind == EntityKind::Class && static_cast<const ClassEntity*>(entity)->scope != nullptr;
	if (!tags.empty() && !(on_class && defined))
		declare_abi_tags(entity, tags, redeclaration, location);
}

void Analyzer::note_block_linkage(const Entity* entity, Scope* block, bool c_linkage)
{
	// 3.5p6: a block-scope declaration with linkage that denotes no
	// earlier declaration declares a member of the innermost enclosing
	// namespace without declaring its name there (see BlockLinkage).
	const uint32_t newest = block_linkage_index_.find(entity->name);
	block_linkages_.push_back(
		BlockLinkage{ enclosing_namespace(block), entity, c_linkage, newest == PointerMap::kMissing ? 0 : newest });
	block_linkage_index_.set(entity->name, static_cast<uint32_t>(block_linkages_.size()));
}

void Analyzer::agree_block_linkage(const Entity* entity, bool c_linkage, bool internal, uint32_t location)
{
	// The first namespace-scope declaration of a name a block-scope
	// declaration there declared redeclares that entity (3.5p6; a function
	// of the same parameter-type-list): of the same kind, with the same
	// type (3.5p10), linkage (7.1.1p7: `void g() { extern int y; } static
	// int y;` is ill-formed) and language linkage (7.5p5).
	if (block_linkages_.empty())
		return;
	const Scope* space = entity->owner;
	if (space->kind != ScopeKind::Namespace)
		space = enclosing_namespace(entity->owner);
	const uint32_t newest = block_linkage_index_.find(entity->name);
	for (uint32_t i = newest == PointerMap::kMissing ? 0 : newest; i != 0; i = block_linkages_[i - 1].next)
	{
		const BlockLinkage& record = block_linkages_[i - 1];
		if (record.space != space)
			continue;
		const Entity* earlier = record.entity;
		if (earlier->kind != entity->kind)
			error(location, "a declaration of another kind of entity than a block-scope declaration of its name");
		if (entity->kind == EntityKind::Function)
		{
			const FunctionEntity* function = static_cast<const FunctionEntity*>(entity);
			const FunctionEntity* block = static_cast<const FunctionEntity*>(earlier);
			if (signature_of(function->type) != signature_of(block->type))
				continue;
			if (function->friend_defaults || block->friend_defaults)
				error(location, "a friend supplying defaults is not the only declaration");
			if (declared_type(function->type)->element != declared_type(block->type)->element)
				error(location, "a declaration of a function with another type than a block-scope declaration's");
		}
		else
		{
			const bool compatible = c_source_ ? conversions_.c_type_compatible(earlier->type, entity->type)
											  : CompatibleVariableTypes(earlier->type, entity->type);
			if (!compatible)
				error(location, "a declaration of a variable with another type than a block-scope declaration's");
			if (static_cast<const VariableEntity*>(earlier)->is_thread_local !=
				static_cast<const VariableEntity*>(entity)->is_thread_local)
				error(location, "declarations of a variable with different thread storage duration");
		}
		if (internal)
			error(location, "an internal declaration of an entity a block-scope declaration gave external linkage");
		if (c_linkage != record.c_linkage)
			agree_language_linkage(record.c_linkage, location);
	}
}

void Analyzer::agree_language_linkage(bool c_linkage, uint32_t location)
{
	// 7.5p5: two declarations of an entity giving it different language
	// linkages make the program ill-formed; one without a linkage
	// specification after the first keeps the first's.
	if (c_linkage != c_language_ && (c_language_ || linkage_specified_))
		error(location, "declarations of an entity with different language linkages");
}

void Analyzer::reject_noreturn(const syntax::Attribute* list, const char* message) const
{
	// 7.6.3p1: the standard noreturn appertains only to the declarator-id
	// of a function declaration (GNU's is ignored elsewhere).
	for (; list != nullptr; list = list->next)
	{
		if (list->kind == syntax::AttributeKind::NoReturn && list->standard)
			error(list->location, message);
	}
}

void Analyzer::effect_attributes(
	FunctionEntity* function, const syntax::Attribute* leading, const syntax::Declarator* declarator)
{
	// GNU pure and const (before the declaration or after its
	// declarator-id): the function's call effects, the strongest any of its
	// declarations states (const over pure, as GCC merges them); Clang's
	// exclude_from_explicit_instantiation and GNU cold, which any
	// declaration gives; [[noreturn]] and GNU noreturn.
	const auto apply = [this, function](const syntax::Attribute* list) {
		for (const syntax::Attribute* attribute = list; attribute != nullptr; attribute = attribute->next)
		{
			// 7.6.3p1: the standard noreturn appertains to the declarator-id
			// only, not to a type it follows (7.1p1, 8.3.5p1, 8.3.4p1) nor
			// to an elaborated-type-specifier's class (7.1.6.3p1).
			if (attribute->kind == syntax::AttributeKind::NoReturn && attribute->standard &&
				(attribute->on_type || attribute->on_class))
				error(attribute->location, "noreturn attribute applied to a type");
			const FunctionEffect effect = attribute->kind == syntax::AttributeKind::Const ? FunctionEffect::ReadNone
				: attribute->kind == syntax::AttributeKind::Pure                          ? FunctionEffect::ReadOnly
																						  : FunctionEffect::Default;
			if (effect > function->effects)
				function->effects = effect;
			if (attribute->kind == syntax::AttributeKind::ExcludeFromExplicitInstantiation)
				function->excluded_instantiation = true;
			if (attribute->kind == syntax::AttributeKind::AlwaysInline)
				function->always_inline = true;
			if (attribute->kind == syntax::AttributeKind::NoInline)
				function->no_inline = true;
			if (attribute->kind == syntax::AttributeKind::Unavailable)
				function->unavailable = true;
			if (attribute->kind == syntax::AttributeKind::GnuInline)
				function->gnu_inline = true;
			if (attribute->kind == syntax::AttributeKind::Used)
				function->used = true;
			if (attribute->kind == syntax::AttributeKind::NoReturn)
				function->noreturn = true;
			if (attribute->kind == syntax::AttributeKind::Nodiscard && attribute->standard &&
				!attribute->on_type && !attribute->on_class) {
				function->nodiscard_result = true;
				if (attribute->expression) function->nodiscard_reason = attribute->expression;
			}
			if (attribute->kind == syntax::AttributeKind::ReturnsNonNull)
				function->returns_nonnull = true;
			if (attribute->kind == syntax::AttributeKind::Malloc)
				function->noalias_result = true;
			if (attribute->kind == syntax::AttributeKind::Cold)
				function->cold = true;
			if (attribute->kind == syntax::AttributeKind::Naked)
			{
				function->naked = true;
				function->no_inline = true;
			}
		}
	};
	apply(leading);
	for (const syntax::Declarator* part = declarator; part != nullptr; part = part->nested)
		apply(part->attributes);
}

void Analyzer::overlapping_attribute(
	VariableEntity* variable, const syntax::Attribute* leading, const syntax::Declarator* declarator)
{
	// [[no_unique_address]] before the declaration or after its
	// declarator-id makes a non-static data member of class type
	// potentially overlapping (C++20's 10.3p2; ignored on others, as GCC
	// and Clang do).
	DataMember* member = const_cast<DataMember*>(variable->data_member);
	if (member == nullptr || member->bit_field || ClassOf(variable->type) == nullptr ||
		variable->type->kind == TypeKind::Array)
		return;
	const auto marks = [](const syntax::Attribute* list) {
		for (const syntax::Attribute* attribute = list; attribute != nullptr; attribute = attribute->next)
		{
			if (attribute->kind == syntax::AttributeKind::NoUniqueAddress)
				return true;
		}
		return false;
	};
	bool overlapping = marks(leading);
	for (const syntax::Declarator* part = declarator; part != nullptr && !overlapping; part = part->nested)
		overlapping = marks(part->attributes);
	member->overlapping = overlapping;
}

void Analyzer::request_alignment(VariableEntity* variable, uint64_t alignment, const syntax::Attribute* specifier)
{
	// The strictest requested alignment. 7.6.2p5: with an
	// alignment-specifier, the combined request (GNU aligned counted, as
	// Clang reads it) may not be weaker than the type's alignment; GNU
	// aligned alone only strengthens it.
	if (specifier != nullptr && alignment != 0 && template_depth_ == 0 && !variable->type->is_reference())
	{
		uint64_t size = 0, natural = 0;
		const Type* type = c_source_ ? alignment_element(variable->type, false) : variable->type;
		if (object_layout(type, size, natural))
		{
			if (c_source_)
			{
				const uint32_t alias = aligned_variables_.find(variable);
				if (alias != PointerMap::kMissing)
					natural = alias;
			}
			if (alignment < natural)
				error(specifier->location, "an alignment-specifier weaker than the alignment of the entity's type");
		}
	}
	if (alignment > variable->alignment_request)
		variable->alignment_request = static_cast<uint32_t>(alignment);
}

void Analyzer::check_c_alignment(VariableEntity* variable, const Type* type, const AlignmentRequest* alignment,
	bool explicit_definition, uint32_t alias_alignment, uint32_t location)
{
	const uint32_t standard = alignment != nullptr ? alignment->standard : 0;
	if (standard == 0 && !explicit_definition)
		return;
	uint32_t index = c_alignment_index_.find(variable);
	if (index == PointerMap::kMissing)
	{
		if (standard == 0 && alignment == nullptr && alias_alignment == 0)
			return;
		index = static_cast<uint32_t>(c_alignment_declarations_.size());
		c_alignment_index_.set(variable, index);
		c_alignment_declarations_.emplace_back();
	}
	CAlignmentDeclaration& previous = c_alignment_declarations_[index];
	uint32_t conflicting = 0;
	if (explicit_definition)
	{
		// C11 6.7.5p7. Compare the maximum standard request on each
		// declaration. A GNU-only definition can supply that alignment.
		previous.definition = standard != 0
			? standard
			: std::max<uint64_t>(alias_alignment, alignment != nullptr ? alignment->bytes : 0);
		conflicting = previous.strongest == previous.definition ? previous.second : previous.strongest;
	}
	else if (variable->defined && !variable->c_tentative)
	{
		if (standard != previous.definition)
			conflicting = standard;
	}
	else if (standard > previous.strongest)
	{
		previous.second = previous.strongest;
		previous.strongest = standard;
	}
	else if (standard < previous.strongest)
		previous.second = std::max(previous.second, standard);
	if (conflicting == 0)
		return;
	uint64_t size = 0, natural = 0;
	if (!object_layout(alignment_element(type, false), size, natural) || conflicting <= natural)
		return;
	const char* message = "an alignment specifier disagrees with the object's explicit definition";
	if (positions_ == nullptr || !positions_->allow_gnu_c_extension(location, message))
		error(location, message);
}

void Analyzer::declare_declarator(const Specifiers& specifiers, const syntax::InitDeclarator& init, Scope* scope,
	uint32_t location, const AlignmentRequest* c_alignment, const syntax::Attribute* leading)
{
	// A function declared with a placeholder return type (C++14's
	// 7.1.6.4p2: its own function declarator; a definition later deduces
	// it, see function_definition).
	const Type* base_type = specifiers.deduction != nullptr
		? deduce_class_declaration(specifiers, init, scope, location)
		: specifiers.type;
	if (base_type == nullptr)
		return;
	// An unevaluated operand in the declarator can instantiate another
	// function body to deduce that function's return type.
	const bool saved_auto = auto_declarator_;
	const syntax::DeclaratorSuffix* saved_suffix = placeholder_suffix_;
	auto_declarator_ = (specifiers.type == auto_placeholder_ || specifiers.type == decltype_auto_placeholder_) &&
		!specifiers.is_typedef;
	placeholder_suffix_ = !specifiers.is_typedef ? syntax::OwnFunctionSuffix(init.declarator) : nullptr;
	DeclaratorInfo info = declarator(init.declarator, base_type, scope, location, &specifiers);
	auto_declarator_ = saved_auto;
	placeholder_suffix_ = saved_suffix;
	// A deferred reserved builtin call in an array bound (see
	// deferrable_statement).
	if (deferred_reserved_call())
		return;
	if (info.name == nullptr)
		error(location, "declarator without a name");
	if (info.runtime_bounds != nullptr)
		graph_.set_runtime_bounds(init.declarator, info.runtime_bounds);
	// A template-id declarator-id of a variable declares a partial
	// specialization of a variable template under a template-head, and an
	// explicit one under `template<>`.
	if (info.name->last().has_arguments && !specifiers.is_typedef && info.type->kind != TypeKind::Function)
	{
		// The specialization is emitted where odr-used, not here.
		if (explicit_specialization_)
			variable_explicit_specialization(specifiers, info, init.initializer, scope, info.location);
		else if (template_depth_ != 0 && template_scope_ == scope)
			variable_partial_specialization(specifiers, info, init.initializer, scope, info.location);
		else if (template_depth_ == 0)
			error(info.location, "a template-id declarator outside a specialization's declaration");
		return;
	}
	// 7.1.2p1: function-specifiers only in function declarations; 7.1.2p3:
	// inline not on a block-scope function declaration (nor a block-scope
	// variable's, which the course's inline variables exclude too).
	const bool function = !specifiers.is_typedef && info.type->kind == TypeKind::Function;
	if (function && c_source_ && scope->kind == ScopeKind::Class)
		error(info.location, "a C record member cannot have function type");
	if (c_language_ &&
		(leading != nullptr || init.declarator->attributes != nullptr || init.declarator->nested != nullptr))
	{
		info.overloadable = DeclarationAttribute(leading, init.declarator, syntax::AttributeKind::Overloadable);
		if (info.overloadable && !function && c_source_)
			error(info.location, "the overloadable attribute requires a function");
	}
	if (specifiers.is_virtual && !function)
		error(info.location, "virtual in a declaration that declares no function");
	if (specifiers.is_explicit && !function)
		error(info.location, "explicit in a declaration that declares no function");
	if (specifiers.is_inline && (specifiers.is_typedef || declaration_scope(scope)->kind == ScopeKind::Block))
		error(info.location, "inline in a typedef or block-scope declaration");
	// 7.1.1p10: mutable only on a data member (see declare_variable).
	if (specifiers.is_mutable && (specifiers.is_typedef || info.type->kind == TypeKind::Function))
		error(info.location, "mutable in a typedef or function declaration");
	if (specifiers.is_typedef)
	{
		if (info.type->c_variably_modified)
			note_variably_modified_declaration(declaration_scope(scope));
		if (info.name->qualified() || init.initializer != nullptr || info.virt_suffix != nullptr)
			error(info.location, "invalid typedef declarator");
		// 7.1.5p1: a typedef declaration declares no variable or function.
		if (specifiers.is_constexpr)
			error(info.location, "constexpr in a typedef declaration");
		// 15.4p2: nor has it an exception-specification.
		if (!cxx17_ && DeclaratorSpecifiesExceptions(init.declarator))
			error(info.location, "an exception-specification in a typedef declaration");
		if (info.type == auto_placeholder_ || info.type == decltype_auto_placeholder_)
			error(info.location, "typedef of auto");
		if (c_source_ && DeclarationAttribute(leading, init.declarator, syntax::AttributeKind::TransparentUnion))
			info.type = c_transparent_union_type(info.type, info.location);
		check_type_packs(info.type, info.location);
		Binding* binding = declare_typedef(declared_name(*info.name, declaration_scope(scope)), info.type, scope,
			info.location, specifiers.quiet_c_extensions);
		if (declaration_scope(scope)->kind == ScopeKind::Block)
			binding->dependent = names_.dependent_uses() != specifiers.uses;
		init.declared = binding;
		return;
	}
	// N4861 [expr.await]: a block-scope static or thread-local
	// initializer cannot suspend. Include placeholder type deduction,
	// which may type the initializer before the variable is defined.
	BodyContext* initializing_static = cxx20_ && !function && init.initializer != nullptr &&
			(specifiers.is_static || specifiers.is_thread_local) && body_ != nullptr && body_->coroutine != nullptr &&
			declaration_scope(scope)->kind == ScopeKind::Block
		? body_
		: nullptr;
	struct RestoreInitializer
	{
		BodyContext* body;
		bool saved;
		~RestoreInitializer()
		{
			if (body != nullptr)
				body->static_local_initializer = saved;
		}
	} restore{ initializing_static, initializing_static != nullptr && initializing_static->static_local_initializer };
	if (initializing_static != nullptr)
		initializing_static->static_local_initializer = true;
	const Type* declared_auto = info.type->kind != TypeKind::Function && holds_auto(info.type) ? info.type : nullptr;
	if (declared_auto != nullptr)
	{
		// 7.1.6.4p4-p5: a data member declared auto is a static one.
		if (declaration_scope(scope)->kind == ScopeKind::Class && !specifiers.is_static)
			error(info.location, "auto in a non-static data member's declaration");
		info.type = deduced_type(specifiers, info.type, init.initializer, scope, info.location);
		// A deferred reserved builtin call in the initializer (see
		// deferrable_statement) leaves the variable undeclared.
		if (deferred_reserved_call())
			return;
	}
	if (info.type->kind == TypeKind::Function)
	{
		const bool deleted = init.initializer != nullptr && init.initializer->kind == syntax::InitializerKind::Delete;
		const bool defaulted = init.initializer != nullptr &&
			init.initializer->kind == syntax::InitializerKind::Default;
		Binding* binding = declare_function(specifiers, info, scope, defaulted, info.location, deleted);
		FunctionEntity* function = static_cast<FunctionEntity*>(binding->entity);
		if (semantic() && template_depth_ == 0)
			pure_specifier(function, init.initializer,
				declaration_scope(scope)->kind == ScopeKind::Class && !specifiers.is_friend &&
					info.qualifier == nullptr,
				info.location);
		note_deleted_reason(function, init.initializer);
		note_user_provided(function, init.initializer);
		if (defaulted)
			default_definition(function, info.qualifier == nullptr, info.location);
		init.declared = binding;
		return;
	}
	if (c_source_ && specifiers.is_register)
	{
		const ScopeKind home = declaration_scope(scope)->kind;
		const bool explicit_asm = home == ScopeKind::Namespace && info.asm_label != nullptr &&
			(!c_pedantic_ || specifiers.quiet_c_extensions);
		if (home != ScopeKind::Block && !explicit_asm)
			error(info.location, "register storage requires a block-scope object or parameter");
	}
	init.declared = declare_variable(specifiers, info, init.initializer, scope, info.location, false, c_alignment);
	// An auto variable template whose initializer is dependent: its
	// specializations deduce their types (see variable_specialization).
	if (declared_auto != nullptr && template_depth_ != 0 && dependent_type(info.type) &&
		init.declared->entity != nullptr && init.declared->entity->kind == EntityKind::Variable)
	{
		VariableTemplateFacts* facts = static_cast<VariableEntity*>(init.declared->entity)->templ;
		if (facts != nullptr && facts->head != nullptr)
		{
			facts->auto_type = declared_auto;
			facts->auto_cv = specifiers.cv;
			note_placeholder_constraint(facts, specifiers.type_specifier);
		}
	}
	if (!semantic())
		return;
	note_nothrow_target(init.declared->entity, info.type, init.declarator, scope);
	if (init.initializer != nullptr && template_depth_ == 0 &&
		nothrow_targets_.find(init.declared->entity) != PointerMap::kMissing)
		check_nothrow_initializer(*init.initializer);
}

bool Analyzer::holds_auto(const Type* type) const
{
	// The type of a declarator applying operators to auto (auto_declarator_;
	// a function's placeholder return type keeps its decl-specifiers' cv).
	// CWG 2476: an initialized variable or allocated object can deduce a
	// placeholder inside its function pointer's declared return type.
	while (type->is_reference() || type->unqualified->kind == TypeKind::Pointer ||
		type->unqualified->kind == TypeKind::MemberPointer || type->kind == TypeKind::Function ||
		type->kind == TypeKind::Array)
		type = type->unqualified->element;
	return type->unqualified == auto_placeholder_ || type->unqualified == decltype_auto_placeholder_;
}

const Type* Analyzer::deduced_type(const Specifiers& specifiers, const Type* declared,
	const syntax::Initializer* initializer, Scope* scope, uint32_t location, bool array_decomposition)
{
	// 7.1.6.4p6: the variable's declared type with auto replaced by an
	// invented type template parameter U (auto itself keeps no
	// cv-qualifiers: the decl-specifiers' qualify U) is a function
	// template's parameter type P, the initializer (`= e`, or `( e )`, p3)
	// its call's argument: U is deduced as 14.8.2.1 deduces it (an array
	// or function decayed and top-level cv dropped unless P is a
	// reference, an lvalue given to `auto&&` deduced as `A&`, p3; an
	// overload set by trial against each function, p6), and the variable
	// has the declared type with U in auto's place. A deduction that
	// fails makes the declaration ill-formed, as does a U other than an
	// earlier declarator's of the declaration (p7). The initializer is no
	// unevaluated operand (a lambda-expression may be it, 5.1.2p2):
	// semantics mode types it as its initialization will (again);
	// otherwise, and in a template definition, its decltype type (an
	// lvalue's an lvalue reference, a named variable an lvalue), whose
	// instantiations deduce when it is dependent.
	// CWG2397 permits array components inside pointer/reference patterns,
	// while the complete deduction type itself cannot be an array.
	if (declared->kind == TypeKind::Array)
		error(location, "auto deduction for an array object");
	const syntax::Expr* expression = initializer == nullptr ? nullptr
		: initializer->kind == syntax::InitializerKind::Assign || initializer->kind == syntax::InitializerKind::Braced
		? initializer->expression
		: initializer->kind == syntax::InitializerKind::Parenthesized && initializer->arguments.size == 1
		? initializer->arguments[0]
		: nullptr;
	if (expression == nullptr)
		error(location, "auto without an initializer of one expression (7.1.6.4p3)");
	if (declared == decltype_auto_placeholder_)
	{
		if (expression->kind == syntax::ExprKind::BracedInit)
			error(location, "a braced-init-list deduces no decltype(auto) type");
		if (template_depth_ != 0 || !semantic())
			return decltype_type(*expression, scope);
		BodyContext* saved = body_;
		const syntax::Initializer* saved_initializing = initializing_;
		BodyContext context = BodyContext();
		if (body_ == nullptr)
		{
			body_ = &context;
			initializing_ = initializer;
		}
		ExprFacts* facts = typed(*expression, scope);
		body_ = saved;
		initializing_ = saved_initializing;
		if (facts == nullptr || !check_resolved(*expression))
			return declared;
		if (saved != nullptr)
			facts->flags |= kImplicit;
		const Type* result = decltype_result(*expression, *facts);
		if (auto_deduced_ != nullptr && result->canonical != auto_deduced_->canonical)
			error(location, "decltype(auto) deduced as different types by one declaration's declarators");
		auto_deduced_ = result;
		if (__builtin_expect(specifiers.type_specifier != nullptr, 0))
			check_placeholder_constraint(specifiers.type_specifier, result, scope, location);
		return result;
	}
	if (expression->kind == syntax::ExprKind::BracedInit)
	{
		const auto& list = static_cast<const syntax::BracedInitList&>(*expression);
		if (initializer->kind != syntax::InitializerKind::Braced)
			return list_deduced_type(specifiers, declared, list, scope, location);
		// N3922: direct-list auto deduces from its sole initializer-clause;
		// only copy-list auto invents std::initializer_list<U>.
		if (list.elements.size != 1 || list.elements[0]->kind == syntax::ExprKind::BracedInit)
			error(location, "direct-list auto requires one expression");
		expression = list.elements[0];
	}
	const Type* p = replaced_auto(declared, auto_placeholder_, specifiers.cv);
	TypeList deduced;
	deduced.push_back(nullptr);
	const Type* type = nullptr;
	ValueCategory category = ValueCategory::PRValue;
	if (semantic() && template_depth_ == 0)
	{
		BodyContext* saved = body_;
		const syntax::Initializer* saved_initializing = initializing_;
		BodyContext context = BodyContext();
		if (body_ == nullptr)
		{
			body_ = &context;
			initializing_ = initializer;
		}
		ExprFacts* facts = declared == auto_placeholder_ ? typed_value(*expression, scope) : typed(*expression, scope);
		body_ = saved;
		initializing_ = saved_initializing;
		if (facts == nullptr)
			return declared;
		// A block-scope initializer is typed once: its initialization reads
		// these facts as they are (kImplicit), recording its conversion; one
		// typed outside a body (in a scratch context) and an overload set
		// (which the initialization resolves) are typed again.
		if (saved != nullptr && (facts->flags & kOverloadSet) == 0)
			facts->flags |= kImplicit;
		// An overload set has no type: the initialization selects the
		// function the trial matched (13.4).
		if ((facts->flags & kOverloadSet) != 0)
			deduce_overloaded(p, facts->functions, 0, deduced);
		else
		{
			if (!check_resolved(*expression))
				return declared;
			type = facts->type;
			category = facts->category;
		}
	}
	else
	{
		type = decltype_type(*expression, scope);
		if (type->kind == TypeKind::LValueReference || expression->kind == syntax::ExprKind::Id)
			category = ValueCategory::LValue;
		if (type->is_reference())
			type = type->element;
	}
	// C++17 [dcl.struct.bind]: this backing object retains the array type.
	if (array_decomposition && type != nullptr && type->kind == TypeKind::Array)
		return types_.qualified(type, specifiers.cv);
	// The auto placeholder is the template parameter of depth and index 0.
	if (type != nullptr && !deduce_argument(p, type, category, 0, deduced))
		deduced[0] = nullptr;
	const Type* replacing = deduced[0];
	if (replacing == nullptr)
	{
		// A template definition's dependent initializer: its instantiations
		// deduce.
		if (type != nullptr && template_depth_ != 0 && dependent_type(type))
			return type;
		error(location, "auto deduction fails for the initializer (7.1.6.4p6)");
	}
	if (auto_deduced_ != nullptr && replacing->canonical != auto_deduced_->canonical &&
		(template_depth_ == 0 || (!dependent_type(replacing) && !dependent_type(auto_deduced_))))
		error(location, "auto deduced as different types by one declaration's declarators (7.1.6.4p7)");
	auto_deduced_ = replacing;
	if (__builtin_expect(specifiers.type_specifier != nullptr, 0))
		check_placeholder_constraint(specifiers.type_specifier, replacing, scope, location);
	return replaced_auto(declared, replacing, specifiers.cv);
}

const Type* Analyzer::replaced_auto(const Type* declared, const Type* type, uint8_t cv)
{
	// `declared` (see holds_auto) with auto replaced by `type` qualified by
	// the decl-specifiers' `cv`; a reference to a reference U collapses
	// (8.3.2p6).
	if (declared->unqualified == auto_placeholder_ || declared->unqualified == decltype_auto_placeholder_)
		return types_.qualified(type, static_cast<uint8_t>(cv | declared->cv));
	const Type* element = replaced_auto(declared->unqualified->element, type, cv);
	if (declared->kind == TypeKind::Array)
		return types_.array(element, declared->bound, declared->owner);
	if (declared->kind == TypeKind::Function)
		return types_.function(element, declared->params, declared->param_count, declared->variadic,
			declared->function_cv, declared->ref, declared->owner);
	if (declared->unqualified->kind == TypeKind::MemberPointer)
		return types_.qualified(types_.member_pointer(declared->unqualified->owner, element), declared->cv);
	if (!declared->is_reference())
		return types_.qualified(types_.pointer(element), declared->cv);
	if (element->is_reference())
		return types_.reference(element->element,
			declared->kind == TypeKind::RValueReference && element->kind == TypeKind::RValueReference);
	return types_.reference(element, declared->kind == TypeKind::RValueReference);
}

Binding* Analyzer::declare_typedef(
	const DeclaredName& name, const Type* type, Scope* scope, uint32_t location, bool quiet_c_extensions)
{
	if (name.label != nullptr)
		error(location, "invalid typedef name");
	Scope* where = declaration_scope(scope);
	check_template_parameter_name(scope, name.key, location);
	Entity* entity = nullptr;
	if (const NameEntry* entry = names_.find(where, name.key))
	{
		if (entry->value != nullptr && !entry->value->invisible)
			error(location, "typedef-name conflicts with an earlier declaration");
		const Binding* existing = entry->type;
		// C tags have their own namespace; an ordinary typedef can reuse
		// the spelling while naming an unrelated type.
		if (c_source_ && existing == entry->tag)
			existing = nullptr;
		if (existing != nullptr)
		{
			// A typedef may redefine a name in a non-class scope to the type it
			// already denotes (7.1.3p3), or a class name in a class (7.1.3p4).
			if (existing->kind == BindingKind::Namespace || existing->kind == BindingKind::NamespaceAlias ||
				(existing->entity != nullptr && existing->entity->kind == EntityKind::TemplateParameter))
				error(location, "typedef-name conflicts with an earlier declaration");
			bool replaced = false;
			if (binding_type(existing, location) != type)
			{
				replaced = predeclared_extended_float(existing, where);
				if (!replaced)
					error(location, "typedef redefinition with a different type");
			}
			if (where->kind == ScopeKind::Class && existing->kind == BindingKind::TypeAlias)
				error(location, "member typedef redeclared");
			if (existing->kind == BindingKind::TypeAlias && !replaced)
			{
				if (c_source_)
				{
					if (type->c_variably_modified)
						error(location, "a typedef for a variably modified type cannot be redefined");
					if (!quiet_c_extensions)
						require_c_extension(location, CEdition::C11, "a repeated typedef declaration requires C11");
				}
				entity = existing->entity;
			}
		}
	}
	if (entity == nullptr)
		entity = new_entity<Entity>(EntityKind::Typedef, name.key, where, type);
	if (where->kind == ScopeKind::Namespace && !block_linkages_.empty())
		agree_block_linkage(entity, false, false, location);
	Binding* binding = new_binding(BindingKind::TypeAlias, name.key, entity, type);
	print_in(scope, binding);
	declare_in(where, binding);
	return binding;
}

bool Analyzer::predeclared_extended_float(const Binding* existing, const Scope* where) const
{
	if (where != graph_.global || !existing->hidden || existing->kind != BindingKind::TypeAlias ||
		existing->entity == nullptr || existing->entity->kind != EntityKind::Typedef)
		return false;
	const Type* type = existing->entity->type;
	if (type->kind != TypeKind::Fundamental)
		return false;
	return type->fundamental >= FundamentalType::Float16 && type->fundamental <= FundamentalType::Float64x;
}

const Type* Analyzer::complete_array_from_initializer(
	const Type* type, const syntax::Initializer* initializer, bool typed)
{
	// 8.3.4p3, 8.5.1p4, 8.5.2p1: an array of unknown bound takes its bound
	// from a braced initializer list or a string literal. A list's
	// elements are counted with brace elision (8.5.1p11) by its typed
	// initialization (see braced_list); untyped, one per element.
	if (initializer == nullptr || type->kind != TypeKind::Array || type->has_array_bound() || type->owner != nullptr ||
		type->runtime_array())
		return type;
	const syntax::Expr* expr = initializer->expression;
	if (initializer->kind == syntax::InitializerKind::Parenthesized)
	{
		if (initializer->arguments.size != 1)
			return type;
		expr = initializer->arguments[0];
	}
	else if (initializer->kind != syntax::InitializerKind::Assign &&
		initializer->kind != syntax::InitializerKind::Braced)
		return type;
	while (expr->kind == syntax::ExprKind::Paren)
		expr = static_cast<const syntax::ParenExpr*>(expr)->inner;
	// Parenthesized array initialization has only the string exception
	// in C++11 (8.5p17), not aggregate element initialization.
	if (initializer->kind == syntax::InitializerKind::Parenthesized && expr->kind != syntax::ExprKind::Literal)
		return type;
	uint64_t bound = 0;
	if (expr->kind == syntax::ExprKind::BracedInit)
	{
		const syntax::BracedInitList* list = static_cast<const syntax::BracedInitList*>(expr);
		if (c_source_ && hosted_ && list->elements.empty())
		{
			const char* message = "deducing a zero-length array from an empty initializer is a GNU C extension";
			if (!c_explicit_extension_ && positions_ != nullptr &&
				!positions_->allow_gnu_c_extension(list->location, message))
				error(list->location, message);
			return types_.array(type->element, 0, nullptr, nullptr, true);
		}
		bound = typed ? 0 : list->elements.size;
		const syntax::Expr* single = list->elements.size == 1 ? list->elements[0] : nullptr;
		while (single != nullptr && single->kind == syntax::ExprKind::Paren)
			single = static_cast<const syntax::ParenExpr*>(single)->inner;
		if (single != nullptr && single->kind == syntax::ExprKind::Literal && IsIntegralType(type->element) &&
			type->element->unqualified->fundamental != FundamentalType::Bool)
		{
			const syntax::LiteralExpr* literal = static_cast<const syntax::LiteralExpr*>(single);
			StringLiteralFacts string;
			if (AnalyzeStringLiteral(*literal, string, cxx20_) && string.suffix_length == 0)
				bound = string.units;
		}
	}
	else if (expr->kind == syntax::ExprKind::Literal)
	{
		StringLiteralFacts string;
		if (AnalyzeStringLiteral(static_cast<const syntax::LiteralExpr&>(*expr), string, cxx20_) &&
			string.suffix_length == 0)
			bound = string.units;
	}
	if (bound == 0)
		return type;
	return types_.array(type->element, bound);
}

Binding* Analyzer::declare_variable(const Specifiers& specifiers, const DeclaratorInfo& info,
	const syntax::Initializer* initializer, Scope* scope, uint32_t location, bool structured_binding,
	const AlignmentRequest* c_alignment)
{
	if (specifiers.is_consteval)
		error(location, "consteval requires a function declaration");
	if (specifiers.is_inline && !cxx17_ && positions_ != nullptr &&
		!positions_->allow_cxx_extension(location, 17, "inline variables are a C++17 extension"))
		error(location, "inline variables are a C++17 extension");
	const Type* type = info.type;
	// A constexpr object is const (7.1.5p9).
	if (specifiers.is_constexpr)
		type = types_.qualified(type, kConst);
	Scope* where = declaration_scope(scope);
	Scope* print = scope;
	const bool qualified = info.qualifier != nullptr;
	if (qualified)
		print = where = declarator_target(*info.name, info.qualifier, scope, location);
	// Semantics mode types the initialization of objects defined outside
	// classes and a static data member's in-class initializer (not a
	// complete-class context, 9.2p2); a non-static member's initializer
	// is typed in the complete class.
	const bool typed_initialization = semantic() && template_depth_ == 0 &&
		(where->kind != ScopeKind::Class || qualified ||
			(specifiers.is_static && (initializer != nullptr || (hosted_ && specifiers.is_inline))));
	DeclaredName name = declared_name(*info.name, where);
	// 9.2p13: a non-static data member may have its class's name unless the
	// class has a user-declared constructor (it hides the injected-class-
	// name, 3.3.10p2).
	if (name.label != nullptr && name.kind == syntax::NameComponentKind::Identifier && !qualified &&
		where->kind == ScopeKind::Class && !specifiers.is_static &&
		!static_cast<const ClassEntity*>(where->entity)->user_declared_constructor)
		name = DeclaredName{ info.name->last().identifier, nullptr, name.kind };
	if (name.label != nullptr)
		error(location, "invalid variable name");
	if (!qualified)
		check_template_parameter_name(scope, name.key, location);
	// C can import the address of external storage without declaring an
	// object layout. A void declaration cannot supply the storage itself.
	if (IsVoid(type) &&
		!(c_source_ && specifiers.is_extern && initializer == nullptr && where->kind != ScopeKind::Class))
		error(location, "variable of type void");
	const bool member = where->kind == ScopeKind::Class && !specifiers.is_static;
	if (member)
		check_type_packs(type, location);
	// A class variable template is a static data member template, not a
	// non-static field. An enclosing class template's ordinary fields do
	// not introduce their own template-head.
	if (member && !qualified && template_scope_ != nullptr && scope == template_scope_)
		error(location, "a non-static data member cannot be a template");
	// A declaration directly in a linkage-specification is extern (7.5p7).
	const bool is_extern = specifiers.is_extern || (linkage_extern_ && where->kind == ScopeKind::Namespace);
	if (specifiers.is_constinit &&
		((member && !qualified) ||
			(where->kind == ScopeKind::Block && !specifiers.is_static && !specifiers.is_thread_local && !is_extern)))
		error(location, "__constinit requires a variable with static or thread storage duration");
	// A static data member's declaration in its class is not a definition;
	// its qualified namespace-scope one is (9.4.2p2). One declared inline in
	// its class is (C++17's 9.4.2p3, accepted in hosted compilations as an
	// inline variable is: libc++'s integral_constant::value).
	const bool inline_member = hosted_ && (specifiers.is_inline || (cxx17_ && specifiers.is_constexpr)) &&
		specifiers.is_static && where->kind == ScopeKind::Class && !qualified;
	bool definition = ((where->kind != ScopeKind::Class || qualified) && (!is_extern || initializer != nullptr)) ||
		inline_member;
	check_variable_specifiers(specifiers, type, where, qualified, member, definition, initializer != nullptr, location);
	check_parameter_redeclaration(name.key, where, location);
	const Binding* c_visible = c_source_ && specifiers.is_extern && where->kind == ScopeKind::Block
		? names_.unqualified(where, name.key, LookupFilter::Ordinary).binding
		: nullptr;
	VariableEntity* variable = earlier_variable(
		specifiers, name, where, qualified, initializer != nullptr, definition, location, c_visible);
	// 8.3.4p3: an earlier bound applies before any initializer deduction.
	// The ordinary lookup above supplies that entity without a second lookup.
	if (variable != nullptr)
	{
		if (c_source_)
			type = c_variable_declaration_type(variable, type, where, c_visible, location);
		else if (type->kind == TypeKind::Array && !type->has_array_bound() &&
			CompatibleVariableTypes(variable->type, type))
			type = variable->type;
	}
	type = complete_array_from_initializer(type, initializer, typed_initialization);
	const bool redeclaration = variable != nullptr;
	// 9.4.2p3: a static data member initialized in its class (const
	// integral, or constexpr) is still defined at namespace scope when
	// odr-used, by a definition without an initializer; the object takes
	// the in-class value (recorded for integral constants).
	const bool initialized_in_class = qualified && where->kind == ScopeKind::Class && variable->is_static &&
		(variable->constant == ConstantState::Value || variable->is_constexpr);
	if (initialized_in_class && initializer != nullptr)
		error(location, "the definition of a static data member initialized in its class repeats the initializer");
	// [depr.static_constexpr]: an out-of-class declaration without an
	// initializer may repeat the inline constexpr member's definition.
	if (initialized_in_class && cxx17_ && variable->is_inline && initializer == nullptr)
		definition = false;
	if (variable != nullptr)
		type = redeclare_variable(
			variable, type, specifiers, info, where, qualified, initializer != nullptr, definition, location);
	else
		variable = new_variable(specifiers, info.asm_label, name, where, type, is_extern, member,
			initializer != nullptr, location, structured_binding);
	if (c_source_ &&
		(where->kind == ScopeKind::Block ? is_extern
										 : where->kind == ScopeKind::Namespace && !c_variable_linkages_.empty()))
		note_c_variable_linkage(variable, type, where, location);
	if (c_source_ && (c_alignment != nullptr || variable->alignment_request != 0 || specifiers.alias_alignment != 0) &&
		variable->owner->kind == ScopeKind::Namespace)
		check_c_alignment(variable, type, c_alignment, definition && initializer != nullptr,
			type == specifiers.type ? specifiers.alias_alignment : 0, location);
	const bool c_tentative = c_source_ && where->kind == ScopeKind::Namespace && definition && initializer == nullptr;
	const bool deferred_tentative = c_tentative && defer_c_tentative_definition(variable, location);
	const bool bound_from_list = check_variable_object(specifiers, type, where, initializer, member,
		definition && !deferred_tentative, typed_initialization, location);
	// A static data member of a templated class defined out of it: its
	// instances instantiate this definition when needed (14.7.1p1); one
	// defined inline in it, a definition whose initializer is each
	// instance's in-class one.
	if ((qualified || (inline_member && (template_scope_ == nullptr || scope != template_scope_))) && definition &&
		template_depth_ != 0 && templated_class(where))
	{
		VariableTemplateFacts* facts = variable_template_facts(variable);
		facts->initializer = qualified ? initializer : nullptr;
		facts->bound = info.bound;
		facts->parameters = scope->kind == ScopeKind::TemplateParameters ? scope : nullptr;
		facts->scope = info.after;
		facts->location = location;
		facts->definition_ordinal = definition_point();
	}
	if (c_source_ && where->kind == ScopeKind::Namespace && definition)
		variable->c_tentative = initializer == nullptr;
	variable->defined = variable->defined || definition;
	if (c_inline_constraint_ != nullptr && definition)
		note_c_inline_object(
			variable->type, variable->owner, variable->is_static || variable->is_thread_local, location);
	variable->is_constexpr = variable->is_constexpr || specifiers.is_constexpr;
	variable->inline_member_definition = variable->inline_member_definition || inline_member;
	// An out-of-class or namespace redeclaration may add explicit inline.
	// The entity retains its original linkage and shares its definition.
	variable->is_inline = variable->is_inline || (hosted_ && specifiers.is_inline);
	variable->is_constinit = variable->is_constinit || specifiers.is_constinit;
	variable->is_mutable = variable->is_mutable || specifiers.is_mutable;
	// A namespace-scope variable or static data member under a
	// template-head is a variable template; a static data member template's
	// definition outside its class gives its initializer.
	if (template_scope_ != nullptr && scope == template_scope_ && !qualified &&
		(where->kind == ScopeKind::Namespace || (where->kind == ScopeKind::Class && specifiers.is_static)))
	{
		if (!cxx14_ && positions_ != nullptr &&
			!positions_->allow_cxx_extension(location, 14, "variable templates are a C++14 extension"))
			error(location, "variable templates are a C++14 extension");
		declare_variable_template(variable, initializer, scope, scope, location);
	}
	else if (template_scope_ != nullptr && scope == template_scope_ && qualified &&
		variable_template_of(names_.qualified(where, name.key, LookupFilter::Ordinary).binding) != nullptr)
		declare_variable_template(variable, initializer, scope, info.after, location);
	Binding* binding = new_binding(BindingKind::Variable, name.key, variable, type);
	// A C initializer can query the alignment of its own declaration.
	if (c_source_ && specifiers.alias_alignment != 0)
		record_alias_alignment(specifiers, binding, 0);
	if (c_alignment != nullptr)
		request_alignment(variable, c_alignment->bytes, c_alignment->specifier);
	print_in(print, binding);
	declare_in(where, binding);
	// A block-scope variable's type named something dependent (for auto,
	// its initializer did; see Binding::dependent).
	if (where->kind == ScopeKind::Block)
		binding->dependent = names_.dependent_uses() != specifiers.uses;
	// A qualified definition's initializer uses the names after its
	// declarator-id (3.4.3p3), with the template parameters its bridge kept.
	Scope* lookup = qualified ? info.after : scope;
	if (specifiers.is_constexpr && semantic() && template_depth_ == 0 && !member)
		check_constexpr_variable(variable, location);
	// 9.4.2p3: a static data member initialized in its class is const of
	// integral or enumeration type, or constexpr.
	if (initializer != nullptr && where->kind == ScopeKind::Class && !member && !qualified &&
		!specifiers.is_constexpr && !inline_member && template_depth_ == 0 &&
		((type->cv & kConst) == 0 || (!IsIntegralType(type) && type->unqualified->kind != TypeKind::Enum)))
		error(location, "a static data member initialized in its class must be const integral or constexpr");
	// 6.7p3: a switch label or goto may not bypass an automatic variable's
	// initializer, or its default constructor or destructor unless trivial
	// (12.1p5, 12.4p5: implicit or defaulted, with trivial subobjects).
	// A template's declaration counts when it has an initializer (its
	// constructors and destructor wait for its instantiations). One with
	// an initializer counts from its point of declaration (3.3.2p1): a
	// goto out of a statement expression in the initializer bypasses it
	// not.
	const bool pattern_body = body_ != nullptr && body_->pattern;
	const bool counted = !c_source_ && (typed_initialization || pattern_body) && body_ != nullptr &&
		where->kind == ScopeKind::Block && !specifiers.is_static && !specifiers.is_extern &&
		!specifiers.is_thread_local;
	if (type->c_variably_modified)
		note_variably_modified_declaration(where);
	if (counted && initializer != nullptr)
	{
		++where->initialized;
		if (body_->switch_statement != nullptr)
			++body_->switch_statement->initialized;
	}
	if (initializer != nullptr)
	{
		const uint64_t values = names_.value_parameter_uses();
		const uint64_t uses = names_.dependent_uses();
		bool deferred = false;
		// Retain the parsed in-class initializer for a demanded pattern
		// constant, without evaluating unused static members.
		if (template_depth_ != 0 && where->kind == ScopeKind::Class && variable->is_static && !qualified)
			variable->member_initializer = initializer;
		if (typed_initialization)
		{
			if (where->kind == ScopeKind::Class && !qualified)
				variable->member_initializer = initializer;
			deferred = !typed_initializer(variable, type, initializer, lookup, location);
		}
		if (deferred)
		{
			// A hosted wrapper's initializer calling a reserved builtin this
			// compiler lacks: its names only, as a template's (see
			// define_function).
			body_->pattern = true;
			initializer_names(initializer, lookup, IsClassObjectType(type));
			body_->pattern = false;
		}
		else if (typed_initialization)
		{
			if (bound_from_list)
			{
				type = initializer->expression->facts->type;
				if (!type->has_array_bound())
					error(location, "variable of incomplete type");
				variable->type = type;
				binding->type = type;
				if (c_source_ && where->kind == ScopeKind::Namespace && !c_variable_linkages_.empty())
					note_c_variable_linkage(variable, type, where, location);
			}
		}
		else if (member && semantic() && !qualified)
		{
			// 9.2p2: a member's brace-or-equal-initializer is typed in the
			// complete class (see finish_class_nesting); a template's is
			// name-checked there.
			variable->member_initializer = initializer;
			deferred_.push_back(DeferredBody{ nullptr, type, nullptr, nullptr, lookup, lookup, variable });
		}
		else
			initializer_names(initializer, lookup, IsClassObjectType(type));
		const ExprFacts* initial = initializer->expression != nullptr ? initializer->expression->facts : nullptr;
		if (variable->is_constexpr ||
			((type->cv & kConst) != 0 && (IsIntegralType(type) || type->kind == TypeKind::Enum)))
			binding->value_dependent = names_.value_parameter_uses() != values || names_.dependent_uses() != uses ||
				(initial != nullptr && (initial->flags & kValueDependentUse) != 0);
		if (semantic() && template_depth_ != 0 && where->kind == ScopeKind::Class && variable->is_static &&
			variable->is_constexpr && !qualified && !binding->value_dependent && ClassOf(type) != nullptr &&
			!dependent_type(type))
			record_fixed_class_initializer(variable, initializer, lookup);
		// A fixed local integral constant can be a template argument in this
		// retained body. Publish its value now; dependent initializers still
		// wait for instantiation, even when their result type is fixed.
		if (semantic() && template_depth_ != 0 && pattern_body && where->kind == ScopeKind::Block &&
			(type->cv & kConst) != 0 && (IsIntegralType(type) || type->kind == TypeKind::Enum) && !binding->dependent &&
			!binding->value_dependent)
		{
			const syntax::Expr* operand = initializer->kind == syntax::InitializerKind::Parenthesized
				? (initializer->arguments.size == 1 ? initializer->arguments[0] : nullptr)
				: initializer->expression;
			if (operand != nullptr)
				binding->value_dependent = instantiation_dependent(*operand, lookup);
			if (!binding->value_dependent && operand != nullptr)
			{
				const uint32_t depth = template_depth_;
				template_depth_ = 0;
				initialize_variable(variable, type, initializer, lookup, location);
				record_constant_initializer(variable, initializer, lookup);
				template_depth_ = depth;
			}
		}
		if (template_depth_ == 0 && !deferred)
			record_constant_initializer(variable, initializer, lookup);
		// 9.4.2p3: a const static data member's in-class initializer is a
		// constant expression (a constexpr one's is diagnosed with its
		// evaluation, 7.1.5p9).
		if (semantic() && template_depth_ == 0 && where->kind == ScopeKind::Class && !member && !qualified &&
			!specifiers.is_constexpr && !inline_member && variable->constant == ConstantState::None)
			error(location, "a static data member's in-class initializer is not a constant expression");
	}
	else if (typed_initialization && definition && !initialized_in_class)
	{
		// A static data member's definition is in its class (9.4.2p2, 11p6).
		expression_scope_ = lookup;
		default_initialize(variable, type, location);
		// 7.1.5p9: a constexpr object default-initialized by a constexpr
		// constructor.
		if (variable->is_constexpr || variable->is_constinit ||
			(variable->constructor != nullptr && variable->constructor->is_consteval))
			record_constant_initializer(variable, nullptr, lookup);
	}
	// 12.4p11: the object's destruction where its storage duration ends.
	if (typed_initialization && definition && !member)
		check_destruction(type, scope, location);
	if (cxx17_ && body_ != nullptr && body_->lambda != nullptr && where->kind == ScopeKind::Block && definition &&
		template_depth_ == 0)
		constexpr_lambda_local(variable, initializer, location);
	// One without, by its default constructor or destructor.
	if (counted && initializer == nullptr && !pattern_body &&
		((variable->constructor != nullptr && !variable->constructor->trivial) || nontrivial_destruction(type)))
	{
		++where->initialized;
		if (body_->switch_statement != nullptr)
			++body_->switch_statement->initialized;
	}
	redeclared_ = redeclaration;
	return binding;
}

void Analyzer::finish_c_function_constraints()
{
	// A later file-scope declaration can give a definition external
	// status. Keep the first offending location until that status is final.
	for (const CFunctionConstraint& constraint : c_function_constraints_)
	{
		if (constraint.function->gnu_inline && !constraint.function->internal_linkage)
			continue;
		if (constraint.definition_required)
		{
			if (!constraint.function->defined &&
				(positions_ == nullptr || !positions_->allow_gnu_c_extension(constraint.location, constraint.message)))
				error(constraint.location, constraint.message);
		}
		else if (!constraint.function->c_external_definition)
			error(constraint.location, constraint.message);
	}
}

void Analyzer::note_c_inline_reference(const Binding& binding, uint32_t location)
{
	if (c_inline_constraint_->message != nullptr)
		return;
	const bool internal = binding.kind == BindingKind::Variable
		? static_cast<const VariableEntity*>(binding.entity)->internal_linkage
		: binding.kind == BindingKind::Function && static_cast<const FunctionEntity*>(binding.entity)->internal_linkage;
	if (internal)
	{
		c_inline_constraint_->location = location;
		c_inline_constraint_->message = "an external C inline definition refers to an identifier with internal linkage";
	}
}

void Analyzer::note_c_inline_object(const Type* element, Scope* scope, bool persistent, uint32_t location)
{
	if (c_inline_constraint_->message != nullptr || scope->kind != ScopeKind::Block || !persistent)
		return;
	while (element->kind == TypeKind::Array)
		element = element->element;
	if ((element->cv & kConst) == 0)
	{
		c_inline_constraint_->location = location;
		c_inline_constraint_->message =
			"an external C inline definition defines a modifiable object with static or thread storage duration";
	}
}

void Analyzer::note_variably_modified_declaration(Scope* scope)
{
	if (scope->kind != ScopeKind::Block || body_ == nullptr)
		return;
	++scope->initialized;
	if (body_->switch_statement != nullptr)
		++body_->switch_statement->initialized;
}

Analyzer::CVariableLinkage* Analyzer::c_variable_linkage(const Identifier* name)
{
	const uint32_t index = c_variable_linkage_index_.find(name);
	return index == PointerMap::kMissing ? nullptr : &c_variable_linkages_[index];
}

const Type* Analyzer::c_variable_declaration_type(
	const VariableEntity* variable, const Type* type, const Scope* where, const Binding* visible, uint32_t location)
{
	const Type* prior = variable->type;
	if (where->kind == ScopeKind::Block)
	{
		if (visible == nullptr || visible->entity != variable)
			return type;
		prior = visible->type;
	}
	else if (const CVariableLinkage* linkage = c_variable_linkage(variable->name))
	{
		if (!linkage->file_declared)
			return type;
	}
	if (!conversions_.c_type_compatible(prior, type))
		error(location, "conflicting declaration of a variable");
	return conversions_.c_composite_type(prior, type);
}

void Analyzer::note_c_variable_linkage(
	VariableEntity* variable, const Type* type, const Scope* where, uint32_t location)
{
	CVariableLinkage* linkage = c_variable_linkage(variable->name);
	const bool file = where->kind == ScopeKind::Namespace;
	if (linkage == nullptr && file)
		return;
	const Type* known = linkage == nullptr ? variable->type : linkage->type;
	if (!conversions_.c_type_compatible(known, type))
		error(location, "conflicting declarations of a C object with linkage");
	const Type* composite = conversions_.c_composite_type(known, type);
	if (linkage != nullptr)
	{
		linkage->type = composite;
		linkage->file_declared = linkage->file_declared || file;
		return;
	}
	const NameEntry* entry = names_.find(variable->owner, variable->name);
	const bool file_declared = entry != nullptr && entry->value != nullptr && entry->value->entity == variable;
	c_variable_linkage_index_.set(variable->name, static_cast<uint32_t>(c_variable_linkages_.size()));
	c_variable_linkages_.push_back({ variable, composite, file_declared });
}

const Type* Analyzer::redeclare_variable(VariableEntity* variable, const Type* type, const Specifiers& specifiers,
	const DeclaratorInfo& info, const Scope* where, bool qualified, bool initialized, bool& definition,
	uint32_t location)
{
	// Dependent C++ block extern types are checked at substitution.
	if (!c_source_ && !CompatibleVariableTypes(variable->type, type) &&
		(where->kind != ScopeKind::Block || !specifiers.is_extern || template_depth_ == 0 ||
			(!dependent_type(variable->type) && !dependent_type(type))))
		error(location, "conflicting declaration of a variable");
	if (variable->is_thread_local != specifiers.is_thread_local)
		error(location, "declarations of a variable with different thread storage duration");
	if ((specifiers.is_static || (c_source_ && specifiers.is_constexpr)) && where->kind == ScopeKind::Namespace &&
		!variable->internal_linkage)
		error(location, "a static declaration of a variable declared with external linkage");
	if (where->kind == ScopeKind::Namespace && !qualified && variable->c_linkage != c_language_)
		agree_language_linkage(variable->c_linkage, location);
	if (definition && variable->defined)
	{
		if (!c_source_ || where->kind != ScopeKind::Namespace || (initialized && !variable->c_tentative))
			error(location, "redefinition of a variable");
		if (!initialized)
			definition = false;
	}
	if (c_source_)
	{
		// A C block extern can refine its own binding without changing
		// the type of the binding in the enclosing file scope.
		if (variable->owner == where)
			variable->type = type;
	}
	else if (variable->type->kind == TypeKind::Array && !variable->type->has_array_bound())
		variable->type = type;
	else if (type->kind == TypeKind::Array && !type->has_array_bound() && variable->type->kind == TypeKind::Array)
		type = variable->type;
	if (info.asm_label != nullptr && graph_.asm_label(variable) == nullptr)
		graph_.set_asm_label(variable, info.asm_label);
	return type;
}

bool Analyzer::defer_c_tentative_definition(VariableEntity* variable, uint32_t location)
{
	if (!IncompleteCTentativeType(variable->type))
		return false;
	if (variable->internal_linkage &&
		(positions_ == nullptr ||
			!positions_->allow_gnu_c_extension(
				location, "a tentative definition with internal linkage has incomplete type")))
		error(location, "a tentative definition with internal linkage has incomplete type");
	c_tentative_definitions_.push_back({ variable, location });
	return true;
}

void Analyzer::finish_c_tentative_definitions()
{
	for (const TentativeDefinition& entry : c_tentative_definitions_)
	{
		VariableEntity* variable = entry.variable;
		const Type* type = variable->type;
		if (!variable->c_tentative || !IncompleteCTentativeType(type))
			continue;
		if (type->kind != TypeKind::Array)
			error(
				entry.location, "a tentative definition still has incomplete type at the end of the translation unit");
		// 6.9.2: an external tentative array still lacking a bound at
		// the end of the translation unit defines one zeroed element.
		variable->type = types_.array(type->element, 1);
	}
}

static const syntax::BracedInitList* WrittenInitializerList(const syntax::Initializer* initializer)
{
	if (initializer == nullptr ||
		(initializer->kind != syntax::InitializerKind::Assign && initializer->kind != syntax::InitializerKind::Braced))
		return nullptr;
	const syntax::Expr* expression = initializer->expression;
	return expression->kind == syntax::ExprKind::BracedInit ? static_cast<const syntax::BracedInitList*>(expression)
															: nullptr;
}

bool Analyzer::check_variable_object(const Specifiers& specifiers, const Type* type, Scope* where,
	const syntax::Initializer* initializer, bool member, bool definition, bool typed_initialization, uint32_t location)
{
	// A braced list's initialization completes an omitted bound (8.5.1p4).
	const bool runtime_array = type->runtime_array();
	const bool bound_from_list = typed_initialization && type->kind == TypeKind::Array && !runtime_array &&
		!type->has_array_bound() && WrittenInitializerList(initializer) != nullptr;
	if (runtime_array)
	{
		if (where->kind != ScopeKind::Block || specifiers.is_static || specifiers.is_extern ||
			specifiers.is_thread_local)
			error(location, "a variable-length array requires automatic storage");
		if (initializer != nullptr)
		{
			const syntax::BracedInitList* list = WrittenInitializerList(initializer);
			if (!c23_ || list == nullptr || !list->elements.empty())
				error(initializer->location, "a variable-length array initializer must be empty and requires C23");
		}
	}
	if (type->c_variably_modified && (where->kind != ScopeKind::Block || specifiers.is_extern || member))
		error(location, "a variably modified object must be declared without linkage at block scope");
	if (member || definition)
	{
		// An array's bound may depend on template parameters (known in the
		// instantiations).
		const Type* object = bound_from_list ? type->element : type;
		while (object->kind == TypeKind::Array &&
			(object->has_array_bound() || object->owner != nullptr || object->runtime_array() || member))
			object = object->element;
		if ((object->kind == TypeKind::Array && !specifiers.is_static) || (c_source_ && IncompleteCEnum(object)) ||
			(object->unqualified->kind == TypeKind::Class && template_depth_ == 0 &&
				!require_complete(static_cast<ClassEntity*>(object->unqualified->entity))))
			error(location, "variable of incomplete type");
		if (semantic() && template_depth_ == 0)
			check_abstract_object(object, location);
	}
	return bound_from_list;
}

bool Analyzer::typed_initializer(
	VariableEntity* variable, const Type* type, const syntax::Initializer* initializer, Scope* scope, uint32_t location)
{
	// False when a hosted wrapper's reserved builtin call stopped the typing
	// (see define_function).
	if (deferring_reserved_ == 0)
	{
		initialize_variable(variable, type, initializer, scope, location);
		return true;
	}
	if (deferred_reserved_call())
		return false;
	const uint32_t unevaluated = unevaluated_;
	initialize_variable(variable, type, initializer, scope, location);
	if (!deferred_reserved_call())
		return true;
	consume_deferred_call();
	unevaluated_ = unevaluated;
	if (body_ != nullptr && body_->function != nullptr)
		body_->function->unanalyzed_body = true;
	return false;
}

void Analyzer::check_variable_specifiers(const Specifiers& specifiers, const Type* type, const Scope* where,
	bool qualified, bool member, bool definition, bool initialized, uint32_t location)
{
	// 9.5p2: a union's non-static data member cannot have reference type.
	// Static references and references in ordinary classes remain valid.
	if (member && !qualified && type->is_reference() &&
		static_cast<const ClassEntity*>(where->entity)->key == TokenKind::KW_UNION)
		error(location, "a union data member cannot have reference type");
	if (specifiers.is_static && where->kind == ScopeKind::Class)
	{
		// 9.8p3,p4: a local class, including one nested in another local
		// class, has no static data members. Follow its declaration owner,
		// not the active function that may instantiate a nonlocal class.
		for (const Scope* owner = where->entity->owner; owner != nullptr && owner->kind != ScopeKind::Namespace;
			owner = owner->parent)
			if (owner->kind == ScopeKind::Block || owner->kind == ScopeKind::Function)
				error(location, "static data member of a local class");
	}
	// 7.1.1p10: mutable applies to a non-static data member that is
	// neither declared const nor a reference.
	if (specifiers.is_mutable)
	{
		const Type* object = type;
		while (object->kind == TypeKind::Array)
			object = object->element;
		if (!member || (object->cv & kConst) != 0 || type->is_reference())
			error(location, "mutable on a variable that is no non-const, non-reference data member");
	}
	// 8.5p5: a block-scope declaration of a variable with linkage (extern)
	// has no initializer.
	if (specifiers.is_extern && initialized && where->kind == ScopeKind::Block)
		error(location, "an initializer on a block-scope extern declaration");
	// 8.3.2p5: a reference definition outside a class needs an initializer.
	// A single linkage declaration is extern as well (7.5p7), already
	// accounted for by the computed definition state.
	if (type->is_reference() && !initialized && definition && where->kind != ScopeKind::Class)
		error(location, "reference declared without an initializer");
	// 7.1.5p1: constexpr applies to a variable's definition (`extern
	// constexpr int n;` is none) or a static data member's declaration,
	// not to a non-static data member; 9.4.2p3: a static data member
	// declared constexpr in its class has a brace-or-equal-initializer.
	if (specifiers.is_constexpr)
	{
		if (c_source_ && !initialized)
			error(location, "a C constexpr object requires an initializer");
		const bool in_class = where->kind == ScopeKind::Class && !qualified;
		if (in_class && member)
			error(location, "a constexpr non-static data member");
		else if (in_class && !initialized)
			error(location, "a constexpr static data member declared without an initializer");
		else if (!in_class && !definition)
			error(location, "a constexpr variable declaration that is not a definition");
	}
}

VariableEntity* Analyzer::earlier_variable(const Specifiers& specifiers, const DeclaredName& name, Scope* where,
	bool qualified, bool initialized, bool& definition, uint32_t location, const Binding* c_visible)
{
	// The variable an earlier declaration of the name declared: the member
	// a qualified definition names (an explicit specialization's own, which
	// may not be a definition), the scope's variable, or, for a block-scope
	// extern declaration, the enclosing namespace's (3.5p6).
	VariableEntity* variable = nullptr;
	if (qualified)
	{
		const LookupResult previous = names_.qualified(where, name.key, LookupFilter::Ordinary);
		if (!previous.found() || previous.binding->kind != BindingKind::Variable)
			error(location, "qualified definition does not match a declaration");
		// 7.1.1p1, 9.4.2p2: `static` only in the member's declaration in
		// its class, not on its definition (GCC, Clang).
		if (specifiers.is_static && where->kind == ScopeKind::Class)
			error(location, "static on a static data member's definition outside its class");
		variable = static_cast<VariableEntity*>(previous.binding->entity);
		// 9.2p1, 9.4.2p2: only a static data member is defined outside its
		// class (checked at the declaration, used or not).
		if (variable->member)
			error(location, "an out-of-class definition names a non-static data member");
		if (explicit_specialization_ && instance_class(where))
			definition = explicit_variable_specialization(variable, initialized, location);
	}
	else if (explicit_specialization_)
		error(location, "an explicit specialization of a variable is not supported");
	else if (const NameEntry* entry = names_.find(where, name.key))
	{
		if (entry->value != nullptr)
		{
			if (entry->value->kind != BindingKind::Variable || where->kind == ScopeKind::Class)
				error(location, "redeclaration of a name in the same scope");
			variable = static_cast<VariableEntity*>(entry->value->entity);
			// 3.5p6: a block extern can denote a namespace definition;
			// that entity need not itself have been declared extern first.
			if (where->kind != ScopeKind::Namespace &&
				(!specifiers.is_extern ||
					!((variable->owner == where && variable->is_extern) ||
						variable->owner == enclosing_namespace(where))))
				error(location, "redeclaration of a name in the same scope");
		}
		// 14p5 makes a template name unique where the template is declared;
		// its injected-class-name is instead its own class's type (9p2).
		if (entry->type != nullptr &&
			(entry->type->kind != BindingKind::Type ||
				(IsClassTemplate(entry->type) && entry->type->entity != where->entity)))
			error(location, "variable name conflicts with an earlier declaration");
		if (entry->type != nullptr && entry->type->entity->kind == EntityKind::TemplateParameter)
			error(location, "variable name conflicts with a template parameter");
	}
	if (variable == nullptr && where->kind == ScopeKind::Block && specifiers.is_extern)
	{
		if (c_visible != nullptr && c_visible->kind == BindingKind::Variable)
		{
			auto* visible_variable = static_cast<VariableEntity*>(c_visible->entity);
			if (visible_variable->is_extern || visible_variable->owner->kind == ScopeKind::Namespace)
				return visible_variable;
		}
		// CWG1839/P1787R6: the declaration targets its enclosing namespace.
		// A corresponding declaration there denotes the same entity even
		// when a local name hides it during ordinary use-site lookup.
		const Scope* space = enclosing_namespace(where);
		if (const NameEntry* outer = names_.find(space, name.key))
		{
			if (outer->value != nullptr && outer->value->kind == BindingKind::Variable &&
				outer->value->entity->owner == space)
				variable = static_cast<VariableEntity*>(outer->value->entity);
		}
	}
	if (variable == nullptr && c_source_ &&
		(where->kind == ScopeKind::Namespace || (where->kind == ScopeKind::Block && specifiers.is_extern)))
		if (const CVariableLinkage* linkage = c_variable_linkage(name.key))
			variable = linkage->variable;
	return variable;
}

VariableEntity* Analyzer::new_variable(const Specifiers& specifiers, const char* asm_label, const DeclaredName& name,
	Scope* where, const Type* type, bool is_extern, bool member, bool initialized, uint32_t location,
	bool structured_binding)
{
	// A variable's first declaration: its storage, linkage (3.5p3-p4) and
	// language linkage (7.5p1), a data member's place in its class; a
	// tuple-like structured binding's reference variable (11.5p3) records
	// its binding facts too.
	const bool c_block_extern = c_source_ && is_extern && where->kind == ScopeKind::Block;
	Scope* owner = c_block_extern ? enclosing_namespace(where) : where;
	VariableEntity* variable = structured_binding
		? new_entity<BindingEntity>(EntityKind::Variable, name.key, where, type)
		: new_entity<VariableEntity>(EntityKind::Variable, name.key, owner, type);
	variable->structured_binding = structured_binding;
	if (asm_label != nullptr)
	{
		const auto architecture = target_model::describe(types_.target()).architecture;
		const bool arm = architecture == target_model::Architecture::AArch64;
		if (specifiers.is_register && where->kind == ScopeKind::Block &&
			(architecture == target_model::Architecture::X86_64 || arm))
		{
			asm_model::Register reg;
			const bool valid = arm ? assembly::parse_aarch64_register(asm_label, std::strlen(asm_label), reg)
								   : assembly::parse_register(asm_label, std::strlen(asm_label), reg);
			if (!valid || reg.bank != asm_model::RegisterBank::Gpr ||
				(arm ? reg.number == 29 || reg.number > 30 : reg.number >= 16) || reg.offset != 0)
				error(location,
					arm ? "invalid AArch64 general register for a local assembly operand"
						: "invalid x86-64 general register for a local assembly operand");
			variable->asm_gpr = reg.number + 1;
		}
		else
			graph_.set_asm_label(variable, asm_label);
	}
	variable->is_extern = is_extern;
	variable->is_static = specifiers.is_static;
	variable->c_register_storage = c_source_ && specifiers.is_register;
	if (variable->c_register_storage && where->kind == ScopeKind::Namespace)
	{
		const auto architecture = target_model::describe(types_.target()).architecture;
		const char* reg = asm_label != nullptr && asm_label[0] == '%' ? asm_label + 1 : asm_label;
		const bool stack = reg != nullptr &&
			((architecture == target_model::Architecture::X86_64 && std::strcmp(reg, "rsp") == 0) ||
				(architecture == target_model::Architecture::I386 && std::strcmp(reg, "esp") == 0) ||
				(architecture == target_model::Architecture::AArch64 && std::strcmp(reg, "sp") == 0));
		IntegralKind kind;
		if (!stack || initialized || (type->cv & kAtomic) != 0 ||
			(!type->is_reference() && type->kind != TypeKind::Pointer &&
				(!IntegralKindOf(type, kind) ||
					kind.bits != target_model::data_layout(types_.target()).pointer_bytes * 8)))
			error(location, "file-scope register variables require an uninitialized native stack pointer type");
		const char* message = "a file-scope register declaration is a GNU C extension";
		if (!c_explicit_extension_ && positions_ != nullptr && !positions_->allow_gnu_c_extension(location, message))
			error(location, message);
		variable->c_stack_pointer = true;
	}
	variable->member = member;
	variable->is_thread_local = specifiers.is_thread_local;
	variable->is_inline = hosted_ &&
		(specifiers.is_inline ||
			(cxx17_ && specifiers.is_constexpr && where->kind == ScopeKind::Class && specifiers.is_static)) &&
		(where->kind == ScopeKind::Namespace || (where->kind == ScopeKind::Class && specifiers.is_static));
	// A block-scope one of static or thread storage duration numbered
	// among its function's of its name (apart from its classes, as Clang
	// numbers them; Itanium 5.1.7).
	if (where->kind == ScopeKind::Block && body_ != nullptr && (specifiers.is_static || specifiers.is_thread_local) &&
		name.key != nullptr)
	{
		if (const uint16_t earlier = local_number(&name.key->length))
			graph_.local_discriminators.set(variable, earlier);
	}
	if (where->kind == ScopeKind::Namespace)
	{
		// 3.5p3-p4: static, or const and not extern, or a member of an
		// unnamed namespace; 7.5p1: a namespace-scope name's language
		// linkage.
		const Type* object = type;
		while (object->kind == TypeKind::Array)
			object = object->element;
		// A C-linkage one of an unnamed namespace is external (7.5p6, as
		// for functions; Clang's reading).
		variable->internal_linkage = specifiers.is_static || (c_source_ && specifiers.is_constexpr) ||
			(static_cast<const NamespaceEntity*>(where->entity)->internal && !c_language_) ||
			(!c_source_ && (object->cv & kConst) != 0 && !is_extern && !type->is_reference() && !variable->is_inline);
		variable->c_linkage = c_language_;
		agree_block_linkage(variable, variable->c_linkage, variable->internal_linkage, location);
	}
	else if (where->kind == ScopeKind::Block && is_extern)
	{
		variable->c_linkage = c_block_extern;
		agree_block_linkage(variable, c_language_, false, location);
		note_block_linkage(variable, where, c_language_);
	}
	if (member && where->entity != nullptr && where->entity->kind == EntityKind::Class)
	{
		ClassEntity* owner = static_cast<ClassEntity*>(where->entity);
		add_data_member(owner, variable, 0, false, location, specifiers.quiet_c_extensions);
		owner->non_pod = owner->non_pod || current_access_ != TokenKind::KW_PUBLIC || initialized ||
			type->is_reference();
		// C++14 permits default member initializers in an aggregate (N3653).
		owner->not_aggregate = owner->not_aggregate || current_access_ != TokenKind::KW_PUBLIC ||
			(initialized && !cxx14_);
		owner->members_initialized = owner->members_initialized || initialized;
	}
	return variable;
}

void Analyzer::add_data_member(
	ClassEntity* entity, Entity* variable, uint64_t width, bool bit_field, uint32_t location, bool quiet_c_extensions)
{
	if (c_source_)
		check_c_record_member(entity, variable, location, quiet_c_extensions);
	DataMember* member = static_cast<DataMember*>(arena_.allocate(sizeof(DataMember), alignof(DataMember)));
	const Access access = current_access_ == TokenKind::KW_PRIVATE ? Access::Private
		: current_access_ == TokenKind::KW_PROTECTED               ? Access::Protected
																   : Access::Public;
	*member = DataMember{ variable, width, bit_field, access, false, false, 0, entity->member_count++, 0, nullptr };
	if (variable->kind == EntityKind::Variable)
		static_cast<VariableEntity*>(variable)->data_member = member;
	if (entity->last_member == nullptr)
		entity->members = member;
	else
		entity->last_member->next = member;
	entity->last_member = member;
}

void Analyzer::note_deleted_reason(FunctionEntity* function, const syntax::Initializer* initializer)
{
	if (!initializer || initializer->kind != syntax::InitializerKind::Delete || !initializer->expression)
		return;
	const auto* literal = initializer->expression->kind == syntax::ExprKind::Literal
		? static_cast<const syntax::LiteralExpr*>(initializer->expression) : nullptr;
	StringLiteralFacts facts{};
	std::vector<uint64_t> units;
	// C++ syntax keeps the proven string spelling, not the C-only
	// decoded token payload. Decode the actual ordinary reason once here.
	if (!function->deleted || cxx_edition_ < 26 || !literal ||
		!StringLiteralUnits(literal->spelling, facts, units) ||
		facts.element != FundamentalType::Char || facts.numeric_escapes || facts.suffix_length || units.empty())
		error(initializer->location, "invalid deleted function reason");
	// Materialize once, at the declaration. Preserve ordinary UTF-8 bytes
	// but escape controls so a reason cannot inject new diagnostic lines
	// or truncate the arena C-string.
	std::string message = "use of a deleted function: ";
	const char hex[] = "0123456789abcdef";
	for (size_t i = 0; i + 1 < units.size(); ++i)
	{
		const unsigned char c = static_cast<unsigned char>(units[i]);
		if (c < 32 || c == 127)
		{
			message += "\\x";
			message += hex[c >> 4];
			message += hex[c & 15];
		}
		else
			message += static_cast<char>(c);
	}
	function->deletion_diagnostic = copy_label(message.data(), message.size());
	++graph_.deleted_reason_declarations;
}

void Analyzer::note_user_provided(const FunctionEntity* function, const syntax::Initializer* initializer)
{
	// A constructor, destructor or copy assignment operator declared in its
	// class without `= default` or `= delete` is user-provided (8.4.2p4),
	// which makes the class no POD for the purpose of layout. A copy
	// assignment operator is a non-template operator= of one parameter of
	// type X, X&, const X&, volatile X& or const volatile X& (12.8p17).
	const Scope* owner = function->owner;
	if (owner->kind != ScopeKind::Class)
		return;
	ClassEntity* entity = static_cast<ClassEntity*>(owner->entity);
	// C++20 excludes any user-declared constructor, even one first
	// defaulted or deleted. Earlier editions exclude explicit constructors
	// (CWG1518) and the user-provided constructors handled below.
	entity->not_aggregate = entity->not_aggregate || (function->constructor && (cxx20_ || function->is_explicit));
	if (initializer != nullptr &&
		(initializer->kind == syntax::InitializerKind::Default || initializer->kind == syntax::InitializerKind::Delete))
		return;
	bool special = function->constructor || function->name == destructor_key_;
	if (function->name == assign_key_ && !function->templated)
	{
		const Type* type = function->type;
		if (type->param_count == 1 && !type->variadic)
		{
			const Type* parameter = type->params[0];
			if (parameter->is_reference())
				parameter = parameter->element;
			special = parameter->unqualified == entity->type;
		}
	}
	entity->non_pod = entity->non_pod || special;
	entity->not_aggregate = entity->not_aggregate || function->constructor;
}

FunctionEntity* Analyzer::c_redeclared_function(FunctionEntity* previous, const Identifier* name, Scope* where,
	const DeclaratorInfo& info, bool definition, uint32_t location)
{
	if (!c_source_ || where->kind == ScopeKind::Class)
		return previous;
	const Type* type = info.type;
	if (type->c_variably_modified)
		error(location, "a C function with linkage cannot have variably modified type");
	if (info.overloadable && type->c_unprototyped())
		error(location, "an overloadable function requires a prototype");
	const NameEntry* entry = names_.find(where, name);
	if (entry == nullptr || entry->functions == nullptr)
		return previous;
	FunctionEntity* earlier = static_cast<FunctionEntity*>(entry->functions->binding->entity);
	if (info.overloadable || earlier->overloadable || entry->functions->next != nullptr)
	{
		if (previous != nullptr && previous->overloadable != info.overloadable)
			error(location, "redeclarations must agree on the overloadable attribute");
		if (previous == nullptr && !info.overloadable)
		{
			// Only the first distinct unmarked declaration can succeed.
			for (const FunctionList* node = entry->functions; node != nullptr; node = node->next)
				if (!static_cast<const FunctionEntity*>(node->binding->entity)->overloadable)
					error(location, "at most one overload may omit the overloadable attribute");
		}
		return previous;
	}
	if (definition && earlier->builtin != BuiltinFunction::None &&
		!conversions_.c_function_compatible(earlier->type, type))
	{
		// A hosted C header can supply its own implementation of a reserved
		// builtin. Subsequent lookup uses its ordinary declaration.
		const_cast<Binding*>(entry->functions->binding)->invisible = true;
		return nullptr;
	}
	if (!conversions_.c_function_compatible(earlier->type, type) ||
		(definition && type->c_unprototyped() && type->param_count == 0 && earlier->type->param_count != 0))
		error(location, "conflicting C function declarations");
	return earlier;
}

void Analyzer::check_function_qualifiers(
	const Scope* where, const Identifier* key, const Type* type, const Specifiers& specifiers, uint32_t location)
{
	if (c_source_ && specifiers.is_register)
		error(location, "register storage on a function declaration");
	if (specifiers.c_auto_storage)
		error(location, "auto on a C function declaration");
	if (c_source_ && specifiers.is_constexpr)
		error(location, "constexpr requires an object definition in C");
	// 8.3.5p6, 12.1p4, 12.4p2: a ref-qualifier only on a non-static member
	// function other than a constructor or destructor.
	if (type->ref != RefQualifier::None &&
		(where->kind != ScopeKind::Class || specifiers.is_static || key == constructor_key_ || key == destructor_key_))
		error(location, "a ref-qualifier on a function that is not a non-static member function");
	// 8.3.5p6, 9.4.1p2, 12.1p4, 12.4p2: likewise a cv-qualifier-seq.
	if (type->function_cv != 0 &&
		(where->kind != ScopeKind::Class || specifiers.is_static || key == constructor_key_ || key == destructor_key_))
		error(location, "a cv-qualifier on a function that is not a non-static member function");
}

Binding* Analyzer::declare_function(const Specifiers& specifiers, const DeclaratorInfo& info, Scope* scope,
	bool definition, uint32_t location, bool deleted)
{
	if (specifiers.is_constinit)
		error(location, "__constinit on a function declaration");
	if (specifiers.is_consteval && info.name != nullptr &&
		(info.name->last().kind == syntax::NameComponentKind::Destructor ||
			(info.name->last().kind == syntax::NameComponentKind::Operator &&
				(info.name->last().op == TokenKind::KW_NEW || info.name->last().op == TokenKind::KW_DELETE))))
		error(location, "a destructor or allocation function cannot be consteval");
	if (c_source_ && info.parameters != nullptr && info.parameters->c_identifier_list && !definition)
		error(location, "C identifier-list parameters require a function definition");
	// 7.1.2p6: explicit is confined to constructor/conversion declarations
	// inside their own class definition, including no friend declaration.
	if (specifiers.is_explicit)
	{
		Scope* home = declaration_scope(scope);
		if (info.qualifier != nullptr || specifiers.is_friend || home->kind != ScopeKind::Class ||
			(info.name->last().kind != syntax::NameComponentKind::Conversion &&
				declared_name(*info.name, home).key != constructor_key_))
			error(location, "explicit requires a constructor or conversion declaration inside its class");
	}
	// 7.1.5p8 (C++11): a constexpr non-static member function other than a
	// constructor is const (not under -std=c++14, see set_cxx14).
	if (specifiers.is_constexpr && !cxx14_ && !specifiers.is_static && !specifiers.is_friend &&
		info.type->kind == TypeKind::Function && (info.type->function_cv & kConst) == 0)
	{
		Scope* owner = info.qualifier != nullptr ? info.qualifier : declaration_scope(scope);
		const syntax::NameComponentKind kind = info.name->last().kind;
		const Identifier* key = owner->kind == ScopeKind::Class ? declared_name(*info.name, owner).key : nullptr;
		if (key != nullptr && kind != syntax::NameComponentKind::Destructor && key != constructor_key_)
		{
			DeclaratorInfo adjusted = info;
			adjusted.type = types_.function(info.type->element, info.type->params, info.type->param_count,
				info.type->variadic, static_cast<uint8_t>(info.type->function_cv | kConst), info.type->ref);
			// An out-of-class definition redeclares the member its class
			// declared: a static one keeps its type.
			const FunctionList* declared = info.qualifier != nullptr
				? names_.overload(info.qualifier, key, signature_of(adjusted.type))
				: nullptr;
			if (info.qualifier == nullptr ||
				(declared != nullptr && !static_cast<const FunctionEntity*>(declared->binding->entity)->is_static))
				return declare_function(specifiers, adjusted, scope, definition, location, deleted);
		}
	}
	// 14.7.3p5: `template<>` before the template-head of a member of an
	// explicitly specialized member class template (a templated class of
	// the specialization) introduces an ordinary member definition of it.
	if (explicit_specialization_ && info.qualifier != nullptr && templated_class(info.qualifier) &&
		scope->kind == ScopeKind::TemplateParameters && scope == template_scope_)
		explicit_specialization_ = false;
	if (explicit_specialization_ && !specifiers.is_friend && scope->kind == ScopeKind::TemplateParameters &&
		scope == template_scope_ && !template_entities_.empty())
		return member_template_specialization(info, scope, definition, location);
	if (explicit_specialization_ && !specifiers.is_friend)
		return explicit_function_specialization(specifiers, info, scope, definition, location, deleted);
	// C++20 [temp.friend]: a non-template friend with a trailing
	// requires-clause must be a definition. Being a member of an
	// enclosing class template does not make the friend a function
	// template; an actual (including abbreviated) template has its own
	// parameter scope here. An explicitly deleted definition counts.
	if (cxx20_ && specifiers.is_friend && !definition && !deleted &&
		!(scope->kind == ScopeKind::TemplateParameters && scope == template_scope_) &&
		syntax::RequiresClause(info.function_suffix) != nullptr)
		error(location, "a constrained non-template friend must be a definition");
	// [temp.friend]: a constrained friend function template which
	// depends on an enclosing template parameter must also be defined.
	// Check the three written constraint forms for direct parameter
	// names (including sizeof... operands) and named aliases/parameters
	// with proven enclosing parameter types. General dependence on the friend's own parameters
	// and unclassified expression/value dependencies are distinct.
	if (cxx20_ && specifiers.is_friend && !definition && !deleted &&
		scope->kind == ScopeKind::TemplateParameters && scope == template_scope_ && template_list_ != nullptr)
	{
		const auto outer_use = [&](const syntax::Expr* expr, Scope* lookup) {
			if (expr == nullptr)
				return false;
			OuterFriendParameterNames names(names_, arena_, lookup, scope);
			syntax::SyntaxCloner cloner(arena_, true, &names);
			std::vector<const Identifier*> direct, nested;
			cloner.collect_packs(expr, direct, &nested);
			return names.found();
		};
		bool outer = outer_use(current_template_constraint(), scope);
		if (const syntax::Expr* trailing = syntax::RequiresClause(info.function_suffix);
			!outer && trailing != nullptr)
			outer = outer_use(trailing, constraint_prototype(info));
		for (uint32_t i = 0; !outer && i < template_list_->parameters.size; ++i)
		{
			const syntax::Name* constraint = syntax::TypeParameterConstraint(*template_list_->parameters[i]);
			if (constraint == nullptr)
				continue;
			syntax::IdExpr reference = {};
			reference.kind = syntax::ExprKind::Concept;
			reference.location = constraint->location;
			reference.name = const_cast<syntax::Name*>(constraint);
			NameLookup::ParameterPrefix visible(names_, scope, scope, i);
			outer = outer_use(&reference, scope);
		}
		if (outer)
			error(location, "a friend function template constrained by an enclosing parameter must be a definition");
	}
	// 8.3.6p4 (CWG136): a friend supplying defaults is a definition.
	if (specifiers.is_friend && info.parameters != nullptr && info.parameters->has_defaults && !definition && !deleted)
		error(location, "a friend supplying defaults must be a definition");
	// 14.1p9: the same requirement applies to default template arguments.
	if (specifiers.is_friend && scope == template_scope_ && template_list_ != nullptr && !definition && !deleted)
		for (const syntax::TemplateParameter* parameter : template_list_->parameters)
			if (parameter->default_type != nullptr || parameter->default_value != nullptr)
				error(location, "a friend template supplying defaults must be a definition");
	// 14.5.4p9: a friend declaration naming a function template's
	// specialization has no default arguments and is not inline.
	if (specifiers.is_friend && info.name->last().has_arguments &&
		(specifiers.is_inline || HasDefaultArgument(info.parameters)))
		error(location, "a default argument or inline in a friend declaration of a specialization");
	Scope* where = declaration_scope(scope);
	Scope* print = scope;
	if (c_source_ && where->kind == ScopeKind::Block && specifiers.is_static)
		error(location, "a block-scope C function declaration cannot be static");
	const bool qualified = info.qualifier != nullptr;
	bool invisible = false;
	bool pattern_friend = false;
	ClassEntity* befriending = nullptr;
	Scope* friend_block = specifiers.is_friend ? LocalFriendBlock(where) : nullptr;
	// 11.3p6: a friend definition has an unqualified name and belongs to
	// a non-local class. Check before the qualified-friend dispatch too.
	if (specifiers.is_friend && (definition || deleted) && (qualified || friend_block != nullptr))
		error(location, "a friend definition requires an unqualified name in a non-local class");
	if (qualified && specifiers.is_friend)
		return qualified_friend(specifiers, info, scope, location);
	if (qualified)
		print = where = declarator_target(*info.name, info.qualifier, scope, location);
	else if (specifiers.is_friend)
	{
		// A non-local class's friend may introduce a hidden namespace
		// function (7.3.1.2p3). A local class's unqualified friend must
		// correspond to a declaration in its innermost block (CWG138).
		if (where->kind != ScopeKind::Class)
			error(location, "friend declaration outside a class");
		if (info.name->last().has_arguments)
			return friend_specialization(info, scope, location);
		befriending = static_cast<ClassEntity*>(where->entity);
		// 14.6.5p1, 14.5.4p4: a templated class's friend is declared (and
		// one defined there, defined) by each instantiation of the class;
		// the template's own declaration is only their pattern, which
		// neither redeclares nor is found as the namespace's function.
		pattern_friend = templated_class(where);
		print = where = friend_block != nullptr ? friend_block : enclosing_namespace(where);
		invisible = true;
	}
	// 7.1.1p1, 9.4: `static` only in a member's declaration in its class,
	// not on its definition outside it (GCC, Clang).
	if (qualified && specifiers.is_static && where->kind == ScopeKind::Class)
		error(location, "static on a member function's declaration outside its class");
	const DeclaredName name = declared_name(*info.name, where);
    if((where==graph_.global||c_language_||where->kind==ScopeKind::Block)&&
       native_import_names_.find(name.key)!=PointerMap::kMissing)
        error(location,"native module imported function may not be redeclared or defined in this translation unit");

	// 14.6.1p6 (a friend's name belongs to its namespace, outside the
	// template parameters' scope).
	if (!qualified && !specifiers.is_friend)
		check_template_parameter_name(scope, name.key, location);
	// 12.3.2p1: a conversion function has no return type.
	if (name.kind == syntax::NameComponentKind::Conversion && specifiers.type != nullptr)
		error(location, "a conversion function with a return type");
	if (qualified)
		implicit_members_for(where, name.key);
	// A member of a templated class defined out of it uses its class's
	// template parameters (14.5.1.1); another declaration under a template
	// declaration's parameter list declares a function template.
	// A member template defined out of its class template has a template
	// parameter list beyond its enclosing class templates' (14.5.2p1): a
	// function template of the templated class.
	const bool pattern_member = qualified && templated_class(info.qualifier) &&
		!MemberTemplateLists(info.qualifier, scope);
	const bool templated = scope->kind == ScopeKind::TemplateParameters && scope == template_scope_ && !pattern_member;
	// 14.5.3p5: a parameter pack is named only in the pattern of a pack
	// expansion. This applies to outer class-template packs too, not only
	// the function's own template parameters. Nested parameter expansions
	// consume their own packs; an ordinary parameter or return type does not.
	if (dependent_type(info.type))
	{
		PackList packs;
		for (uint32_t i = 0; i < info.type->param_count && packs.empty(); ++i)
		{
			const Type* parameter = info.type->params[i];
			if (parameter->kind != TypeKind::Expansion && dependent_type(parameter))
				unexpanded_packs(parameter, kAnyDepth, packs, nullptr, false);
		}
		if (packs.empty() && info.type->element != nullptr && dependent_type(info.type->element))
			unexpanded_packs(info.type->element, kAnyDepth, packs, nullptr, false);
		if (!packs.empty())
			error(location, "a function declaration names a parameter pack it does not expand");
	}
	// 7.1.2p5, 9.2p8, 14.5.2p3: virtual modifiers require an ordinary
	// member declaration. An ordinary member of a class template is not
	// itself a function template; its overriding is still checked later.
	if ((specifiers.is_virtual || info.virt_suffix != nullptr) &&
		(templated || where->kind != ScopeKind::Class || qualified || specifiers.is_friend))
		error(location, "virtual specifiers require a non-template member declaration");
	// 14.5.2p2: a destructor is not a member template.
	if (templated && name.key == destructor_key_)
		error(location, "a destructor declared as a template");
	// Conversion functions share one lookup key, but the conversion type is
	// part of each one's name (12.3.2p1: `operator int` and `operator long`
	// are different functions), so it stays in the signature, as a function
	// template's return type does in its (1.3.18).
	const Type* signature = templated || name.kind == syntax::NameComponentKind::Conversion ? declared_type(info.type)
																							: signature_of(info.type);
	FunctionEntity* function = pattern_friend ? nullptr
											  : earlier_function(name, where, signature, templated, invisible, info);
	if (qualified && function != nullptr)
		print = where = function->owner;
	function = c_redeclared_function(function, name.key, where, info, definition, location);
	if (c_language_ && !info.overloadable && !templated && (!specifiers.is_static || c_source_) &&
		where->kind == ScopeKind::Namespace)
	{
		const uint32_t index = c_function_index_.find(name.key);
		if (index != PointerMap::kMissing)
		{
			FunctionEntity* earlier = c_functions_[index];
			if ((signature_of(earlier->type) != signature &&
					!(c_source_ &&
						(function == earlier || conversions_.c_function_compatible(earlier->type, info.type)))) ||
				(function != nullptr && function != earlier))
				error(location, "conflicting declaration of a C-linkage function");
			function = earlier;
		}
	}
	if (friend_block != nullptr && specifiers.is_friend && function == nullptr)
		error(location, "a local class's friend names no function declared in its innermost block");
	bool first = false;
	check_function_qualifiers(where, name.key, info.type->canonical, specifiers, location);
	if (function == nullptr && where->kind == ScopeKind::Class && !templated)
		check_member_overload(where, name.key, info.type, specifiers.is_static, location);
	if (where == graph_.global && !templated && !c_freestanding_ && name.key != nullptr && name.key->length == 4 &&
		std::memcmp(name.key->spelling, "main", 4) == 0)
		check_main(specifiers, info.type, definition, location);
	if (function != nullptr)
	{
		if (c_source_ && where->kind == ScopeKind::Namespace && !c_function_linkages_.empty())
			note_c_function_linkage(function, info.type, definition, location);
		redeclare_function(function, specifiers, info, scope, where, definition, deleted,
			template_depth_ == 0 || pattern_member || templated, location);
	}
	else
	{
		function = new_function(specifiers, info, name, scope, where, signature, templated, location);
		first = true;
	}
	if (c_source_ && where->kind == ScopeKind::Block)
		note_c_function_linkage(function, info.type, false, location);
	if (function->c_linkage && !function->overloadable && !function->internal_linkage &&
		c_function_index_.find(name.key) == PointerMap::kMissing)
	{
		c_function_index_.set(name.key, static_cast<uint32_t>(c_functions_.size()));
		c_functions_.push_back(c_source_ && function->denotes != nullptr ? function->denotes : function);
	}
	// 8.3.6p6: a class template member's default arguments are given on
	// its declaration in the class; 8.3.6p4: only a non-template function's
	// later declarations may add some.
	if ((pattern_member || (templated && !first)) && HasDefaultArgument(info.parameters))
		error(location,
			pattern_member ? "a default argument added outside the class template"
						   : "a default argument added by a later declaration of a function template");
	if (templated && first)
	{
		// A function template's head's shape keys its redeclarations.
		TemplateHead* head = template_head(*template_list_, template_scope_, template_entities_);
		head->shape = template_shape(head->parameters, head->count);
		function_template_facts(function)->head = head;
		for (const syntax::FunctionQualifier& qualifier : info.function_suffix != nullptr
				? info.function_suffix->qualifiers
				: syntax::Slice<syntax::FunctionQualifier>())
			function->templ->trailing_result = function->templ->trailing_result ||
				qualifier.kind == syntax::FunctionQualifierKind::TrailingReturn;
	}
	else if (templated)
		merge_template_head(HeadOf(function), *template_list_, template_scope_, location);
	if (cxx20_)
		attach_function_constraint(function, info, befriending);
	const bool was_defined = function->defined;
	if (c_source_ && where->kind == ScopeKind::Namespace)
		note_c_inline_declaration(function, specifiers, definition, location);
	function->is_inline = function->is_inline || specifiers.is_inline || specifiers.is_constexpr;
	function->defined = function->defined || definition || deleted;
	function->deleted = function->deleted || deleted;
	if (semantic() && template_depth_ == 0 && !templated)
	{
		if (!first && definition)
			virtual_definition(function, location);
		virtual_declaration(function, specifiers, info, first, location);
		// C++14's 7.1.6.4p14: a function with a placeholder return type is
		// not virtual (nor overrides a virtual one).
		if (function->is_virtual && function->placeholder_result)
			error(location, "a virtual function with a placeholder return type");
		const Type* canonical = info.type->canonical;
		check_abstract_object(canonical->element, location);
		for (uint32_t i = 0; i < canonical->param_count; ++i)
			check_abstract_object(canonical->params[i], location);
	}
	if (befriending != nullptr)
		befriend_function(function, befriending);
	if (semantic() && (template_depth_ == 0 || templated))
		check_operator_declaration(function, location, info.parameters);
	Binding* binding = new_binding(BindingKind::Function, name.key, function, info.type);
	if (c_source_)
		binding->type = function->type;
	binding->label = name.label;
	binding->invisible = invisible;
	print_in(print, binding);
	if (pattern_friend)
		binding->declared_in = where;
	else
	{
		declare_in(where, binding);
		if (first && templated && where->using_members)
			index_member_template(where, binding);
	}
	// A friend no visible declaration declared is found through its
	// class only (3.4.2p4).
	if (invisible && befriending != nullptr && !pattern_friend)
		names_.befriend(befriending->scope, binding);
	if (semantic() && info.function_suffix != nullptr)
		declare_contracts(function, info, first);
	// A template's definition keeps its own parameter names and template
	// parameter scope (its instantiations use them).
	const bool keep_definition = was_defined && !definition && (templated || pattern_member);
	if (info.parameters != nullptr && !keep_definition)
		function->parameters = info.parameters;
	if ((templated && (first || definition)) || (pattern_member && definition))
		function->template_parameters = scope;
	if (semantic() && template_depth_ == 0 && info.parameters != nullptr)
	{
		// Typed now unless the declaration is a member's in its class (see
		// record_default_arguments): they name no local variable (8.3.6p7).
		const Scope* saved_defaults = default_argument_scope_;
		default_argument_scope_ = info.after;
		record_default_arguments(function, info.parameters, info.after);
		default_argument_scope_ = saved_defaults;
		if (!first)
			note_added_default_arguments(function, *info.parameters);
	}
	else if (semantic() && templated && info.parameters != nullptr)
		record_template_default_arguments(function, *info.parameters, scope);
	if (semantic() && template_depth_ != 0 && info.parameters != nullptr)
		default_argument_names(function, info.parameters, info.after);
	redeclared_ = !first;
	return binding;
}

void Analyzer::declare_contracts(FunctionEntity* function, const DeclaratorInfo& info, bool first)
{
	using K = syntax::FunctionQualifierKind;
	const auto& suffix = *info.function_suffix;
	uint32_t count = 0;
	bool pre = false, post = false;
	for (const syntax::FunctionQualifier& part : suffix.qualifiers)
	{
		if (part.kind != K::Precondition && part.kind != K::Postcondition)
			continue;
		++count;
		pre |= part.kind == K::Precondition;
		post |= part.kind == K::Postcondition;
	}
	if (!count)
		return;
	if (!first)
		error(info.location, "contract assertions require the first declaration");
	if (function->is_virtual && cxx_edition_ < 29)
		error(info.location, "contracts on virtual functions require C++29");
	const Type* type = function->type->canonical;
	if (template_depth_ || function->templated || function->constructor || function->destructor ||
		function->explicit_object || function->is_operator || function->is_constexpr ||
		function->placeholder_result || type->variadic || ClassOf(type->element) || !info.parameters)
		error(info.location, "unsupported contract declaration");
	// Use a separate parameter scope, so a later definition can rename
	// parameters without changing the meaning of the predicates.
	Scope* scope = new_scope(ScopeKind::Function, info.after, nullptr, function, function->label);
	for (uint32_t i = 0; i < type->param_count; ++i)
	{
		const Type* parameter = type->params[i];
		if (ClassOf(parameter) || parameter->is_reference())
			error(info.location, "contracts require scalar parameters");
		declare_parameter(scope, *info.parameters, i, types_.qualified(parameter, parameter->cv | kConst));
	}
	ContractAssertion* assertions = arena_.allocate_array<ContractAssertion>(count);
	uint32_t next = 0;
	BodyContext context = BodyContext();
	context.function = function;
	context.contract_predicate = true;
	context.enclosing = body_;
	if (function->has_implicit_object())
		context.this_type = types_.pointer(types_.qualified(function->owner->entity->type, type->function_cv | kConst));
	body_ = &context;
	for (const syntax::FunctionQualifier& part : suffix.qualifiers)
	{
		if (part.kind != K::Precondition && part.kind != K::Postcondition)
			continue;
		Scope* predicate_scope = scope;
		Entity* result = nullptr;
		if (part.virt)
		{
			if (IsVoid(type->element))
				error(part.location, "a postcondition result binding requires a non-void result");
			if (names_.find(scope, part.virt))
				error(part.location, "a result binding conflicts with a parameter");
			predicate_scope = new_scope(ScopeKind::Block, scope, nullptr, nullptr, nullptr);
			const auto* value = type->element->is_reference() ? type->element->element : type->element;
			const auto* observed = types_.qualified(value, value->cv | kConst);
			result = new_entity<Entity>(EntityKind::Parameter, part.virt, predicate_scope, observed);
			declare_in(predicate_scope, new_binding(BindingKind::Parameter, part.virt, result, observed));
		}
		const syntax::Expr& predicate = *part.noexcept_operand;
		if (typed_value(predicate, predicate_scope))
			convert_to_bool(predicate);
		assertions[next++] = ContractAssertion{ &predicate, result, part.kind == K::Postcondition };
	}
	body_ = context.enclosing;
	FunctionContracts* contracts = arena_.allocate_array<FunctionContracts>(1);
	*contracts = FunctionContracts{ scope, assertions, count, pre, post };
	function->contracts = contracts;
}

void Analyzer::note_c_inline_declaration(
	FunctionEntity* function, const Specifiers& specifiers, bool definition, uint32_t location)
{
	if (definition)
		function->c_extern_inline_definition = specifiers.is_inline && specifiers.is_extern;
	if (c_before_c99_)
	{
		// GNU89 inline semantics depend on the definition's storage class.
		// An extern inline body supplies an inlining candidate for calls
		// while the named symbol comes from another translation unit.
		if (definition)
			function->c_external_definition = !specifiers.is_inline || !specifiers.is_extern;
		return;
	}
	if (specifiers.is_extern || !specifiers.is_inline)
		function->c_external_definition = true;
	if (specifiers.is_inline && !function->is_inline && !function->defined && !definition &&
		!function->internal_linkage)
		c_function_constraints_.push_back({ function, location, true,
			"an external C inline function must have a definition in the same translation unit" });
}

Binding* Analyzer::qualified_friend(
	const Specifiers& specifiers, const DeclaratorInfo& info, Scope* scope, uint32_t location)
{
	Scope* where = declaration_scope(scope);
	// 11.3p? (7.3.1.2p3): a qualified friend declaration names a function
	// its namespace or class declared before; it befriends the function
	// and declares no name (lookup, ADL included, finds it only as its
	// own declarations make it visible).
	if (where->kind != ScopeKind::Class || where->entity == nullptr)
		error(location, "friend declaration outside a class");
	// A templated class's is its instances' to resolve (14.6.5p1); a
	// friend template names a function template of its qualifier
	// (14.5.4p1), matched by template equivalence (14.5.6.1).
	if (templated_class(where) || info.name->last().has_arguments)
		return friend_specialization(info, scope, location);
	const DeclaredName name = declared_name(*info.name, info.qualifier);
	implicit_members_for(info.qualifier, name.key);
	// 14.5.4p5: under a class template's own template-head, a member of
	// the class template (not a member template), befriended for every
	// specialization.
	const bool friend_template = scope->kind == ScopeKind::TemplateParameters && scope == template_scope_ &&
		!(templated_class(info.qualifier) && !MemberTemplateLists(info.qualifier, scope));
	const FunctionList* same = friend_template
		? names_.overload(info.qualifier, name.key, declared_type(info.type),
			  template_shape(template_entities_.data(), static_cast<uint32_t>(template_entities_.size())))
		: names_.overload(info.qualifier, name.key, signature_of(info.type));
	if (same == nullptr || same->binding->entity->owner != info.qualifier)
		error(location, "a qualified friend declaration names no declared function");
	FunctionEntity* function = static_cast<FunctionEntity*>(same->binding->entity);
	if (function->friend_defaults)
		error(location, "a friend supplying defaults is not the only declaration");
	befriend_function(function, static_cast<ClassEntity*>(where->entity));
	// 7.1.2p5, 9.2p9: no `virtual` or virt-specifier here.
	if (semantic() && template_depth_ == 0)
		virtual_declaration(function, specifiers, info, false, location);
	return same->binding;
}

FunctionEntity* Analyzer::earlier_inline_function(
	const DeclaredName& name, Scope* scope, const Type* signature, bool templated, const DeclaratorInfo& info)
{
	// A qualified namespace member definition can designate an overload
	// declared in its inline namespace set. A using-directive or a
	// using-declaration alone cannot make another namespace's member one.
	const LookupResult found = names_.qualified(scope, name.key, LookupFilter::Ordinary);
	const Type* shape = templated
		? template_shape(template_entities_.data(), static_cast<uint32_t>(template_entities_.size()))
		: nullptr;
	FunctionEntity* result = nullptr;
	for (const FunctionList* entry = found.functions; entry != nullptr; entry = entry->next)
	{
		auto* candidate = static_cast<FunctionEntity*>(entry->binding->entity);
		if (candidate->signature != signature || candidate->templated != templated ||
			(templated && HeadOf(candidate)->shape != shape))
			continue;
		const Scope* owner = candidate->owner;
		while (owner != scope && owner->kind == ScopeKind::Namespace &&
			static_cast<const NamespaceEntity*>(owner->entity)->is_inline)
			owner = owner->parent;
		if (owner != scope || (cxx20_ && !equivalent_function_constraints(candidate, templated, info)))
			continue;
		if (result != nullptr && result != candidate)
			error(info.location, "ambiguous qualified definition in inline namespaces");
		result = candidate;
	}
	return result;
}

FunctionEntity* Analyzer::earlier_function(const DeclaredName& name, Scope* where, const Type* signature,
	bool templated, bool& invisible, const DeclaratorInfo& info)
{
	const uint32_t location = info.location;
	// The function (or function template) an earlier declaration in the
	// scope declared that this one redeclares, else null; a function a
	// using-declaration introduced is hidden or conflicts.
	FunctionEntity* function = nullptr;
	// A declaration of a builtin function's name in the global namespace
	// redeclares the builtin (GCC's), declared first.
	if (where == graph_.global && !templated)
		builtin_function(name.key);
	if (const NameEntry* entry = names_.find(where, name.key))
	{
		// A using-declaration naming a dependent base's member declared a
		// placeholder whatever it names (functions, which this one joins or
		// hides, in the instantiations).
		const bool dependent_member = entry->type != nullptr && IsDependentMember(entry->type);
		if (entry->value != nullptr && entry->value->kind != BindingKind::Function)
			error(location, "function conflicts with an earlier declaration");
		if (entry->type != nullptr && (entry->type->kind != BindingKind::Type || IsClassTemplate(entry->type)) &&
			!dependent_member)
			error(location, "function conflicts with an earlier declaration");
		if (entry->type != nullptr && entry->type->entity->kind == EntityKind::TemplateParameter && !dependent_member)
			error(location, "function conflicts with a template parameter");
		// 14.5.6.1p4: an equivalent function template declaration (the same
		// template parameter count, and the same function type up to
		// parameter names) redeclares the template; the overload index keys
		// templates by both and holds only the scope's own.
		const Type* shape = templated
			? template_shape(template_entities_.data(), static_cast<uint32_t>(template_entities_.size()))
			: nullptr;
		const FunctionList* same = names_.overload(where, name.key, signature, shape);
		if (cxx20_ && same != nullptr &&
			!equivalent_function_constraints(
				static_cast<const FunctionEntity*>(same->binding->entity), templated, info))
		{
			const NameLookup::OverloadVariant* variants = names_.overload_variants(where, name.key, signature, shape);
			same = variants == nullptr ? nullptr : constrained_overload_variant(same, variants, where, templated, info);
		}
		// A derived member template hides a base's imported member template
		// with the same parameter list, qualifiers and template-head shape.
		if (same == nullptr && templated && where->using_members)
		{
			const Type* parameters = name.kind == syntax::NameComponentKind::Conversion ? signature
																						: signature_of(signature);
			hide_imported_member_templates(where, name.key, parameters, shape);
		}
		if (same != nullptr && same->binding->entity->owner != where)
		{
			// Introduced by a using-declaration: a member hides a base member
			// (or member template) of the same signature (7.3.3p15);
			// elsewhere the two declarations conflict (7.3.3p14).
			if (where->kind != ScopeKind::Class)
				error(location, "function conflicts with a using-declaration");
			names_.remove_function(where, name.key, same->binding->entity);
		}
		else if (same != nullptr)
		{
			function = static_cast<FunctionEntity*>(same->binding->entity);
			invisible = invisible && same->binding->invisible;
		}
	}
	if (function == nullptr && info.qualifier != nullptr && where->kind == ScopeKind::Namespace &&
		static_cast<const NamespaceEntity*>(where->entity)->inline_members != nullptr)
		return earlier_inline_function(name, where, signature, templated, info);
	return function;
}

void Analyzer::redeclare_function(FunctionEntity* function, const Specifiers& specifiers, const DeclaratorInfo& info,
	Scope* scope, const Scope* where, bool definition, bool deleted, bool exceptions, uint32_t location)
{
	// A later declaration of a function agrees with the earlier ones
	// (`exceptions`: its exception-specification is checked).
	// CWG136, refined to reachable declarations by P1787: a friend that
	// supplies defaults is the function's sole declaration. Block-scope
	// declarations keep their own defaults but denote the same function.
	if (function->friend_defaults || (function->denotes != nullptr && function->denotes->friend_defaults) ||
		(specifiers.is_friend && info.parameters != nullptr && info.parameters->has_defaults))
		error(location, "a friend supplying defaults is not the only declaration");
	// 13.1p2: functions differing only in return type cannot overload;
	// C++14's 7.1.6.4p13: a placeholder return type is redeclared as
	// the placeholder (not the type its definition deduced).
	const Type* prior_result = declared_type(function->type)->element;
	const Type* new_result = declared_type(info.type)->element;
	if ((prior_result != new_result && !(c_source_ && conversions_.c_type_compatible(prior_result, new_result))) ||
		function->placeholder_result != holds_auto(info.type->element))
		error(location, "functions that differ only in their return type");
	if (where->kind == ScopeKind::Class && info.qualifier == nullptr && !specifiers.is_friend)
		error(location, "member function redeclared in its class");
	// 8.4.3p4: a deleted definition is the first declaration.
	if (deleted)
		error(location, "deleted definition of a function declared before");
	if (definition && function->defined)
		error(location, "redefinition of a function");
	// 7.1.1p7-p8: successive declarations agree on linkage; a static
	// one cannot follow a declaration with external linkage.
	if (specifiers.is_static && where->kind == ScopeKind::Namespace && !function->internal_linkage)
		error(location, "a static declaration of a function declared with external linkage");
	// A builtin's declarations need not repeat its linkage or exception
	// facts (GCC's are implicit).
	const bool builtin = function->builtin != BuiltinFunction::None;
	if (where->kind == ScopeKind::Namespace && info.qualifier == nullptr && !function->implicit && !builtin &&
		function->c_linkage != c_language_)
		agree_language_linkage(function->c_linkage, location);
	function->overloadable = function->overloadable || info.overloadable;
	// 7.1.5p1: if any declaration of a function or function template is
	// constexpr, all of them are.
	if ((function->is_constexpr != specifiers.is_constexpr || function->is_consteval != specifiers.is_consteval) &&
		!function->implicit)
		error(location, "declarations of a function that disagree on constexpr");
	// 15.4p3: once a declaration does not allow all exceptions, every
	// declaration has a compatible exception-specification (a
	// destructor's omitted one is its implicit one, 12.4p3, 15.4p14,
	// known where its class is not a template). A replaceable allocation
	// function declared only implicitly (3.7.4p2, no explicit declaration
	// yet: none has given its parameter clause) is not compared with that
	// declaration, as GCC and the reference do; one <new> declared is.
	const bool implicit_allocation = function->allocation != AllocationRole::None && function->parameters == nullptr;
	if (exceptions && !function->implicit && !builtin && !implicit_allocation)
		check_redeclared_exceptions(function, info, info.after != nullptr ? info.after : scope, location);
	else if (implicit_allocation && info.function_suffix != nullptr && template_depth_ == 0)
	{
		// Its own types are still complete ones (15.4p2).
		for (const syntax::FunctionQualifier& qualifier : info.function_suffix->qualifiers)
		{
			for (uint32_t i = 0;
				qualifier.kind == syntax::FunctionQualifierKind::Throw && i < qualifier.throw_types.size; ++i)
			{
				if (const Type* type = type_id(*qualifier.throw_types[i], info.after != nullptr ? info.after : scope))
					check_complete_throw_type(AdjustedThrowType(types_, type), qualifier.throw_types[i]->location);
			}
		}
	}
	if (info.asm_label != nullptr && graph_.asm_label(function) == nullptr)
		graph_.set_asm_label(function, info.asm_label);
	if (definition && function->templated && info.type != function->type)
		function_template_facts(function)->definition_type = info.type;
	if (c_source_ && function->type != info.type)
	{
		const Type* composite = conversions_.c_composite_type(function->type, info.type);
		if (composite != function->type)
		{
			check_startup_redeclaration(function, composite, location);
			// Keep the C declaration's lookup slot stable as its visible type
			// acquires a prototype or a completed bound.
			function->type = composite;
		}
	}
}

FunctionEntity* Analyzer::new_function(const Specifiers& specifiers, const DeclaratorInfo& info,
	const DeclaredName& name, Scope* scope, Scope* where, const Type* signature, bool templated, uint32_t location)
{
	// A function's first declaration (of a function template, `templated`):
	// its kind, linkage (3.5p3-p6) and language linkage (7.5p1), operator
	// and exception facts.
	// 8.3p1: a qualified declarator-id names a member its class or
	// namespace declared before; a function template's by template
	// equivalence (14.5.6.1p4-p6, 14.5.2p1).
	if (info.qualifier != nullptr)
		error(location, "qualified definition does not match a declaration");
	FunctionEntity* function = new_entity<FunctionEntity>(EntityKind::Function, name.key, where, info.type);
	function->overloadable = info.overloadable;
	function->label = name.label != nullptr ? name.label : name.key->spelling;
	if (info.asm_label != nullptr)
		graph_.set_asm_label(function, info.asm_label);
	function->templated = templated;
	function->signature = signature;
	function->placeholder_result = holds_auto(info.type->element);
	if (__builtin_expect(function->placeholder_result && cxx20_, 0))
		note_placeholder_constraint(function, result_placeholder(specifiers.type_specifier, info.function_suffix));
	function->member = where->kind == ScopeKind::Class;
	function->is_static = function->member && specifiers.is_static;
	function->explicit_object = info.parameters != nullptr && !info.parameters->parameters.empty() &&
		info.parameters->parameters[0]->explicit_object;
	function->is_constexpr = specifiers.is_constexpr;
	function->is_consteval = specifiers.is_consteval;
	function->is_virtual = specifiers.is_virtual;
	function->constructor = name.key == constructor_key_;
	function->destructor = name.key == destructor_key_;
	function->conversion = name.key == conversion_key_;
	function->friend_defaults = specifiers.is_friend && info.parameters != nullptr && info.parameters->has_defaults;
	if (function->member && info.type->canonical->ref != RefQualifier::None)
		++ref_qualified_members_;
	if (function->conversion && where->kind == ScopeKind::Class)
		static_cast<ClassEntity*>(where->entity)->has_conversion_functions = true;
	if (specifiers.is_virtual && where->entity != nullptr && where->entity->kind == EntityKind::Class)
		static_cast<ClassEntity*>(where->entity)->polymorphic = true;
	if (where->kind == ScopeKind::Namespace)
	{
		// 3.5p3-p4 and 7.5p1 for the first declaration.
		// A C-linkage function of an unnamed namespace is the one function
		// of its name in every namespace (7.5p6), external as GCC and
		// Clang take it.
		function->internal_linkage = specifiers.is_static ||
			(static_cast<const NamespaceEntity*>(where->entity)->internal && !c_language_);
		function->c_linkage = c_language_;
		if (!templated)
			agree_block_linkage(function, function->c_linkage, function->internal_linkage, location);
	}
	else if (c_source_ && where->kind == ScopeKind::Block)
		bind_c_block_function(function, specifiers, info, name, scope, where, location);
	else if (where->kind == ScopeKind::Block && !templated)
	{
		// CWG1839/P1787R6: a block declaration targets its enclosing
		// namespace, so its matching function is the same entity despite
		// local hiding. It keeps its own defaults (8.3.6p4).
		// 3.3.1p4, CWG1839: its namespace declaration must also agree
		// on the kind of entity. Class and enum tags may share a function's
		// name; namespace names, aliases and objects may not.
		Scope* space = enclosing_namespace(where);
		if (const NameEntry* entry = names_.find(space, name.key))
		{
			// Using-declarations bind names here, but the introduced entities
			// still belong to their original declaration target scopes.
			if ((entry->value != nullptr && entry->value->entity->owner == space &&
					entry->value->kind != BindingKind::Function) ||
				(entry->type != nullptr && entry->type->entity->owner == space &&
					(entry->type->kind != BindingKind::Type || IsClassTemplate(entry->type))))
				error(location, "a block-scope function conflicts with another namespace entity");
		}
		const FunctionList* same = names_.overload(space, name.key, signature);
		FunctionEntity* outer = same != nullptr && same->binding->entity->owner == space
			? static_cast<FunctionEntity*>(same->binding->entity)
			: nullptr;
		if (outer != nullptr)
		{
			if (outer->friend_defaults)
				error(location, "a friend supplying defaults is not the only declaration");
			// 3.5p10: with the function's type (13.1p2; C++14's
			// 7.1.6.4p13: a placeholder return type as the placeholder).
			if (declared_type(outer->type)->element != declared_type(info.type)->element ||
				outer->placeholder_result != function->placeholder_result)
				error(location, "a block-scope declaration of a function with another type");
			function->internal_linkage = outer->internal_linkage;
			function->c_linkage = outer->c_linkage;
			function->denotes = outer->denotes != nullptr ? outer->denotes : outer;
		}
		else
		{
			function->c_linkage = c_language_;
			note_block_linkage(function, where, c_language_);
		}
	}
	if (name.kind == syntax::NameComponentKind::LiteralOperator)
	{
		function->operator_token = TokenKind::KW_OPERATOR;
		literal_operator_declaration(*function, location);
	}
	if (name.kind == syntax::NameComponentKind::Operator)
	{
		function->is_operator = true;
		function->operator_token = info.name->last().op;
		function->operator_array = info.name->last().array_form;
		// 12.5p1, p4: a class's allocation and deallocation functions
		// are static members.
		if (function->member &&
			(function->operator_token == TokenKind::KW_NEW || function->operator_token == TokenKind::KW_DELETE))
			function->is_static = true;
		// C++23 static call and subscript operators have ordinary
		// function types and no hidden ABI object. Preserve only the
		// pre-C++23 hosted call-operator extension.
		else if (function->is_static &&
			!((function->operator_token == TokenKind::OP_LPAREN && (hosted_ || cxx_edition_ >= 23)) ||
				(function->operator_token == TokenKind::OP_LSQUARE && cxx_edition_ >= 23)))
			error(location, "a static member operator function");
	}
	function->nothrow = NonThrowingSpecification(info.function_suffix);
	function->exception_spec = HasExceptionSpecification(info.function_suffix);
	function->system_nothrow = function->nothrow && function->c_linkage && positions_ != nullptr &&
		positions_->in_system_header(location);
	pending_noexcept(function, info.function_suffix, info.parameters, info.after != nullptr ? info.after : scope);
	record_throw_specification(function, info.function_suffix, info.after != nullptr ? info.after : scope);
	// 15.4p15: a deallocation function (3.7.4.2) without an explicit
	// exception-specification is noexcept(true).
	if (function->is_operator && function->operator_token == TokenKind::KW_DELETE && !function->exception_spec)
		function->nothrow = true;
	function->is_explicit = specifiers.is_explicit;
	// explicit(condition): decided now, or (in a template) by each
	// specialization, the condition possibly naming its parameters.
	if (specifiers.explicit_condition != nullptr && template_depth_ == 0)
		function->is_explicit = explicit_value(*specifiers.explicit_condition, scope, true);
	else if (specifiers.explicit_condition != nullptr)
	{
		function->is_explicit = false;
		explicit_index_.set(function, static_cast<uint32_t>(explicits_.size()));
		explicits_.push_back(PendingExplicit{ specifiers.explicit_condition, scope });
	}
	if (cxx17_ && function->constructor && function->is_explicit)
		static_cast<ClassEntity*>(where->entity)->not_aggregate = true;
	return function;
}

Binding* Analyzer::friend_specialization(const DeclaratorInfo& info, Scope* scope, uint32_t location)
{
	// 14.5.4p1: a friend declaration whose declarator-id is a template-id
	// befriends that specialization of a function template declared before
	// (its arguments explicit or deduced from the declared type, 14.8.2.6).
	// A templated class's is its instances' to resolve (14.6.5p1): the
	// pattern's names a placeholder of no scope.
	Scope* where = declaration_scope(scope);
	ClassEntity* befriending = static_cast<ClassEntity*>(where->entity);
	FunctionEntity* function = nullptr;
	if (!templated_class(where))
	{
		if (!info.name->last().has_arguments)
			error(location, "a qualified friend declaration names no declared function");
		function = declared_specialization(info, scope, location);
		if (function == nullptr)
			error(location, "a friend declaration names no function template specialization");
		befriend_function(function, befriending);
	}
	else
	{
		function = new_entity<FunctionEntity>(EntityKind::Function, specialization_key(*info.name),
			info.qualifier != nullptr ? info.qualifier : enclosing_namespace(where), info.type);
		function->label = function->name->spelling;
		function->signature = signature_of(info.type);
	}
	Binding* binding = new_binding(BindingKind::Function, function->name, function, info.type);
	binding->hidden = true;
	binding->invisible = true;
	binding->declared_in = function->owner;
	return binding;
}

void Analyzer::check_member_overload(
	Scope* scope, const Identifier* key, const Type* type, bool is_static, uint32_t location)
{
	// 13.1p2: member functions of one name and parameter-type-list cannot
	// overload when one is static, or (before C++23) when some but not
	// all have a ref-qualifier (cv-qualifiers aside). C++23 corresponding
	// object parameters compare cv as well when exactly one has no
	// ref-qualifier ([basic.scope.scope], P0847R7). The overload index is probed
	// with each qualification of the parameter-type-list (a conversion
	// function's signature keeps its type, which is part of its name,
	// 12.3.2p1); a signature no declaration formed is not interned.
	// A non-static function without a ref-qualifier (the common case) can
	// conflict only with a static one (its own signature, a redeclaration,
	// unless it is cv-qualified) or with a ref-qualified one (probed only
	// once the unit declared some).
	const Type* canonical = declared_type(type);
	const Type* result = key == conversion_key_ ? canonical->element : types_.fundamental(FundamentalType::Void);
	const bool plain = !is_static && canonical->ref == RefQualifier::None;
	static const RefQualifier kRefs[] = { RefQualifier::None, RefQualifier::LValue, RefQualifier::RValue };
	for (uint8_t cv = 0; cv <= (kConst | kVolatile); ++cv)
	{
		for (const RefQualifier ref : kRefs)
		{
			if (plain &&
				(ref == RefQualifier::None ? cv != 0 || canonical->function_cv == 0 : ref_qualified_members_ == 0))
				continue;
			const Type* signature = types_.find_function(
				result, canonical->params, canonical->param_count, canonical->variadic, cv, ref);
			const FunctionList* node = signature != nullptr ? names_.overload(scope, key, signature) : nullptr;
			if (node == nullptr)
				continue;
			const FunctionEntity* other = static_cast<const FunctionEntity*>(node->binding->entity);
			if (other->owner != scope || other->templated)
				continue;
			if (other->is_static != is_static)
				error(location, "a static and a non-static member function with the same parameters");
			if ((ref == RefQualifier::None) != (canonical->ref == RefQualifier::None) &&
				(cxx_edition_ < 23 || cv == canonical->function_cv))
				error(
					location, "member functions with the same parameters, some with a ref-qualifier and some without");
		}
	}
}

const Type* Analyzer::signature_of(const Type* function)
{
	// The canonical parameter-type-list and qualifiers, as a function type
	// returning void (13.1: the return type does not distinguish overloads),
	// as declarations compare types (see declared_type).
	const Type* canonical = declared_type(function);
	return types_.function(types_.fundamental(FundamentalType::Void), canonical->params, canonical->param_count,
		canonical->variadic, canonical->function_cv, canonical->ref);
}

void Analyzer::function_definition(const syntax::FunctionDecl& decl, Scope* scope)
{
	if (c_source_)
		if (const syntax::Attribute* alignment = AlignmentSpecifier(decl.attributes))
			error(alignment->location, "an alignment specifier on a function definition");
	Specifiers specifiers;
	Scope* saved_class = declaration_class_;
	Scope* saved_deferral = access_deferral_;
	if (scope->kind == ScopeKind::Namespace)
		declaration_class_ = member_declaration_class(decl.declarator, scope);
	const size_t pending = begin_declaration_access(scope);
	const bool saved_owner_specifiers = owner_specifiers_;
	Scope* saved_home = placeholder_home_;
	owner_specifiers_ = template_owner_ != nullptr && scope == template_scope_;
	placeholder_home_ = nullptr;
	if (scope == template_scope_)
		qualifying_template(decl, scope, &placeholder_home_);
	this->specifiers(decl.specifiers, scope, specifiers, false);
	owner_specifiers_ = saved_owner_specifiers;
	placeholder_home_ = saved_home;
	declaration_class_ = saved_class;
	if (specifiers.type == nullptr)
		error(decl.location, "function definition without a return type");
	// A placeholder return type (the course's extension, see apply_suffix)
	// keeps the decl-specifiers' cv for its deduction; it is the defined
	// function's own return type only.
	const Type* declared = specifiers.type == auto_placeholder_ && specifiers.cv != 0
		? types_.qualified(auto_placeholder_, specifiers.cv)
		: specifiers.type;
	const bool saved_auto = auto_declarator_;
	const syntax::DeclaratorSuffix* saved_suffix = placeholder_suffix_;
	auto_declarator_ = (specifiers.type == auto_placeholder_ || specifiers.type == decltype_auto_placeholder_) &&
		!specifiers.is_typedef;
	placeholder_suffix_ = !specifiers.is_typedef ? syntax::OwnFunctionSuffix(decl.declarator) : nullptr;
	const syntax::DeclaratorSuffix* saved_c_definition = c_definition_suffix_;
	if (c_source_)
		c_definition_suffix_ = placeholder_suffix_;
	DeclaratorInfo info = declarator(decl.declarator, declared, scope, decl.location, &specifiers);
	c_definition_suffix_ = saved_c_definition;
	auto_declarator_ = saved_auto;
	placeholder_suffix_ = saved_suffix;
	if (info.type->kind != TypeKind::Function || info.name == nullptr)
		error(decl.location, "function definition of a non-function");
	if (c_source_ && info.parameters != nullptr && info.parameters->c_prototype_star)
		error(decl.location, "[*] is allowed only in C function prototype scope");
	if (c_language_)
		info.overloadable = DeclarationAttribute(decl.attributes, decl.declarator, syntax::AttributeKind::Overloadable);
	Binding* binding = declare_function(specifiers, info, scope, true, decl.location);
	settle_declaration_access(pending, pending, binding);
	access_deferral_ = saved_deferral;
	note_user_provided(static_cast<FunctionEntity*>(binding->entity), nullptr);
	decl.declared = binding;
	bool packed = false, no_inline = false;
	attribute_alignment(decl.attributes, scope, packed, no_inline);
	static_cast<FunctionEntity*>(binding->entity)->no_inline =
		static_cast<FunctionEntity*>(binding->entity)->no_inline || no_inline;
	effect_attributes(static_cast<FunctionEntity*>(binding->entity), decl.attributes, decl.declarator);
	symbol_attributes(binding->entity, decl.attributes, decl.declarator, decl.pragma_visibility);
	// The function scope sits where the definition does: in its class or
	// namespace for a qualified definition, and a friend defined in a class
	// stays in the class's scope for lookup (3.4.1p9).
	auto* function = static_cast<FunctionEntity*>(binding->entity);
	Scope* home = info.qualifier != nullptr ? function->owner : scope;
	Scope* after = info.qualifier != nullptr && home != info.qualifier ? qualified_lookup_scope(home, scope)
																	   : info.after;
	// The declared type (a constexpr member's made const, 7.1.5p8).
	const Type* type = binding->type->kind == TypeKind::Function ? binding->type : info.type;
	function->definition_location = decl.location + 1;
	define_function(function, type, info.parameters, decl.body, home, after);
}

void Analyzer::special_member(const syntax::SpecialMemberDecl& decl, Scope* scope)
{
	Specifiers specifiers;
	this->specifiers(decl.specifiers, scope, specifiers, false);
	if (specifiers.type != nullptr)
		error(decl.location, "constructor, destructor or conversion function with a type");
	const syntax::Name& name = *decl.name;
	Scope* owner = declaration_scope(scope);
	if (name.qualified())
		owner = name_prefix(name, scope, true).scope;
	if (owner == nullptr || owner->kind != ScopeKind::Class)
		error(decl.location, "constructor, destructor or conversion function outside its class");
	const syntax::NameComponent& last = name.last();
	if (!cxx20_ && specifiers.is_constexpr && last.kind == syntax::NameComponentKind::Destructor)
		error(decl.location, "a constexpr destructor requires C++20");
	const Type* result = types_.fundamental(FundamentalType::Void);
	// A conversion-type-id is looked up like the names after the
	// declarator-id (3.4.3p3, 3.4.5p7).
	Scope* after = name.qualified() ? qualified_lookup_scope(owner, scope) : scope;
	if (last.kind == syntax::NameComponentKind::Conversion)
		result = type_id(*last.conversion, after);
	else if (last.kind == syntax::NameComponentKind::Identifier && last.identifier != owner->entity->name)
		error(decl.location, "constructor name does not match its class");
	// 12.4p1: `~` followed by the class's own name.
	else if (last.kind == syntax::NameComponentKind::Destructor &&
		(last.destructor_decltype || last.identifier != owner->entity->name))
		error(decl.location, "destructor name does not match its class");
	const syntax::DeclaratorSuffix* saved_suffix = placeholder_suffix_;
	placeholder_suffix_ = syntax::OwnFunctionSuffix(decl.declarator);
	const DeclaratorInfo info = declarator(decl.declarator, result, scope, decl.location);
	placeholder_suffix_ = saved_suffix;
	// 12.3.2p1: a conversion function has no parameters.
	if (last.kind == syntax::NameComponentKind::Conversion &&
		(info.type->canonical->param_count != 0 || info.type->canonical->variadic))
		error(decl.location, "a conversion function with parameters");
	const bool deleted = decl.initializer != nullptr && decl.initializer->kind == syntax::InitializerKind::Delete;
	Binding* binding = declare_function(specifiers, info, scope, decl.definition, decl.location, deleted);
	FunctionEntity* function = static_cast<FunctionEntity*>(binding->entity);
	if (semantic() && template_depth_ == 0)
		pure_specifier(function, decl.initializer,
			declaration_scope(scope)->kind == ScopeKind::Class && !specifiers.is_friend && !name.qualified(),
			decl.location);
	note_deleted_reason(function, decl.initializer);
	note_user_provided(function, decl.initializer);
	bool packed = false, no_inline = false;
	attribute_alignment(decl.attributes, scope, packed, no_inline);
	function->no_inline = function->no_inline || no_inline;
	effect_attributes(function, decl.attributes, decl.declarator);
	symbol_attributes(function, decl.attributes, decl.declarator, decl.pragma_visibility);
	if (decl.initializer != nullptr && decl.initializer->kind == syntax::InitializerKind::Default)
		default_definition(function, !name.qualified(), decl.location);
	decl.declared = binding;
	if (function->constructor)
	{
		// 12.8p6: no constructor takes its own class by value (with any
		// further parameters defaulted).
		const Type* type = function->type->canonical;
		bool copies_by_value = type->param_count != 0 && type->params[0]->unqualified == owner->entity->type;
		for (uint32_t i = 1; copies_by_value && i < type->param_count; ++i)
			copies_by_value = function->default_arguments != nullptr && function->default_arguments[i] != nullptr;
		if (copies_by_value)
			error(decl.location, "a constructor taking its own class by value");
		ClassEntity* cls = static_cast<ClassEntity*>(owner->entity);
		// 9.2p15 also applies when the first user-declared constructor
		// follows a data member bearing the class's name.
		if (!cls->user_declared_constructor && cls->name != nullptr)
		{
			const NameEntry* entry = names_.find(owner, cls->name);
			if (entry != nullptr && entry->value != nullptr && entry->value->kind == BindingKind::Variable &&
				static_cast<const VariableEntity*>(entry->value->entity)->member)
				error(decl.location, "a data member with its class's name in a class with a user-declared constructor");
		}
		cls->user_declared_constructor = true;
	}
	if (decl.definition)
	{
		function->definition_location = decl.location + 1;
		define_function(function, binding->type->kind == TypeKind::Function ? binding->type : info.type,
			info.parameters, decl.body, name.qualified() ? owner : scope, info.after);
	}
}

void Analyzer::default_definition(FunctionEntity* function, bool first, uint32_t location)
{
	if (cxx20_ && function->is_operator && IsComparisonOperatorToken(function->operator_token))
	{
		default_comparison(function, first, location);
		return;
	}
	// 8.4.2p1: only a special member function may be explicitly defaulted
	// (a default or copy or move constructor, a copy or move assignment
	// operator, a destructor), with the implicit declaration's type but
	// for the reference parameter's const (p1-p2) and without default
	// arguments (p1). Defaulted on its first declaration it is not
	// user-provided (p4); its definition is the implicit one either way
	// (p5).
	const ClassEntity* entity = function->member && function->owner->kind == ScopeKind::Class
		? static_cast<const ClassEntity*>(function->owner->entity)
		: nullptr;
	const Type* type = function->type->canonical;
	bool special = false;
	if (entity != nullptr && function->constructor)
	{
		special = true;
		for (uint32_t i = 0; special && i < type->param_count; ++i)
			special = function->default_arguments != nullptr && function->default_arguments[i] != nullptr;
		special = special || copy_kind(function, entity) != CopyKind::None;
	}
	else if (entity != nullptr && function->destructor)
		special = true;
	else if (entity != nullptr && function->name == assign_key_)
	{
		// X& operator=(const X&) or X& operator=(X&&): the result an
		// lvalue reference to X (8.4.2p1), the parameter a reference.
		const CopyKind kind = copy_kind(function, entity);
		special = kind != CopyKind::None && type->params[0]->is_reference() &&
			type->element->kind == TypeKind::LValueReference && type->element->element == entity->type;
	}
	if (!special || type->variadic)
		error(location, "only special member functions can be defaulted");
	for (uint32_t i = 0; function->default_arguments != nullptr && i < type->param_count; ++i)
	{
		if (function->default_arguments[i] != nullptr)
			error(location, "an explicitly defaulted function has a default argument");
	}
	function->defined = true;
	function->synthesized = true;
	function->defaulted = function->defaulted || first;
	// Defaulted on its first declaration it is defined in its class (`=
	// default ;` is a function-body, 8.4.1), so inline (7.1.2p3): every
	// unit odr-using it defines it (weak; a vtable's slot is a use).
	if (first)
	{
		function->is_inline = true;
		function->inline_member = true;
	}
	// 8.4.2p2 for one declared constexpr on its first declaration: decided
	// once the unit's classes are complete (see check_defaulted_constexprs;
	// a class template specialization's is merely not constexpr, 7.1.5p6).
	if (first && function->is_constexpr && entity != nullptr && semantic() && template_depth_ == 0 &&
		!instance_class(function->owner))
		defaulted_constexprs_.push_back(DefaultedConstexpr{ function, location });
	if (first || !semantic() || template_depth_ != 0)
		return;
	// p5: defaulted after its first declaration (its class complete), it
	// may not be implicitly defined as deleted.
	ClassEntity* cls = const_cast<ClassEntity*>(entity);
	if (function->copy_kind != CopyKind::None)
		defaulted_copy_facts(function, cls, function->copy_kind);
	else if (function->constructor && function->inits == nullptr)
		implicit_default_facts(cls, function);
	else if (function->destructor)
		function->deleted = function->deleted || destructor_deleted(cls);
	if (function->deleted)
		error(location, "an explicitly defaulted function is defined as deleted");
	// Not defaulted on its first declaration, it is user-provided (8.4.2p4),
	// so not trivial (12.1p5, 12.4p5, 12.8p12, p25): it is called.
	function->trivial = false;
	check_defaulted_constexpr(function, location);
	// A virtual destructor defined here looks up its deallocation function.
	virtual_definition(function, location);
}

void Analyzer::bit_field_member(const Specifiers& specifiers, const syntax::InitDeclarator& field,
	const syntax::Expr& width_expr, Scope* scope, uint32_t location, uint64_t alignment, bool packed)
{
	if (scope->kind != ScopeKind::Class)
		error(location, "bit-field outside a class");
	const Type* type = specifiers.type;
	if (type == auto_placeholder_ || type == decltype_auto_placeholder_ || specifiers.deduction != nullptr)
		error(location, "bit-field without a type");
	if (specifiers.is_static || specifiers.is_extern || specifiers.is_thread_local || specifiers.is_typedef ||
		specifiers.c_auto_storage || specifiers.is_friend || specifiers.is_constexpr)
		error(location, "a bit-field must be a non-static data member");
	DeclaratorInfo info = DeclaratorInfo();
	if (field.declarator != nullptr || !specifiers.mode_specifiers.empty())
	{
		info = declarator(field.declarator, type, scope, location, &specifiers);
		type = info.type;
	}
	// 9.6p3: an integral or enumeration type and a non-negative width,
	// zero only when unnamed; not an atomic one (C11 6.7.2.1p5, Clang).
	if (!IsIntegralType(type) && type->unqualified->kind != TypeKind::Enum &&
		!(template_depth_ != 0 && dependent_type(type)))
		error(location, "bit-field of non-integral type");
	if ((type->cv & kAtomic) != 0)
		error(location, "bit-field of an atomic type");
	uint64_t width = 0;
	if (template_depth_ == 0)
	{
		Constant value;
		if (semantic())
			integral_constant_operand(width_expr, scope, nullptr);
		// A deferred reserved builtin call (see deferrable_statement), or a
		// soft failure, leaves no width.
		if (deferred_reserved_call() || !integer_constant_expression(width_expr, scope, value, true))
			return;
		if (IsScopedEnumeration(value.type) || (IsSignedConstant(value) && static_cast<int64_t>(value.bits) < 0))
			error(width_expr.location, "invalid bit-field width");
		width = value.bits;
		if (c_source_)
		{
			uint64_t size = 0, natural = 0;
			const Type* base = type->unqualified;
			const bool boolean = base->kind == TypeKind::Fundamental && base->fundamental == FundamentalType::Bool;
			const uint64_t limit = boolean          ? 1
				: base->kind == TypeKind::BitInt    ? base->bound
				: type_size(base, size, natural, 0) ? size * 8
													: 0;
			if (width > limit)
				error(width_expr.location, "bit-field width exceeds the width of its type");
		}
	}
	ClassEntity* owner = static_cast<ClassEntity*>(scope->entity);
	VariableEntity* variable;
	if (info.name == nullptr)
	{
		variable = new_entity<VariableEntity>(EntityKind::Variable, nullptr, scope, type);
		add_data_member(owner, variable, width, true, location);
	}
	else
	{
		if (width == 0 && template_depth_ == 0)
			error(location, "named bit-field of width zero");
		Binding* binding = declare_variable(specifiers, info, field.initializer, scope, location);
		field.declared = binding;
		if (owner->last_member == nullptr || owner->last_member->variable != binding->entity)
			return;
		variable = static_cast<VariableEntity*>(binding->entity);
	}
	owner->last_member->width = width;
	owner->last_member->bit_field = true;
	owner->last_member->packed = packed;
	variable->bit_field = true;
	request_alignment(variable, alignment, nullptr);
}

void Analyzer::require_definition_types(const Type* type, uint32_t location)
{
	// 8.3.5p9: a function definition's parameter and return types are not
	// incomplete classes (a member defined in its class is analyzed once
	// the class is complete, so its own class is): a class template
	// specialization among them is instantiated (14.7.1p1), whether or not
	// the body needs it.
	const Type* canonical = type->canonical;
	for (uint32_t i = 0; i <= canonical->param_count; ++i)
	{
		const Type* part = i < canonical->param_count ? canonical->params[i] : canonical->element;
		const ClassEntity* cls = ClassOf(part);
		if ((cls != nullptr && !require_complete(cls)) || (c_source_ && IncompleteCEnum(part)))
			error(location, "a parameter or return type of a function definition is incomplete");
	}
}

void Analyzer::define_function(FunctionEntity* function, const Type* type, const syntax::ParameterClause* parameters,
	const syntax::FunctionBody& body, Scope* print, Scope* parent)
{
	// A body in a class member-specification waits for the outermost class
	// (9.2p2); such an inline member is emitted where odr-used.
	if (function->naked)
		check_naked_definition(function, body);
	function->body = &body;
	function->definition_ordinal = definition_point();
	// A constexpr function is emitted where odr-used too (course view).
	if (function->is_constexpr)
		function->inline_member = true;
	// A member (or friend) defined in a class template instance's
	// member-specification: its body is its pattern's, instantiated when
	// the function is odr-used (14.7.1p2).
	if (class_depth_ != 0 && !function->templated &&
		(instance_class(member_scope_) || (!class_instantiations_.empty() && SpecializedWithinInstance(member_scope_))))
	{
		function->inline_member = true;
		function->is_inline = true;
		function->instantiated = true;
		return;
	}
	if (class_depth_ != 0)
	{
		function->inline_member = true;
		function->is_inline = true;
		// A member function an unnamed class defines (the lowering names
		// such classes as Clang does, ProgramLowering::name_deferred_members).
		if (unnamed_class_depth_ != 0)
			graph_.unnamed_member_definitions = true;
		if (function->is_constexpr)
			deferred_constexpr_.set(function, static_cast<uint32_t>(deferred_.size()));
		deferred_.push_back(DeferredBody{ function, type, parameters, &body, print, parent });
		return;
	}
	// An inline function, emitted only where odr-used, that calls a reserved
	// builtin name (17.6.4.3.2p1) no registry holds and nothing declares: a
	// hosted header's wrapper of a builtin this compiler lacks, whose
	// emission then fails (README: an unimplemented reserved builtin may
	// defer its wrapper, but ordinary lookup and type errors in it are
	// still diagnosed). Its body is analyzed; only the full-expressions
	// holding such a call (a mem-initializer's: the ctor-initializer) are
	// name-checked rather than typed, and a constant evaluation reaching
	// one fails (the interpreter's untyped expressions).
	if (function->is_inline && !function->templated && template_depth_ == 0 && reserved_wrapper(body, parent))
	{
		function->unanalyzed_body = true;
		wrapper_body(function, type, parameters, body, print, parent, true);
		return;
	}
	function_body(function, type, parameters, body, print, parent);
}

bool Analyzer::reserved_wrapper(const syntax::FunctionBody& body, Scope* parent)
{
	// The body calls a reserved builtin name no registry holds (its first
	// such, FunctionBody::reserved_call) that nothing declares.
	return body.reserved_call != nullptr && semantic() &&
		!unqualified(parent, body.reserved_call, LookupFilter::Ordinary).found();
}

void Analyzer::wrapper_body(FunctionEntity* function, const Type* type, const syntax::ParameterClause* parameters,
	const syntax::FunctionBody& body, Scope* print, Scope* parent, bool reserved)
{
	// The deferral (see define_function) covers this body's own statements
	// and ctor-initializer, not another body analyzed inside it (a local
	// class's member, one a constant evaluation analyzes ahead), whose own
	// reserved calls decide, nor an instantiation (InstantiationContext).
	const uint32_t saved = deferring_reserved_;
	deferring_reserved_ = reserved ? 1 : 0;
	function_body(function, type, parameters, body, print, parent);
	deferring_reserved_ = saved;
	// Every deferred call is consumed where its full-expression began, or
	// by the body (see function_body).
	if (deferred_reserved_call())
		throw InternalError("a deferred reserved builtin call outside every full-expression", failure_.location);
}

} // namespace sema
