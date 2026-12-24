#include "sema/editor_shadow.h"

#include <cassert>

#include "sema/semantic_graph.h"
#include "lex/identifier_table.h"

namespace {

struct Graph
{
	Identifier names[4]{};
	sema::Scope scopes[5]{};
	sema::Entity entities[8]{};
	sema::Binding bindings[8]{};

	Graph()
	{
		for (unsigned i = 0; i != 4; ++i) names[i].spelling = i == 0 ? "x" : i == 1 ? "y" : i == 2 ? "z" : "hidden";
		for (auto& scope : scopes) scope.kind = sema::ScopeKind::Block;
		scopes[0].kind = sema::ScopeKind::Function;
		scopes[1].parent = &scopes[0];
		scopes[2].parent = &scopes[1];
		scopes[3].parent = &scopes[2];
		scopes[4].kind = sema::ScopeKind::Class;
		for (auto& entity : entities) entity.kind = sema::EntityKind::Variable;
		for (auto& binding : bindings) {
			binding.kind = sema::BindingKind::Variable;
			binding.entity = &entities[&binding - bindings];
			binding.name = &names[0];
			binding.type = nullptr;
		}
	}

	sema::Binding& put(unsigned index, sema::Scope& scope, const Identifier* name,
		uint32_t ordinal, sema::BindingKind kind = sema::BindingKind::Variable)
	{
		sema::Binding& result = bindings[index];
		result.name = name;
		result.ordinal = ordinal;
		result.kind = kind;
		result.declared_in = &scope;
		result.next = scope.bindings;
		scope.bindings = &result;
		return result;
	}
};

} // namespace

int main()
{
	Graph graph;
	sema::Binding& outer = graph.put(0, graph.scopes[0], &graph.names[0], 1);
	sema::Binding& inner = graph.put(1, graph.scopes[1], &graph.names[0], 2);
	assert(sema::EditorShadowedBinding(inner) == &outer);

	sema::Binding& later = graph.put(2, graph.scopes[0], &graph.names[1], 8);
	sema::Binding& early = graph.put(3, graph.scopes[0], &graph.names[1], 3);
	assert(sema::EditorShadowedBinding(later) == &early);
	assert(sema::EditorShadowedBinding(early) == nullptr);

	sema::Binding& sameEntity = graph.put(4, graph.scopes[2], &graph.names[0], 4);
	sameEntity.entity = inner.entity;
	assert(sema::EditorShadowedBinding(sameEntity) == nullptr);

	sema::Binding& hidden = graph.put(5, graph.scopes[3], &graph.names[0], 5);
	hidden.hidden = true;
	assert(sema::EditorShadowedBinding(hidden) == nullptr);

	sema::Binding& usingDecl = graph.put(6, graph.scopes[3], &graph.names[0], 6);
	usingDecl.introduced_by_using = true;
	assert(sema::EditorShadowedBinding(usingDecl) == nullptr);

	sema::Binding& parameter = graph.put(7, graph.scopes[0], &graph.names[2], 1, sema::BindingKind::Parameter);
	assert(sema::EditorShadowedBinding(parameter) == nullptr);
	parameter.kind = sema::BindingKind::Type;
	assert(sema::EditorShadowedBinding(parameter) == nullptr);
}
