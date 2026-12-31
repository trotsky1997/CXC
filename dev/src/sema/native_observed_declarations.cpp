// SPDX-License-Identifier: Apache-2.0
#include "sema/native_observed_declarations.hpp"

#include "lex/identifier_table.h"
#include "sema/editor_json_bytes.h"
#include "sema/expression_facts.h"
#include "sema/function_records.h"
#include "sema/semantic_unit.h"
#include "sema/template_records.h"
#include "support/content_sha256.h"
#include "syntax/syntax_unit.h"
#include <map>
#include <ostream>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace sema::native_impact_detail {
namespace observed {

// These rows explain what this invocation saw, never whether it is safe
// to omit semantic analysis. Pointer keys join checked nodes in memory only.
inline std::string hash(const std::string& data)
{
	uint8_t digest[32];
	cxc::content_identity::sha256_bytes(reinterpret_cast<const uint8_t*>(data.data()), data.size(), digest);
	const char* hex = "0123456789abcdef";
	std::string value;
	for (auto byte : digest)
	{
		value += hex[byte >> 4];
		value += hex[byte & 15];
	}
	return value;
}
inline std::string encode_text(const std::string& text)
{
	std::ostringstream buffer;
	editor_dump_detail::WriteString(buffer, text);
	return buffer.str();
}
inline std::string number(uint64_t n)
{
	return std::to_string(n);
}
inline const char* boolean(bool value)
{
	return value ? "true" : "false";
}

class Declarations
{
	static constexpr uint32_t max_nodes = 16384, max_depth = 32, max_rows = 512, max_fields = 128;
	static constexpr uint32_t max_bytes = 512 * 1024, max_key = 4096;
	const syntax::SyntaxUnit& unit_;
	const SemanticGraph* graph_;
	const std::string& source_;
	struct Routine
	{
		const FunctionEntity* fn;
		std::string id;
		std::vector<std::string> defaults;
	};
	struct Use
	{
		const FunctionEntity* caller;
		const syntax::CallExpr* call;
		std::string path;
	};
	struct LocalNames
	{
		const Binding* next;
		const Scope* child;
		std::map<const Identifier*, const Entity*> entities;
		std::map<const Identifier*, const NamespaceEntity*> spaces;
	};
	std::map<const Scope*, LocalNames> indices_;
	std::string unit_prefix_;
	const syntax::TemplateParameterList* parameters_ = nullptr;
	uint32_t bindings_ = 0;
	std::map<const FunctionEntity*, Routine> declarations_;
	std::map<std::string, const Entity*> identities_;
	std::set<const ClassEntity*> visited_;
	std::map<const ClassEntity*, std::string> patterns_;
	std::map<const syntax::ClassSpecifier*, const syntax::TemplateDecl*> pending_;
	std::set<std::string> instances_seen_;
	std::set<std::string> unknown_;
	std::vector<Use> uses_;
	std::string records_, functions_, instances_, calls_;
	uint32_t nodes_ = 0, skipped_ = 0, rows_ = 0, bytes_ = 0, fields_ = 0, peak_ = 0;
	bool truncated_ = false;

	bool unknown(const char* reason)
	{
		unknown_.insert(reason);
		return false;
	}
	bool limit()
	{
		truncated_ = true;
		return unknown("observation-budget");
	}
	bool step(uint32_t depth = 0)
	{
		if (truncated_)
			return false;
		if (nodes_ == max_nodes || depth > max_depth)
			return limit();
		++nodes_;
		if (depth > peak_)
			peak_ = depth;
		return true;
	}
	bool add(std::string& text, const std::string& item)
	{
		if (truncated_)
			return false;
		const uint32_t comma = !text.empty();
		if (rows_ == max_rows || item.size() + comma > max_bytes - bytes_)
			return limit();
		bytes_ += static_cast<uint32_t>(item.size()) + comma;
		if (comma)
			text += ',';
		text += item;
		++rows_;
		return true;
	}
	bool include(uint32_t location)
	{
		const auto& positions = unit_.positions();
		if ((location >= unit_.builtin_begin() && location < unit_.builtin_end()) ||
			positions.in_system_header(location) || positions.file_of(location) != source_)
		{
			++skipped_;
			return false;
		}
		return true;
	}
	std::string point(uint32_t location) const
	{
		return ",\"line\":" + number(unit_.positions().line_of(location)) +
			",\"column\":" + number(unit_.positions().column_of(location));
	}
	static std::string name(const Identifier* id)
	{
		return id && id->length && id->length <= 128 ? std::string(id->spelling, id->length) : std::string();
	}
	// NameLookup::find updates the compiler's lookup telemetry. Consume each
	// prefix of the existing binding lists once, without invoking lookup.
	bool binding_step()
	{
		if (bindings_ == 4096 || !step())
			return limit();
		++bindings_;
		return true;
	}
	LocalNames& local_names(const Scope* owner)
	{
		return indices_.emplace(owner, LocalNames{ owner->bindings, owner->children, {}, {} }).first->second;
	}
	const Scope* namespace_scope(const Scope* owner, const syntax::NamespaceDecl& decl)
	{
		if (!owner || owner->kind != ScopeKind::Namespace)
			return nullptr;
		auto& local = local_names(owner);
		// Analyzer::namespace_definition creates one direct child for each
		// namespace. A null name denotes this owner's unnamed namespace.
		// Reopening reuses that scope. Directives and aliases are not children.
		const auto known = local.spaces.find(decl.name);
		const NamespaceEntity* match = known == local.spaces.end() ? nullptr : known->second;
		while (!match && local.child)
		{
			if (!binding_step())
				return nullptr;
			const auto* child = local.child;
			local.child = child->next_sibling;
			const auto* e = child->entity;
			if (child->kind != ScopeKind::Namespace || child->parent != owner || !e || e->owner != owner ||
				e->kind != EntityKind::Namespace)
				continue;
			const auto* space = static_cast<const NamespaceEntity*>(e);
			if (space->scope != child || (!space->name && !space->internal))
				continue;
			local.spaces.emplace(space->name, space);
			if (space->name == decl.name)
				match = space;
		}
		return match && (!decl.is_inline || match->is_inline) ? match->scope : nullptr;
	}
	const Entity* declared(const Scope* owner, const Identifier* id)
	{
		if (!owner || !id)
			return nullptr;
		auto& local = local_names(owner);
		const auto known = local.entities.find(id);
		if (known != local.entities.end())
			return known->second;
		while (local.next)
		{
			if (!binding_step())
				return nullptr;
			const auto* b = local.next;
			local.next = b->next;
			const auto* e = b->entity;
			if (!e || !b->name || e->name != b->name || b->introduced_by_using || e->kind != EntityKind::Class ||
				e->owner != owner)
				continue;
			local.entities.emplace(b->name, e);
			if (b->name == id)
				return e;
		}
		return nullptr;
	}
	bool claim(const std::string& id, const Entity* entity)
	{
		auto inserted = identities_.emplace(id, entity);
		if (!inserted.second && inserted.first->second != entity)
			return unknown("identity-collision");
		return true;
	}
	std::string qualified(const Entity* entity)
	{
		if (!entity || name(entity->name).empty())
			return {};
		std::string result = "::" + name(entity->name);
		const auto* fn = entity->kind == EntityKind::Function ? static_cast<const FunctionEntity*>(entity) : nullptr;
		bool local = fn && fn->internal_linkage;
		uint32_t depth = 0;
		for (auto* p = entity->owner; p != graph_->global; p = p->parent)
		{
			if (!step(++depth) || !p || result.size() > 384)
				return {};
			if (p->kind == ScopeKind::TemplateParameters)
				continue;
			if (p->kind != ScopeKind::Namespace || !p->entity || p->entity->kind != EntityKind::Namespace)
				return {};
			const auto* space = static_cast<const NamespaceEntity*>(p->entity);
			if (space->scope != p || space->owner != p->parent)
				return {};
			if (space->name)
			{
				const auto label = name(space->name);
				if (label.empty())
					return {};
				result = "::" + label + result;
			}
			else
			{
				if (!space->internal || (fn && !fn->internal_linkage))
					return {};
				local = true;
				result = "::@anonymous" + result;
			}
		}
		if (local)
		{
			// Scope internal entities to one absolute primary source. This
			// identity is meaningful only in the given compilation context.
			if (source_.empty() || source_[0] != '/')
			{
				unknown("unscoped-local-identity");
				return {};
			}
			if (unit_prefix_.empty())
				unit_prefix_ = "::@tu-" + hash("tu-v1:" + source_);
			return unit_prefix_ + result;
		}
		return result;
	}
	std::string type_key(const Type* t, uint32_t depth = 0)
	{
		if (!step(depth) || !t || !(t = t->canonical))
			return {};
		std::string prefix = t->cv ? "cv" + number(t->cv) + ":" : "";
		switch (t->kind)
		{
		case TypeKind::Fundamental:
			return prefix + FundamentalTypeName(t->fundamental);
		case TypeKind::Template:
		{
			// A template-template argument denotes a template, not one of
			// its specializations. Require the actual canonical entity.
			if (!t->entity || (t->entity->kind != EntityKind::Class && t->entity->kind != EntityKind::AliasTemplate))
				return {};
			if (t->entity->kind == EntityKind::Class)
			{
				const auto* info = static_cast<const ClassEntity*>(t->entity)->templ;
				if (!info || info->role != TemplateRole::Template || info->alias_stand_in)
					return {};
			}
			const auto target = qualified(t->entity);
			if (target.empty())
				return {};
			return prefix + (t->entity->kind == EntityKind::Class ? "@template" : "@alias") + target;
		}
		case TypeKind::TemplateParameter:
		{
			if (!t->entity || t->entity->kind != EntityKind::TemplateParameter)
				return {};
			auto* p = static_cast<const TemplateParameterEntity*>(t->entity);
			return prefix + "T" + number(p->depth) + "." + number(p->index);
		}
		case TypeKind::Class:
		{
			if (!t->entity || t->entity->kind != EntityKind::Class)
				return {};
			auto* c = static_cast<const ClassEntity*>(t->entity);
			std::string id = qualified(c);
			if (id.empty())
				return {};
			const auto* f = c->templ;
			if (f)
			{
				if (f->role != TemplateRole::Specialization || f->dependent)
					return {};
				std::string args = arguments(f->arguments, f->argument_count, depth + 1);
				if (args.empty() || id.size() + args.size() > max_key)
					return {};
				id += args;
			}
			return prefix + id;
		}
		case TypeKind::Value:
		case TypeKind::Pointer:
		case TypeKind::LValueReference:
		case TypeKind::RValueReference:
		case TypeKind::Array:
		{
			if (t->kind == TypeKind::Value && (t->entity || !t->element || t->element->kind != TypeKind::Fundamental))
				return {};
			if (t->kind == TypeKind::Array && !t->constant_array_bound())
				return {};
			auto item = type_key(t->element, depth + 1);
			if (item.empty() || item.size() > max_key - 64)
				return {};
			if (t->kind == TypeKind::Value)
				return item + "=" + number(t->bound);
			if (t->kind == TypeKind::Array)
				return prefix + "[" + number(t->bound) + "]" + item;
			return prefix +
				(t->kind == TypeKind::Pointer                  ? "*"
						: t->kind == TypeKind::LValueReference ? "&"
															   : "&&") +
				item;
		}
		default:
			return {};
		}
	}
	std::string arguments(const Type* const* args, uint32_t count, uint32_t depth)
	{
		if (!args || !count || count > 32)
			return {};
		std::string result = "<";
		for (uint32_t i = 0; i < count; ++i)
		{
			const auto item = type_key(args[i], depth);
			if (item.empty() || result.size() + item.size() + 2 > max_key)
				return {};
			if (i)
				result += ',';
			result += item;
		}
		return result + ">";
	}

	// Encode the parsed expression skeleton and literal spelling. No
	// evaluation, normalization request or new overload resolution is made.
	bool encode(const syntax::Expr* expr, std::string& key, uint32_t depth = 0)
	{
		using namespace syntax;
		if (!expr || !step(depth))
			return false;
		if (key.size() > max_key - 256)
			return limit();
		if (expr->kind == ExprKind::Paren)
			return encode(static_cast<const ParenExpr*>(expr)->inner, key, depth + 1);
		key += "E" + number(static_cast<unsigned>(expr->kind)) + ":";
		switch (expr->kind)
		{
		case ExprKind::Literal:
		{
			const auto& s = static_cast<const LiteralExpr*>(expr)->spelling;
			if (!s.text || !s.length || s.length > 128)
				return false;
			key += number(s.length) + ":" + std::string(s.text, s.length);
			return true;
		}
		case ExprKind::KeywordLiteral:
			key += number(static_cast<unsigned>(static_cast<const KeywordLiteralExpr*>(expr)->keyword));
			return true;
		case ExprKind::Unary:
		{
			const auto* u = static_cast<const UnaryExpr*>(expr);
			key += number(static_cast<unsigned>(u->op));
			return encode(u->operand, key, depth + 1);
		}
		case ExprKind::Binary:
		{
			const auto* b = static_cast<const BinaryExpr*>(expr);
			key += number(static_cast<unsigned>(b->op));
			return encode(b->left, key, depth + 1) && encode(b->right, key, depth + 1);
		}
		case ExprKind::Id:
			return named(static_cast<const IdExpr*>(expr)->name, key, false);
		case ExprKind::Sizeof:
		{
			const auto* s = static_cast<const SizeofExpr*>(expr);
			if (s->facts && (s->facts->flags & (kRuntimeSize | kUserConverted | kImmediateValue)))
				return false;
			if (!parameters_ && s->facts && !(s->facts->flags & (kDependentUse | kValueDependentUse)))
				key += "size=" + number(s->facts->value) + ":";
			if (s->operand)
				return encode(s->operand, key, depth + 1);
			if (!s->type || s->type->declarator || s->type->specifiers.size != 1)
				return false;
			const auto& spec = s->type->specifiers[0];
			if (spec.kind == DeclSpecKind::Name)
				return named(spec.name, key, true);
			if (spec.kind != DeclSpecKind::Keyword)
				return false;
			key += "K" + number(static_cast<unsigned>(spec.keyword));
			return true;
		}
		default:
			return false;
		}
	}
	bool named(const syntax::Name* n, std::string& key, bool type)
	{
		if (!n || n->global || n->components.size != 1)
			return false;
		const auto& c = n->components[0];
		if (c.kind != syntax::NameComponentKind::Identifier || c.has_arguments)
			return false;
		auto id = name(c.identifier);
		if (id.empty())
			return false;
		if (parameters_)
		{
			const auto& params = parameters_->parameters;
			for (uint32_t i = 0; i < params.size; ++i)
			{
				if (!step())
					return false;
				if (params[i] && params[i]->name == c.identifier)
				{
					key += "P" + number(i) + ":";
					return true;
				}
			}
		}
		if (!type)
			unknown("nonlocal-expression-name");
		key += "N" + number(id.size()) + ":" + id;
		return true;
	}
	std::string digest(const syntax::Expr* expr, const char* failure)
	{
		if (!expr)
			return {};
		std::string key = "expression-v1";
		if (!encode(expr, key))
		{
			unknown(failure);
			return {};
		}
		return hash(key);
	}
	std::string head_key(const TemplateHead* head, const syntax::TemplateDecl* pattern)
	{
		parameters_ = pattern ? pattern->parameters : nullptr;
		if (parameters_)
		{
			if (!head || head->count > 32 || parameters_->parameters.size != head->count)
				return {};
			for (const auto* p : parameters_->parameters)
			{
				if (!step() || !p || p->kind == syntax::TemplateParameterKind::ConstrainedType)
					return {};
				if (p->default_type || p->default_value)
					unknown("template-default");
			}
		}
		if (!head)
			return {};
		if (head->count > 32 || !head->parameters)
			return {};
		std::string result = "template";
		for (uint32_t i = 0; i < head->count; ++i)
		{
			const auto* p = head->parameters[i];
			if (!p || p->template_template || p->pack)
				return {};
			if (!p->non_type)
				result += ":type";
			else
			{
				auto type = type_key(p->value_type);
				if (type.empty() || result.size() + type.size() > max_key - 32)
					return {};
				result += ":value=" + type;
			}
		}
		return result;
	}
	void function(const FunctionEntity* fn, uint32_t location, const syntax::TemplateDecl* pattern,
		const syntax::Declarator* declarator);
	void use(const Use& expr);
	void layout(const ClassEntity* cls, uint32_t location, const syntax::TemplateDecl* pattern = nullptr);
	void record(const syntax::DeclSpecifier& spec, const Scope* parent, const syntax::TemplateDecl* pattern);
	void walk(
		const syntax::Decl* decl, const Scope* parent, uint32_t depth, const syntax::TemplateDecl* pattern = nullptr);
	void calls(const FunctionEntity* caller, const syntax::Expr* expr, const std::string& path, uint32_t depth);
	void statements(const FunctionEntity* caller, const syntax::Stmt* stmt, const std::string& path, uint32_t depth);

public:
	Declarations(const syntax::SyntaxUnit& unit, const SemanticGraph* graph, const std::string& source)
		: unit_(unit), graph_(graph), source_(source)
	{}
	void write(std::ostream& out);
};

inline void Declarations::function(const FunctionEntity* fn, uint32_t location, const syntax::TemplateDecl* pattern,
	const syntax::Declarator* declarator)
{
	if (declarations_.count(fn))
		return;
	const auto* t = fn->type ? fn->type->canonical : nullptr;
	const auto full = qualified(fn);
	if (full.empty() || fn->member || fn->is_operator || !t || t->kind != TypeKind::Function || t->variadic ||
		t->param_count > 32)
	{
		unknown("unsupported-function");
		return;
	}
	const auto* head = fn->templ ? fn->templ->head : nullptr;
	auto shape = head_key(head, pattern);
	if ((pattern || fn->templated || head) && shape.empty())
	{
		unknown("unsupported-template-head");
		return;
	}
	const auto* predicate = fn->constraint_predicate;
	const auto* first = pattern ? syntax::TemplateConstraint(*pattern) : nullptr;
	if (!first && predicate)
		first = predicate->definition;
	const auto* last = predicate ? predicate->trailing : nullptr;
	if (declarator)
		for (const auto& suffix : declarator->suffixes)
		{
			if (!step())
				return;
			if (suffix.kind != syntax::DeclaratorSuffixKind::Function)
				continue;
			for (const auto& q : suffix.qualifiers)
			{
				if (!step())
					return;
				if (q.kind == syntax::FunctionQualifierKind::Requires)
					last = q.noexcept_operand;
			}
		}
	if (predicate && predicate->type_constraint_count)
	{
		unknown("type-constraint");
		return;
	}
	const std::string before = digest(first, "unsupported-constraint");
	const std::string after = digest(last, "unsupported-constraint");
	if ((first && before.empty()) || (last && after.empty()))
		return;
	const std::string constraint = first || last ? hash("requires-v1:" + before + ":" + after) : "";
	std::string signature = full + "(";
	std::string defaults;
	Routine row{ fn, {}, {} };
	for (uint32_t i = 0; i < t->param_count; ++i)
	{
		auto type = type_key(t->params[i]);
		if (type.empty() || signature.size() + type.size() > max_key)
		{
			unknown("unsupported-parameter");
			return;
		}
		if (i)
			signature += ',';
		signature += type;
		const auto* arg = fn->default_arguments ? fn->default_arguments[i] : nullptr;
		auto key = digest(arg, "unsupported-default");
		row.defaults.push_back(key);
		if (!arg)
			continue;
		if (!defaults.empty())
			defaults += ',';
		defaults += "{\"index\":" + number(i) + ",\"expressionHash\":" + (key.empty() ? "null" : encode_text(key)) +
			point(arg->location) + "}";
	}
	signature += ')';
	row.id = hash("function-v1:" + shape + ":" + signature + ":" + constraint);
	if (!claim(row.id, fn))
		return;
	auto result = type_key(t->element);
	if (result.empty())
		unknown("unsupported-result");
	if (!add(functions_,
			"{\"name\":" + encode_text(full) + ",\"identity\":" + encode_text(row.id) + ",\"familyIdentity\":" +
				encode_text(hash("family-v1:" + shape + ":" + signature)) + ",\"signature\":" + encode_text(signature) +
				",\"result\":" + (result.empty() ? "null" : encode_text(result)) + ",\"templateHead\":" +
				encode_text(shape) + ",\"constraintHash\":" + (constraint.empty() ? "null" : encode_text(constraint)) +
				",\"defaults\":[" + defaults + "]" + point(location) + "}"))
		return;
	declarations_.emplace(fn, std::move(row));
}

inline void Declarations::use(const Use& event)
{
	const auto* call = event.call;
	const auto* target = static_cast<const FunctionEntity*>(call->facts->entity);
	const auto* origin = target->primary ? target->primary : target;
	const auto caller = declarations_.find(event.caller);
	const auto selected = declarations_.find(origin);
	if (caller == declarations_.end() || selected == declarations_.end())
	{
		unknown("untracked-call");
		return;
	}
	const auto& row = selected->second;
	std::string callee = row.id;
	if (origin != target)
	{
		if (!origin->templ || !origin->templ->head || !target->templ)
		{
			unknown("missing-arguments");
			return;
		}
		const auto args = arguments(target->templ->arguments, origin->templ->head->count, 0);
		if (args.empty())
		{
			unknown("unsupported-arguments");
			return;
		}
		callee = hash("function-instance-v1:" + row.id + ":" + args);
		if (!claim(callee, target))
			return;
		if (instances_seen_.insert(callee).second)
			add(instances_,
				"{\"kind\":\"function\",\"identity\":" + encode_text(callee) + ",\"primary\":" + encode_text(row.id) +
					",\"arguments\":" + encode_text(args) + "}");
	}
	const uint32_t written = call->arguments.size;
	if (written > row.defaults.size())
	{
		unknown("non-positional-call");
		return;
	}
	std::string used;
	for (uint32_t i = written; i < row.defaults.size(); ++i)
	{
		if (row.defaults[i].empty())
		{
			unknown("missing-default");
			return;
		}
		if (!used.empty())
			used += ',';
		used += "{\"index\":" + number(i) + ",\"expressionHash\":" + encode_text(row.defaults[i]) + "}";
	}
	const auto& parent = caller->second.id;
	add(calls_,
		"{\"identity\":" + encode_text(hash("call-v1:" + parent + ":" + event.path)) + ",\"caller\":" +
			encode_text(parent) + ",\"callee\":" + encode_text(callee) + ",\"writtenArguments\":" + number(written) +
			",\"usedDefaults\":[" + used + "]" + point(call->location) + "}");
}

inline void Declarations::layout(const ClassEntity* cls, uint32_t location, const syntax::TemplateDecl* pattern)
{
	if (!visited_.insert(cls).second)
		return;
	auto full = qualified(cls);
	if (full.empty())
	{
		unknown("unsupported-class-name");
		return;
	}
	const auto* info = cls->templ;
	auto id = hash("class-v1:" + full);
	if (info && info->role == TemplateRole::Template)
	{
		auto shape = head_key(info->head, pattern);
		if (shape.empty())
		{
			unknown("unsupported-template-head");
			return;
		}
		const auto* requires_clause = pattern ? syntax::TemplateConstraint(*pattern) : nullptr;
		auto constraint = digest(requires_clause, "unsupported-constraint");
		if (requires_clause && constraint.empty())
			return;
		id = hash("class-template-v1:" + full + ":" + shape + ":" + constraint);
		if (!claim(id, cls))
			return;
		patterns_.emplace(cls, id);
		add(records_,
			"{\"kind\":\"class-template\",\"identity\":" + encode_text(id) + ",\"name\":" + encode_text(full) +
				",\"templateHead\":" + encode_text(shape) + ",\"constraintHash\":" +
				(constraint.empty() ? "null" : encode_text(constraint)) + point(location) + "}");
		return;
	}
	if (info)
	{
		auto primary = patterns_.find(info->pattern);
		if (info->role != TemplateRole::Specialization || info->dependent || info->partial ||
			info->explicit_specialization || primary == patterns_.end())
		{
			unknown("unsupported-class-specialization");
			return;
		}
		const auto args = arguments(info->arguments, info->argument_count, 0);
		if (args.empty())
		{
			unknown("unsupported-arguments");
			return;
		}
		id = hash("class-instance-v1:" + primary->second + ":" + args);
		add(instances_,
			"{\"kind\":\"class\",\"identity\":" + encode_text(id) + ",\"primary\":" + encode_text(primary->second) +
				",\"arguments\":" + encode_text(args) + "}");
		full += args;
	}
	if (!claim(id, cls))
		return;
	const auto prefix = "{\"kind\":\"class\",\"identity\":" + encode_text(id) + ",\"name\":" + encode_text(full) +
		point(location);
	if (!cls->complete || cls->layout != FactState::Done || cls->bases || cls->polymorphic || cls->dynamic)
	{
		unknown("unavailable-or-derived-layout");
		add(records_, prefix + ",\"layoutHash\":null}");
		return;
	}
	if (cls->member_count > max_fields)
	{
		limit();
		return;
	}
	std::string members;
	uint32_t count = 0;
	for (const auto* field = cls->members; field; field = field->next)
	{
		if (!step() || ++count > max_fields)
		{
			limit();
			return;
		}
		const auto* member = field->variable;
		if (!member || member->kind != EntityKind::Variable || name(member->name).empty())
		{
			unknown("unsupported-member");
			return;
		}
		const auto type = type_key(member->type);
		if (type.empty())
		{
			unknown("unsupported-member-type");
			return;
		}
		const auto* variable = static_cast<const VariableEntity*>(member);
		const char* access = field->access == Access::Public ? "public"
			: field->access == Access::Private               ? "private"
															 : "protected";
		if (!members.empty())
			members += ',';
		members += "{\"name\":" + encode_text(name(member->name)) + ",\"type\":" + encode_text(type) +
			",\"access\":" + encode_text(access) + ",\"offsetBits\":" + number(field->offset) +
			",\"widthBits\":" + (field->bit_field ? number(field->width) : "null") +
			",\"packed\":" + boolean(field->packed) + ",\"alignmentRequest\":" + number(variable->alignment_request) +
			",\"mutable\":" + boolean(variable->is_mutable) + ",\"overlapping\":" + boolean(field->overlapping) + "}";
		++fields_;
		if (members.size() > max_bytes - bytes_)
		{
			limit();
			return;
		}
	}
	if (count != cls->member_count)
	{
		unknown("incomplete-member-list");
		return;
	}
	const auto data = "\"size\":" + number(cls->size) + ",\"alignment\":" + number(cls->alignment) +
		",\"union\":" + boolean(cls->key == TokenKind::KW_UNION) + ",\"pack\":" + number(cls->pack) +
		",\"alignmentRequest\":" + number(cls->alignment_request) + ",\"packed\":" + boolean(cls->packed) +
		",\"fields\":[" + members + "]";
	add(records_, prefix + ",\"layoutHash\":" + encode_text(hash("layout-v1:" + data)) + "," + data + "}");
}

inline void Declarations::record(
	const syntax::DeclSpecifier& spec, const Scope* parent, const syntax::TemplateDecl* pattern)
{
	if (spec.kind != syntax::DeclSpecKind::Class || !spec.class_specifier)
		return;
	const auto* n = spec.class_specifier->name;
	if (!n || n->components.size != 1 || n->components[0].kind != syntax::NameComponentKind::Identifier ||
		n->components[0].has_arguments)
	{
		unknown("unsupported-class-name");
		return;
	}
	// The primary class template need not be printed in its owner's
	// bindings. Its actual specialization points to the definition syntax.
	if (pattern)
	{
		pending_.emplace(spec.class_specifier, pattern);
		return;
	}
	const auto* entity = declared(parent, n->components[0].identifier);
	if (!entity || entity->kind != EntityKind::Class)
	{
		unknown("unbound-class");
		return;
	}
	layout(static_cast<const ClassEntity*>(entity), n->location, pattern);
}

inline void Declarations::calls(
	const FunctionEntity* caller, const syntax::Expr* expr, const std::string& path, uint32_t depth)
{
	using namespace syntax;
	if (!step(depth) || !expr)
		return;
	switch (expr->kind)
	{
	case ExprKind::Call:
	{
		const auto* call = static_cast<const CallExpr*>(expr);
		if (!expr->facts || !(expr->facts->flags & kDirectCall) || !expr->facts->entity ||
			expr->facts->entity->kind != EntityKind::Function || !call->callee || call->callee->kind != ExprKind::Id)
			unknown("unsupported-call");
		else if (uses_.size() == max_rows)
		{
			limit();
			return;
		}
		else
			uses_.push_back(Use{ caller, call, path });
		for (uint32_t i = 0; i < call->arguments.size && !truncated_; ++i)
			calls(caller, call->arguments[i], path + "." + number(i), depth + 1);
		break;
	}
	case ExprKind::Paren:
		calls(caller, static_cast<const ParenExpr*>(expr)->inner, path, depth + 1);
		break;
	case ExprKind::Unary:
		calls(caller, static_cast<const UnaryExpr*>(expr)->operand, path + ".u", depth + 1);
		break;
	case ExprKind::Binary:
	{
		const auto* b = static_cast<const BinaryExpr*>(expr);
		calls(caller, b->left, path + ".l", depth + 1);
		calls(caller, b->right, path + ".r", depth + 1);
		break;
	}
	case ExprKind::Conditional:
	{
		const auto* c = static_cast<const ConditionalExpr*>(expr);
		calls(caller, c->condition, path + ".if", depth + 1);
		calls(caller, c->then_expr, path + ".then", depth + 1);
		calls(caller, c->else_expr, path + ".else", depth + 1);
		break;
	}
	case ExprKind::Id:
	case ExprKind::Literal:
	case ExprKind::KeywordLiteral:
	case ExprKind::Sizeof:
		break;
	default:
		unknown("unobserved-expression");
		break;
	}
}

inline void Declarations::statements(
	const FunctionEntity* caller, const syntax::Stmt* stmt, const std::string& path, uint32_t depth)
{
	using namespace syntax;
	if (!step(depth) || !stmt)
		return;
	switch (stmt->kind)
	{
	case StmtKind::Compound:
	{
		uint32_t index = 0;
		for (const auto* child : static_cast<const CompoundStmt*>(stmt)->items)
		{
			if (truncated_)
				return;
			statements(caller, child, path + "." + number(index++), depth + 1);
		}
		break;
	}
	case StmtKind::Return:
		calls(caller, static_cast<const ValueStmt*>(stmt)->value, path, depth + 1);
		break;
	case StmtKind::Expression:
		calls(caller, static_cast<const ExpressionStmt*>(stmt)->expression, path, depth + 1);
		break;
	default:
		unknown("unobserved-statement");
		break;
	}
}

inline void Declarations::walk(
	const syntax::Decl* decl, const Scope* parent, uint32_t depth, const syntax::TemplateDecl* pattern)
{
	using namespace syntax;
	if (!step(depth) || !decl || !include(decl->location))
		return;
	switch (decl->kind)
	{
	case DeclKind::Empty:
	case DeclKind::StaticAssert:
		break;
	case DeclKind::Namespace:
	{
		const auto* ns = static_cast<const NamespaceDecl*>(decl);
		const auto* scope = namespace_scope(parent, *ns);
		if (!scope)
		{
			if (!truncated_)
				unknown("unbound-namespace");
			break;
		}
		for (auto* child : ns->declarations)
		{
			if (truncated_)
				return;
			walk(child, scope, depth + 1);
		}
		break;
	}
	case DeclKind::Template:
	case DeclKind::ConstrainedTemplate:
	{
		const auto* t = static_cast<const TemplateDecl*>(decl);
		walk(t->declaration, parent, depth + 1, t);
		break;
	}
	case DeclKind::Class:
		record(static_cast<const ClassDecl*>(decl)->specifier, parent, pattern);
		break;
	case DeclKind::Function:
	{
		const auto* d = static_cast<const FunctionDecl*>(decl);
		const auto* entity = d->declared ? d->declared->entity : nullptr;
		if (!entity || entity->kind != EntityKind::Function)
		{
			unknown("unbound-function");
			break;
		}
		const auto* fn = static_cast<const FunctionEntity*>(entity);
		function(fn, d->location, pattern, d->declarator);
		if (!pattern && declarations_.count(fn) && fn->body)
			statements(fn, fn->body->body, "body", 0);
		break;
	}
	case DeclKind::Simple:
	{
		const auto* d = static_cast<const SimpleDecl*>(decl);
		for (const auto& s : d->specifiers)
		{
			if (!step())
				return;
			record(s, parent, pattern);
		}
		for (const auto& item : d->declarators)
		{
			if (!step())
				return;
			const auto* entity = item.declared ? item.declared->entity : nullptr;
			if (!entity)
			{
				unknown("unbound-declaration");
				continue;
			}
			if (entity->kind == EntityKind::Function)
			{
				function(static_cast<const FunctionEntity*>(entity), d->location, pattern, item.declarator);
			}
			else if (entity->kind == EntityKind::Variable)
			{
				const auto* t = entity->type ? entity->type->canonical : nullptr;
				if (t && t->kind == TypeKind::Class && t->entity && t->entity->kind == EntityKind::Class)
				{
					const auto* cls = static_cast<const ClassEntity*>(t->entity);
					const auto* primary = cls->templ ? cls->templ->pattern : nullptr;
					if (!primary || !primary->templ)
						continue;
					const auto* definition = primary->templ->definition;
					const auto found = pending_.find(definition);
					if (found != pending_.end())
					{
						layout(primary, definition->name->location, found->second);
						pending_.erase(found);
					}
					if (patterns_.count(primary))
						layout(cls, d->location);
					else
						unknown("untracked-class-template");
				}
			}
		}
		break;
	}
	default:
		unknown("unobserved-declaration");
		break;
	}
}

inline void Declarations::write(std::ostream& out)
{
	if (!graph_ || !graph_->global)
		unknown("no-semantic-graph");
	else if (source_.empty() || source_.size() > 4096)
		unknown("invalid-source-identity");
	else
	{
		for (auto* d : unit_.tree().declarations)
		{
			if (truncated_)
				break;
			walk(d, graph_->global, 0);
		}
		if (!pending_.empty())
			unknown("unobserved-class-template");
		for (const auto& call : uses_)
		{
			if (!step())
				break;
			use(call);
		}
	}
	out << ",\"declarationObservations\":{\"schema\":\"cxc.native-observed-declarations.v1\","
		   "\"scope\":\"main-file\",\"reusable\":false,\"truncated\":"
		<< boolean(truncated_) << ",\"work\":{\"nodes\":" << nodes_ << ",\"rowBytes\":" << bytes_
		<< ",\"rows\":" << rows_ << ",\"bindings\":" << bindings_ << ",\"skipped\":" << skipped_
		<< ",\"fields\":" << fields_ << ",\"maxDepth\":" << peak_ << "},\"unknown\":[";
	bool comma = false;
	for (const auto& reason : unknown_)
	{
		if (comma)
			out << ',';
		editor_dump_detail::WriteString(out, reason);
		comma = true;
	}
	out << "],\"records\":[" << records_ << "],\"functions\":[" << functions_ << "],\"instances\":[" << instances_
		<< "],\"calls\":[" << calls_ << "]}";
}

} // namespace observed

void write_declaration_observations(
	std::ostream& out, const syntax::SyntaxUnit& unit, const SemanticGraph* graph, const std::string& source)
{
	observed::Declarations(unit, graph, source).write(out);
}

} // namespace sema::native_impact_detail
