#include "sema/editor_shadow.h"

#include <cstdint>

#include "sema/semantic_graph.h"

namespace sema {
namespace {

constexpr uint32_t kScopeBudget = 256;
constexpr uint32_t kBindingBudget = 4096;

bool IsLocalKind(const Binding& binding)
{
	return binding.kind == BindingKind::Variable || binding.kind == BindingKind::Parameter;
}

bool IsLocalEntity(const Binding& binding)
{
	return binding.entity && (binding.entity->kind == EntityKind::Variable ||
		binding.entity->kind == EntityKind::Parameter);
}

bool SameName(const Binding& left, const Binding& right)
{
	return left.name && right.name && left.name == right.name;
}

bool InFunctionOrBlock(const Scope* scope)
{
	return scope && (scope->kind == ScopeKind::Function || scope->kind == ScopeKind::Block);
}

} // namespace

const Binding* EditorShadowedBinding(const Binding& binding)
{
	if (!IsLocalKind(binding) || !IsLocalEntity(binding) || binding.hidden || binding.invisible ||
		binding.introduced_by_using || !binding.declared_in || !binding.name || binding.ordinal == 0)
		return nullptr;

	const Scope* scope = binding.declared_in;
	for (uint32_t depth = 0; scope && depth < kScopeBudget; ++depth) {
		if (!InFunctionOrBlock(scope)) return nullptr;

		const Binding* match = nullptr;
		uint32_t inspected = 0;
		for (const Binding* candidate = scope->bindings; candidate; candidate = candidate->next) {
			if (++inspected > kBindingBudget) return nullptr;
			if (!SameName(*candidate, binding) || candidate->ordinal >= binding.ordinal) continue;

			// A name with any competing same-scope declaration is not a safe
			// local-shadow fact. This excludes overload-like and injected cases.
			if (match) return nullptr;
			match = candidate;
		}
		if (match) {
			if (!IsLocalKind(*match) || !IsLocalEntity(*match) || match->hidden || match->invisible ||
				match->introduced_by_using || match->entity == binding.entity ||
				match->declared_in != scope)
				return nullptr;
			return match;
		}

		const Scope* parent = scope->parent;
		if (!parent) return nullptr;
		// A function body may see its function's parameter scope; namespace,
		// class, template and enumeration boundaries terminate lexical search.
		if (parent->kind != ScopeKind::Function && parent->kind != ScopeKind::Block)
			return nullptr;
		scope = parent;
	}
	return nullptr;
}

} // namespace sema
