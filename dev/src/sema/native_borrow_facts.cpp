// SPDX-License-Identifier: Apache-2.0
#include "sema/native_borrow_facts.hpp"
#include "lex/identifier_table.h"
#include "sema/string_literals.h"
#include "sema/conversions.h"
#include "sema/editor_json_bytes.h"
#include "sema/editor_location.h"
#include "sema/expression_facts.h"
#include "sema/function_records.h"
#include "sema/integral_arithmetic.h"
#include "sema/semantic_unit.h"
#include "sema/template_records.h"
#include "syntax/syntax_unit.h"

#include <cstdint>
#include <ostream>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace sema::native_borrow_detail {

// Opt-in observations for local SDK views, independent of Strict admission.
// Resolve storage by the checked entity, never by the spelling of a variable.
// The lexical block, rather than a comparison of presumed line numbers,
// establishes when an automatic array ceases to exist.
class BorrowFacts
{
	using Entities = std::unordered_map<const Entity*, uint32_t>;
	struct Region
	{
		const syntax::CompoundStmt* block;
		uint32_t declaration;
		bool ended;
	};
	struct View
	{
		const ClassEntity* type;
		const char* kind;
		size_t active; // one-based loan index, zero before first binding
	};
	struct Reader
	{
		uint32_t callee, call, access;
	};
	struct Change
	{
		const char* operation;
		uint32_t at;
		uint64_t destination;
	};
	struct CheckedIndex
	{
		uint32_t parameter = 0, condition = 0, index = 0, limit = 0;
		uint64_t upper = 0; // exclusive
		const char* lower = nullptr;
	};
	struct Loan
	{
		uint32_t function, view, owner;
		const char* kind;
		const Entity* storage;
		uint64_t bound, extent;
		uint32_t origin, borrow, end;
		uint32_t reads = 0, last = kNoLocation, violation = kNoLocation;
		const char* issue = nullptr;
		uint64_t holder = 0;
		uint32_t field = 0;
		const char* container = nullptr;
		const Type* element = nullptr;
		const char* invalidation = nullptr;
		std::vector<Change> changes = {};
		std::vector<Reader> readers = {};
		uint32_t temporary = 0, materialization = kNoLocation;
		CheckedIndex check = {};
	};
	struct Unknown
	{
		uint32_t function, location;
		const char* reason;
	};
	const syntax::SyntaxUnit& unit_;
	const Scope* global_;
	const Entities& ids_;
	const FunctionEntity* current_ = nullptr;
	std::unordered_map<const Entity*, Region> regions_;
	std::vector<const Entity*> live_;
	std::unordered_map<const Entity*, View> views_;
	std::vector<Loan> loans_;
	std::vector<Unknown> unknown_;
	size_t nodes_ = 0;
	bool truncated_ = false;

	uint32_t id(const Entity* e) const
	{
		const auto found = ids_.find(e);
		return found == ids_.end() ? 0 : found->second;
	}
	static bool named(const Entity* entity, std::string_view name)
	{
		return entity && entity->name && std::string_view(entity->name->spelling, entity->name->length) == name;
	}
	const char* kind(const ClassEntity* cls) const
	{
		if (!cls || !cls->templ || cls->templ->role != TemplateRole::Specialization || cls->templ->dependent ||
			cls->templ->explicit_specialization || cls->templ->argument_count != 2)
			return nullptr;
		const auto* primary = cls->templ->pattern;
		if (!primary || !primary->owner || primary->owner->kind != ScopeKind::Namespace ||
			primary->owner->parent != global_ || !named(primary->owner->entity, "std"))
			return nullptr;
		if (named(primary, "basic_string_view"))
			return "basic_string_view";
		if (named(primary, "span"))
			return "span";
		return nullptr;
	}
	static const FunctionEntity* function(const Entity* entity)
	{
		return entity && entity->kind == EntityKind::Function ? static_cast<const FunctionEntity*>(entity) : nullptr;
	}
	static const Entity* variable(const syntax::Expr* expr)
	{
		if (!expr || expr->kind != syntax::ExprKind::Id || !expr->facts)
			return nullptr;
		const auto* entity = expr->facts->entity;
		return entity && entity->kind == EntityKind::Variable ? entity : nullptr;
	}
	static bool automatic(const VariableEntity& v)
	{
		return !v.is_static && !v.is_thread_local && !v.is_extern && !v.member && !v.structured_binding &&
			!v.init_capture && v.owner && (v.owner->kind == ScopeKind::Block || v.owner->kind == ScopeKind::Function);
	}
	static bool integer(const syntax::Expr* expr, uint64_t& n)
	{
		if (!expr || expr->kind != syntax::ExprKind::Literal || !expr->facts || !expr->facts->type)
			return false;
		const auto* type = expr->facts->type->canonical;
		if (!type || type->kind != TypeKind::Fundamental || IsFloatingFundamental(type->fundamental) ||
			type->fundamental == FundamentalType::Int128 || type->fundamental == FundamentalType::UnsignedInt128)
			return false;
		n = expr->facts->value;
		return true;
	}
	bool unknown(const char* reason, uint32_t at)
	{
		unknown_.push_back({ id(current_), at, reason });
		return false;
	}
	// Check that the selected constructor directly transfers both of its
	// parameters into this specialization's pointer and count fields.
	static bool stores_range(const FunctionEntity* ctor, const ClassEntity* cls)
	{
		if (!ctor || !ctor->constructor || ctor->owner != cls->scope || !ctor->scope || ctor->init_count != 2 ||
			!ctor->inits || !cls->members || !cls->members->next || cls->members->next->next || cls->bases)
			return false;
		const auto* param = ctor->scope->bindings;
		const auto* member = cls->members;
		for (unsigned i = 0; i < 2; ++i)
		{
			const auto& init = ctor->inits[i];
			if (!param || param->kind != BindingKind::Parameter || !param->entity || init.member != member ||
				!init.mem_initializer || init.mem_initializer->arguments.size != 1 ||
				!named(member->variable, i ? "count_" : "pointer_") || !member->variable->type || !param->type ||
				param->type->canonical != member->variable->type->canonical ||
				param->type->canonical->kind != (i ? TypeKind::Fundamental : TypeKind::Pointer))
				return false;
			const auto* from = init.mem_initializer->arguments[0];
			if (!from || from->kind != syntax::ExprKind::Id || !from->facts || from->facts->entity != param->entity)
				return false;
			member = member->next;
			param = param->next;
		}
		return true;
	}
	// Private to BorrowFacts. A storage identity is a pair of actual typed
	// entity IDs (local object, optional immediate non-overlapping member).
	// A transfer changes which block owns the allocation, not its elements.
	struct Container
	{
		const ClassEntity* type;
		const syntax::CompoundStmt* block;
		const char* kind;
		uint32_t origin;
		uint64_t size;
		bool ended = false;
		uint32_t temporary = 0, materialization = kNoLocation;
	};
	std::unordered_map<uint64_t, Container> containers_;
	std::vector<uint64_t> holders_;
	size_t changes_ = 0;
	uint64_t key(const Entity* object, const Entity* field = nullptr) const
	{
		if (!id(object) || (field && !id(field)))
			return 0;
		return (uint64_t(id(object)) << 32) | id(field);
	}
	uint64_t path(const syntax::Expr* expr) const
	{
		if (!expr || !expr->facts)
			return 0;
		if (expr->kind == syntax::ExprKind::Id)
			return key(variable(expr));
		if (expr->kind != syntax::ExprKind::Member)
			return 0;
		const auto& field = static_cast<const syntax::MemberExpr&>(*expr);
		const auto* base = variable(field.base);
		const auto* record = base && base->type ? ClassOf(base->type) : nullptr;
		const auto* member = expr->facts->entity;
		if (field.op != TokenKind::OP_DOT || !record || !member || member->kind != EntityKind::Variable ||
			member->owner != record->scope || !static_cast<const VariableEntity*>(member)->member)
			return 0;
		return key(base, member);
	}
	static bool runtime(const Scope* scope)
	{
		return scope && scope->kind == ScopeKind::Namespace && named(scope->entity, "rt") && scope->parent &&
			named(scope->parent->entity, "cx");
	}
	const char* container(const ClassEntity* cls) const
	{
		if (!cls || !cls->templ || cls->templ->role != TemplateRole::Specialization || cls->templ->dependent ||
			!cls->members || cls->members->next || cls->bases || !named(cls->members->variable, "storage_"))
			return nullptr;
		const auto* primary = cls->templ->pattern;
		if (!primary || !primary->owner || primary->owner->parent != global_ || !named(primary->owner->entity, "std") ||
			!cls->members->variable->type)
			return nullptr;
		const auto* backing = ClassOf(cls->members->variable->type);
		if (!backing || !backing->owner)
			return nullptr;
		if (named(primary, "basic_string") && cls->templ->argument_count == 3 && named(backing, "owned_char_storage") &&
			runtime(backing->owner))
			return "basic_string";
		if (named(primary, "vector") && cls->templ->argument_count == 2 && named(backing, "owner") &&
			named(backing->owner->entity, "finite_vector_detail") && runtime(backing->owner->parent) &&
			cls->templ->arguments && cls->templ->arguments[0]->canonical->kind == TypeKind::Fundamental)
			return "vector";
		return nullptr;
	}
	static bool text_size(const syntax::Expr* expr, uint64_t& size)
	{
		if (!expr || expr->kind != syntax::ExprKind::Literal)
			return false;
		if (!expr->facts || !expr->facts->type)
			return false;
		const auto* type = expr->facts->type->canonical;
		if (type->kind != TypeKind::Array || type->bound > 65536)
			return false;
		StringLiteralFacts facts{};
		std::vector<uint64_t> scratch;
		const auto text = ReadStringCodeUnits(static_cast<const syntax::LiteralExpr&>(*expr), scratch, &facts);
		if (!text || facts.suffix_length || facts.element != FundamentalType::Char || text.size() != type->bound)
			return false;
		size = 0;
		while (size < text.size() && text[size])
			++size;
		return size < text.size();
	}
	static const syntax::Expr* move_operand(const syntax::Expr* expr)
	{
		if (!expr || expr->kind != syntax::ExprKind::Call || !expr->facts || !(expr->facts->flags & kDirectCall) ||
			expr->facts->category != ValueCategory::XValue)
			return nullptr;
		const auto* fn = function(expr->facts->entity);
		const auto& args = static_cast<const syntax::CallExpr*>(expr)->arguments;
		if (!fn || !fn->instantiated || !runtime(fn->owner) || !named(fn, "move") || args.size != 1 ||
			fn->type->canonical->element->kind != TypeKind::RValueReference)
			return nullptr;
		return args[0];
	}
	static bool transfers_storage(const FunctionEntity* ctor, const ClassEntity* cls)
	{
		if (!ctor->scope || ctor->init_count != 1 || !ctor->inits || !ctor->nothrow)
			return false;
		const auto& storage = ctor->inits[0];
		if (storage.member != cls->members || !storage.constructor ||
			storage.constructor->copy_kind != CopyKind::MoveConstructor || !storage.mem_initializer ||
			storage.mem_initializer->arguments.size != 1)
			return false;
		const auto* expr = move_operand(storage.mem_initializer->arguments[0]);
		if (!expr || expr->kind != syntax::ExprKind::Member || !expr->facts ||
			expr->facts->entity != storage.member->variable)
			return false;
		const auto* base = static_cast<const syntax::MemberExpr*>(expr)->base;
		const auto* source = ctor->scope->bindings;
		return source && source->kind == BindingKind::Parameter && base && base->facts &&
			base->facts->entity == source->entity;
	}
	bool change(uint64_t from, uint64_t to, const char* operation, uint32_t at, bool transfer = false,
		const char* invalidation = nullptr)
	{
		for (const auto& item : views_)
		{
			if (!item.second.active)
				continue;
			auto& loan = loans_[item.second.active - 1];
			if (loan.holder != from || loan.invalidation)
				continue;
			if (++changes_ > 2048)
				return unknown("observation-budget", at);
			loan.changes.push_back({ operation, at, to });
			if (transfer)
			{
				loan.holder = to;
				loan.end = containers_.find(to)->second.block->items.closing_location;
			}
			loan.invalidation = invalidation;
		}
		return true;
	}
	bool establish(uint64_t k, const ClassEntity* cls, const char* kind, const syntax::CompoundStmt& scope, uint32_t at)
	{
		if (!k || !scope.items.closing_location || containers_.size() >= 256 ||
			!containers_.emplace(k, Container{ cls, &scope, kind, at, 0 }).second)
			return unknown("untracked-storage", at);
		holders_.push_back(k);
		return true;
	}
	bool local_owner(
		const VariableEntity* object, const syntax::Initializer* init, const syntax::CompoundStmt& scope, uint32_t at)
	{
		using namespace syntax;
		const auto* cls = ClassOf(object->type);
		const auto* ctor = object->constructor;
		if (!cls || !ctor || !ctor->constructor || ctor->owner != cls->scope)
			return unknown("untracked-local", at);
		const auto* category = container(cls);
		if (!category)
		{
			// Only direct default-initialized fields. Do not conflate two
			// instances of the same record or infer aliases through unions.
			if (init || cls->key == TokenKind::KW_UNION || cls->bases || !cls->members || !ctor->implicit ||
				!ctor->inits)
				return unknown("untracked-local", at);
			uint32_t i = 0;
			for (const auto* field = cls->members; field; field = field->next, ++i)
			{
				const auto* member = field->variable;
				if (!member || member->kind != EntityKind::Variable || !member->type || field->overlapping ||
					static_cast<const VariableEntity*>(member)->member_initializer || i >= ctor->init_count ||
					ctor->inits[i].member != field || !ctor->inits[i].constructor)
					return unknown("untracked-field", at);
				const auto* type = ClassOf(member->type);
				const auto* tag = container(type);
				if (!tag || ctor->inits[i].constructor->owner != type->scope)
					return unknown("untracked-field", at);
				if (!establish(key(object, member), type, tag, scope, at))
					return false;
			}
			return true;
		}
		const auto slot = key(object);
		if (!establish(slot, cls, category, scope, at))
			return false;
		auto& owner = containers_.find(slot)->second;
		if (!init)
			return true;
		auto* value = init->expression;
		const auto* list = value && value->kind == ExprKind::BracedInit ? static_cast<const BracedInitList*>(value)
																		: nullptr;
		Slice<Expr*> args = init->arguments;
		if (list)
			args = list->elements;
		else if (init->kind == InitializerKind::Assign && value)
			args = { &value, 1 };
		if (ctor->copy_kind == CopyKind::MoveConstructor || ctor->copy_kind == CopyKind::CopyConstructor)
		{
			if (args.size != 1)
				return unknown("untracked-transfer", at);
			const auto* operand = move_operand(args[0]);
			const auto src = path(operand ? operand : args[0]);
			const auto previous = containers_.find(src);
			if (previous == containers_.end() || src == slot || previous->second.type != cls || previous->second.ended)
				return unknown("untracked-transfer", at);
			owner.size = previous->second.size;
			if (ctor->copy_kind == CopyKind::CopyConstructor)
				return change(src, slot, "copy-construction", at);
			if (!operand || !transfers_storage(ctor, cls))
				return unknown("untracked-transfer", at);
			previous->second.size = 0;
			return change(src, slot, "move-construction", at, true);
		}
		return initial_size(owner, ctor, args, list != nullptr, init->kind == InitializerKind::Parenthesized, at);
	}
	bool initial_size(Container& owner, const FunctionEntity* ctor, syntax::Slice<syntax::Expr*> args, bool list,
		bool parenthesized, uint32_t at)
	{
		using namespace syntax;
		if (std::string_view(owner.kind) == "basic_string" && args.size == 1 && text_size(args[0], owner.size))
			return true;
		if (std::string_view(owner.kind) == "vector" && list)
		{
			for (const auto* element : args)
			{
				uint64_t n = 0;
				if (!integer(element, n))
					return unknown("unknown-container-size", at);
			}
			owner.size = args.size;
			return true;
		}
		if (parenthesized && (args.size == 1 || args.size == 2) && !ctor->templated &&
			ctor->type->canonical->param_count && ctor->type->canonical->params[0]->kind == TypeKind::Fundamental &&
			integer(args[0], owner.size) && (args.size == 1 || args[1]->kind == ExprKind::Literal))
			return true;
		return unknown("unknown-container-size", at);
	}
	// The view conversion does not extend this prvalue. A direct binding
	// to a local const reference does, provided there is no intervening
	// user conversion, pointer, returned reference or borrowed parameter.
	bool materialize(const syntax::Expr* expr, Container& result, uint32_t at)
	{
		using namespace syntax;
		if (!expr || expr->kind != ExprKind::FunctionalCast || !expr->facts || !expr->facts->type ||
			expr->facts->category != ValueCategory::PRValue)
			return unknown("untracked-temporary", at);
		const auto* cls = ClassOf(expr->facts->type);
		const auto* ctor = function(expr->facts->entity);
		const auto* tag = container(cls);
		if (!tag || !ctor || !id(ctor) || !ctor->constructor || ctor->owner != cls->scope || !cls->destructor ||
			ctor->copy_kind == CopyKind::CopyConstructor || ctor->copy_kind == CopyKind::MoveConstructor)
			return unknown("untracked-temporary", at);
		const auto& cast = static_cast<const FunctionalCastExpr&>(*expr);
		result = { cls, nullptr, tag, expr->location, 0, false, id(ctor), expr->location };
		return initial_size(result, ctor, cast.braced ? cast.braced->elements : cast.arguments, cast.braced != nullptr,
			!cast.braced, at);
	}
	bool extended_owner(
		const Entity* object, const syntax::Initializer* init, const syntax::CompoundStmt& scope, uint32_t at)
	{
		const auto* ref = object->type->canonical;
		const auto* e = init && init->kind == syntax::InitializerKind::Assign ? init->expression : nullptr;
		const auto* c = e && e->facts ? e->facts->conversion : nullptr;
		if (ref->element->cv != kConst || !c || c->form != ConversionForm::Reference || c->constructor || c->argument ||
			c->after || !c->target || c->target->canonical != ref || !e->facts->type ||
			ClassOf(ref->element) != ClassOf(e->facts->type))
			return unknown("untracked-local", at);
		Container temp{};
		if (!materialize(e, temp, at))
			return false;
		const auto slot = key(object);
		if (!establish(slot, temp.type, temp.kind, scope, at))
			return false;
		auto& owner = containers_.find(slot)->second;
		owner.size = temp.size;
		owner.temporary = temp.temporary;
		owner.materialization = temp.materialization;
		return true;
	}
	bool temporary_data(const Entity* view, View& state, syntax::Slice<syntax::Expr*> args, uint32_t at)
	{
		using namespace syntax;
		const auto& call = static_cast<const CallExpr&>(*args[0]);
		auto* fn = call.facts ? function(call.facts->entity) : nullptr;
		if (!fn || !(call.facts->flags & kDirectCall) || !named(fn, "data") || !call.arguments.empty() ||
			!call.callee || call.callee->kind != ExprKind::Member)
			return unknown("untracked-storage", at);
		const auto& member = static_cast<const MemberExpr&>(*call.callee);
		Container temp{};
		if (!materialize(member.base, temp, at))
			return false;
		if (member.op != TokenKind::OP_DOT || fn->owner != temp.type->scope)
			return unknown("untracked-storage", at);
		return borrow_container(0, view, state, args, at, false, &temp);
	}
	uint64_t call_owner(const syntax::Expr* expr, std::string_view method) const
	{
		if (!expr || expr->kind != syntax::ExprKind::Call || !expr->facts || !(expr->facts->flags & kDirectCall))
			return 0;
		const auto& call = static_cast<const syntax::CallExpr&>(*expr);
		const auto* fn = function(expr->facts->entity);
		if (!fn || !named(fn, method) || !call.callee || call.callee->kind != syntax::ExprKind::Member ||
			!call.arguments.empty())
			return 0;
		const auto& member = static_cast<const syntax::MemberExpr&>(*call.callee);
		const auto slot = path(member.base);
		const auto found = containers_.find(slot);
		if (!slot || found == containers_.end() || found->second.ended || fn->owner != found->second.type->scope ||
			member.op != TokenKind::OP_DOT)
			return 0;
		return slot;
	}
	// The SDK string conversion and vector constructor each forward the
	// same owner's data() and size(). Verify the actual selected body or
	// delegating initializer before accepting an implicit whole-range view.
	bool whole_range(
		const Entity* view, View& state, const FunctionEntity* ctor, const syntax::Expr* value, uint32_t at)
	{
		using namespace syntax;
		const auto slot = path(value);
		const auto source = containers_.find(slot);
		Container temp{};
		if (!slot && value && value->kind == ExprKind::FunctionalCast)
		{
			if (!materialize(value, temp, at))
				return false;
		}
		else if (source == containers_.end() || source->second.ended)
			return unknown("unsupported-view-construction", at);
		const auto* type = slot ? source->second.type : temp.type;
		Slice<Expr*> args{};
		const Entity* parameter = nullptr;
		if (ctor && ctor->owner == state.type->scope && ctor->scope && ctor->delegation &&
			stores_range(ctor->delegate, state.type))
		{
			const auto* first = ctor->scope->bindings;
			if (!first || first->kind != BindingKind::Parameter || !first->entity)
				return unknown("untracked-owner-conversion", at);
			parameter = first->entity;
			args = ctor->delegation->arguments;
		}
		else
		{
			const auto* conversion = value->facts ? value->facts->conversion : nullptr;
			const auto* op = conversion ? conversion->constructor : nullptr;
			if (!op || op->constructor || op->owner != type->scope || !op->body || !op->body->body ||
				op->body->body->items.size != 1 || op->body->body->items[0]->kind != StmtKind::Return ||
				ClassOf(op->type->canonical->element) != state.type)
				return unknown("untracked-owner-conversion", at);
			const auto* result = static_cast<const ValueStmt*>(op->body->body->items[0])->value;
			if (!result || result->kind != ExprKind::FunctionalCast || !result->facts ||
				!stores_range(function(result->facts->entity), state.type))
				return unknown("untracked-owner-conversion", at);
			args = static_cast<const FunctionalCastExpr*>(result)->arguments;
		}
		if (args.size != 2)
			return unknown("untracked-owner-conversion", at);
		for (unsigned i = 0; i < 2; ++i)
		{
			const auto* expr = args[i];
			if (!expr || expr->kind != ExprKind::Call || !expr->facts || !(expr->facts->flags & kDirectCall))
				return unknown("untracked-owner-conversion", at);
			const auto& call = static_cast<const CallExpr&>(*expr);
			const auto* accessor = function(expr->facts->entity);
			if (!accessor || accessor->owner != type->scope || !named(accessor, i ? "size" : "data") ||
				!call.arguments.empty())
				return unknown("untracked-owner-conversion", at);
			if (parameter)
			{
				const auto* base = call.callee && call.callee->kind == ExprKind::Member
					? static_cast<const MemberExpr*>(call.callee)->base
					: nullptr;
				if (!base || base->kind != ExprKind::Id || !base->facts || base->facts->entity != parameter)
					return unknown("untracked-owner-conversion", at);
			}
			else if (!(expr->facts->flags & kImplicitThis))
				return unknown("untracked-owner-conversion", at);
		}
		return borrow_container(slot, view, state, args, at, true, slot ? nullptr : &temp);
	}
	bool borrow_container(uint64_t slot, const Entity* view, View& state, syntax::Slice<syntax::Expr*> args,
		uint32_t at, bool forwarded = false, const Container* temp = nullptr)
	{
		const auto& owner = temp ? *temp : containers_.find(slot)->second;
		if (!args[0] || !args[0]->facts || !args[0]->facts->type)
			return unknown("untracked-storage", at);
		const auto* pointer = args[0]->facts->type->canonical;
		if (pointer->kind != TypeKind::Pointer || pointer->element->unqualified->kind != TypeKind::Fundamental)
			return unknown("untracked-storage", at);
		uint64_t n = owner.size;
		if (!forwarded && (!slot || call_owner(args[1], "size") != slot) && !integer(args[1], n))
			return unknown("untracked-extent", args[1]->location);
		if (loans_.size() >= 256)
			return unknown("observation-budget", at);
		loans_.push_back({ id(current_), id(view), static_cast<uint32_t>(slot >> 32), state.kind, nullptr, owner.size,
			n, owner.origin, at, owner.block ? owner.block->items.closing_location : kNoLocation });
		state.active = loans_.size();
		auto& loan = loans_.back();
		loan.holder = slot;
		loan.field = static_cast<uint32_t>(slot);
		loan.container = owner.kind;
		loan.temporary = owner.temporary;
		loan.materialization = owner.materialization;
		loan.element = pointer->element->unqualified;
		if (n > loan.bound)
		{
			loan.issue = "extent-exceeds-storage";
			loan.violation = args[1]->location;
		}
		return true;
	}
	bool assign_owner(const syntax::BinaryExpr& expr, uint64_t slot, const FunctionEntity* op)
	{
		auto& owner = containers_.find(slot)->second;
		if (!op || owner.ended || op->owner != owner.type->scope)
			return unknown("untracked-assignment", expr.location);
		if (op->copy_kind == CopyKind::MoveAssignment || op->copy_kind == CopyKind::CopyAssignment)
		{
			const auto* operand = move_operand(expr.right);
			const auto src = path(operand ? operand : expr.right);
			const auto previous = containers_.find(src);
			if (src == slot || previous == containers_.end() || previous->second.type != owner.type ||
				previous->second.ended)
				return unknown("untracked-transfer", expr.location);
			if (!change(slot, slot, "replace", expr.location, false, "read-after-possible-invalidation"))
				return false;
			owner.size = previous->second.size;
			if (op->copy_kind == CopyKind::CopyAssignment)
				return change(src, slot, "copy-assignment", expr.location);
			if (!operand || !op->nothrow)
				return unknown("untracked-transfer", expr.location);
			previous->second.size = 0;
			return change(src, slot, "move-assignment", expr.location, true);
		}
		if (std::string_view(owner.kind) != "basic_string" || !text_size(expr.right, owner.size))
			return unknown("untracked-assignment", expr.location);
		return change(slot, slot, "assign", expr.location, false, "read-after-possible-invalidation");
	}
	bool owner_call(const syntax::CallExpr& expr, const FunctionEntity* target)
	{
		using namespace syntax;
		const auto* cast = move_operand(&expr);
		if (cast && containers_.count(path(cast)))
			return true; // discarded cast, no consuming operation
		if (!expr.callee || expr.callee->kind != ExprKind::Member)
			return unknown("untracked-effect", expr.location);
		const auto& member = static_cast<const MemberExpr&>(*expr.callee);
		const auto slot = path(member.base);
		const auto found = containers_.find(slot);
		if (!slot || found == containers_.end() || found->second.ended || target->owner != found->second.type->scope)
			return unknown("untracked-effect", expr.location);
		auto& owner = found->second;
		if (named(target, "clear") && expr.arguments.empty())
		{
			owner.size = 0;
			return change(slot, slot, "clear", expr.location, false, "read-after-clear");
		}
		if (expr.arguments.size != 1)
			return unknown("untracked-effect", expr.location);
		uint64_t value = 0;
		if (!integer(expr.arguments[0], value))
			return unknown("untracked-effect", expr.location);
		if (named(target, "reserve"))
		{
			if (value <= owner.size)
				return true;
			return change(slot, slot, "reserve", expr.location, false, "read-after-possible-invalidation");
		}
		if (named(target, "push_back"))
		{
			++owner.size;
			return change(slot, slot, "push_back", expr.location, false, "read-after-possible-invalidation");
		}
		return unknown("untracked-effect", expr.location);
	}

	// Private to BorrowFacts. Require two terminating returns. No mutation or
	// other statement can intervene between the checked comparison and use.
	static const syntax::Expr* returned(const syntax::Stmt* stmt)
	{
		using namespace syntax;
		if (stmt && stmt->kind == StmtKind::Compound)
		{
			const auto& block = static_cast<const CompoundStmt&>(*stmt);
			if (block.items.size != 1)
				return nullptr;
			stmt = block.items[0];
		}
		return stmt && stmt->kind == StmtKind::Return ? static_cast<const ValueStmt*>(stmt)->value : nullptr;
	}
	static bool fallback(const syntax::Expr* expr)
	{
		using namespace syntax;
		if (!expr || !expr->facts || expr->facts->flags & (kUserConverted | kUserLiteral | kOperatorCall))
			return false;
		if (expr->kind == ExprKind::Literal || expr->kind == ExprKind::KeywordLiteral)
			return true;
		if (expr->kind != ExprKind::Unary)
			return false;
		const auto& neg = static_cast<const UnaryExpr&>(*expr);
		uint64_t n = 0;
		return neg.op == TokenKind::OP_MINUS && integer(neg.operand, n);
	}
	static const syntax::BinaryExpr* builtin_test(const syntax::Expr* expr)
	{
		if (!expr || expr->kind != syntax::ExprKind::Binary || !expr->facts ||
			expr->facts->flags & (kDirectCall | kOperatorCall | kUserConverted))
			return nullptr;
		return static_cast<const syntax::BinaryExpr*>(expr);
	}
	static bool same_index(const syntax::Expr* operand, const Entity* parameter)
	{
		return operand && operand->kind == syntax::ExprKind::Id && operand->facts &&
			operand->facts->entity == parameter && !(operand->facts->flags & kUserConverted);
	}
	static bool size_of_view(const syntax::Expr* expr, const Entity* view, const ClassEntity* cls)
	{
		using namespace syntax;
		if (!expr || expr->kind != ExprKind::Call || !expr->facts || !(expr->facts->flags & kDirectCall))
			return false;
		const auto& call = static_cast<const CallExpr&>(*expr);
		const auto* fn = function(expr->facts->entity);
		if (!fn || fn->owner != cls->scope || !named(fn, "size") || !call.arguments.empty() || !call.callee ||
			call.callee->kind != ExprKind::Member)
			return false;
		const auto& callee = static_cast<const MemberExpr&>(*call.callee);
		return callee.op == TokenKind::OP_DOT && variable(callee.base) == view;
	}
	bool checked_return(const syntax::CompoundStmt& block, const syntax::IfStmt& test)
	{
		using namespace syntax;
		const auto n = block.items.size;
		const bool both = test.else_branch != nullptr;
		if (test.is_constexpr || test.consteval_kind != IfStmt::Consteval::None || test.condition.declaration ||
			(both ? block.items[n - 1] != &test : (n < 2 || block.items[n - 2] != &test)) ||
			current_->type->canonical->element->kind != TypeKind::Fundamental)
			return unknown("control-flow", test.location);
		const auto* yes = returned(test.then_branch);
		const auto* no = returned(both ? test.else_branch : block.items[n - 1]);
		const bool inside = yes && yes->kind == ExprKind::Subscript;
		const auto* access = inside ? yes : no;
		const auto* upper = builtin_test(test.condition.expression);
		if (!upper || !access || access->kind != ExprKind::Subscript || !fallback(inside ? no : yes))
			return unknown("control-flow", test.location);
		const auto& sub = static_cast<const SubscriptExpr&>(*access);
		const auto* index = sub.index && sub.index->facts ? sub.index->facts->entity : nullptr;
		const auto* view = variable(sub.base);
		const auto state = views_.find(view);
		IntegralKind input{};
		if (!index || index->kind != EntityKind::Parameter || !id(index) || !same_index(sub.index, index) ||
			!index->type || index->type->canonical->kind != TypeKind::Fundamental ||
			index->type->canonical->cv & kVolatile || !IntegralKindOf(index->type->canonical, input) || !input.bits ||
			input.bits > 64 || input.is_bool || state == views_.end() || !state->second.active)
			return unknown("untracked-index", access->location);
		const char* lower_proof = input.is_signed ? nullptr : "unsigned-type";
		if (upper->op == (inside ? TokenKind::OP_LAND : TokenKind::OP_LOR))
		{
			const auto* lower = builtin_test(upper->left);
			upper = builtin_test(upper->right);
			uint64_t zero = 0;
			if (!upper || !lower || lower->op != (inside ? TokenKind::OP_GE : TokenKind::OP_LT) ||
				!same_index(lower->left, index) || !integer(lower->right, zero) || zero)
				return unknown("untracked-lower-bound", test.location);
			// Comparing a signed index to unsigned zero cannot exclude negatives.
			IntegralKind compared{};
			const auto* conversion = lower->left->facts->conversion;
			if (input.is_signed &&
				(!conversion || !conversion->target || !IntegralKindOf(conversion->target, compared) ||
					!compared.is_signed))
				return unknown("untracked-lower-bound", lower->location);
			if (input.is_signed)
				lower_proof = "signed-comparison";
		}
		const bool inclusive = upper->op == (inside ? TokenKind::OP_LE : TokenKind::OP_GT);
		if (!same_index(upper->left, index) ||
			(!inclusive && upper->op != (inside ? TokenKind::OP_LT : TokenKind::OP_GE)))
			return unknown("untracked-upper-bound", upper->location);
		const auto& loan = loans_[state->second.active - 1];
		uint64_t limit = loan.extent;
		if (!size_of_view(upper->right, view, state->second.type))
		{
			IntegralKind literal{};
			if (!integer(upper->right, limit) || !IntegralKindOf(upper->right->facts->type, literal) ||
				(literal.is_signed && limit >> 63))
				return unknown("untracked-upper-bound", upper->right->location);
		}
		if (inclusive)
		{
			if (limit == uint64_t(-1))
				return unknown("untracked-upper-bound", upper->right->location);
			++limit;
		}
		if (!lower_proof)
		{
			// The converted range of every negative input must lie above
			// the admitting interval. A signed comparison alone cannot do so.
			IntegralKind compared{};
			const auto* c = upper->left->facts->conversion;
			if (!c || !c->target || !IntegralKindOf(c->target, compared) || compared.is_signed ||
				compared.bits < input.bits || compared.bits > 64 ||
				limit > ConvertIntegral(uint64_t(0) - (uint64_t(1) << (input.bits - 1)), compared))
				return unknown("untracked-lower-bound", test.location);
			lower_proof = "unsigned-conversion";
		}
		const unsigned bits = input.bits - (input.is_signed ? 1 : 0);
		if (bits < 64 && limit > (uint64_t(1) << bits))
			limit = uint64_t(1) << bits;
		if (!limit)
			return unknown("unreachable-index", access->location);
		const CheckedIndex check{ id(index), test.condition.expression->location, sub.index->location,
			upper->right->location, limit, lower_proof };
		return read(access, true, &check);
	}

	bool bind(
		const Entity* view, View& state, const FunctionEntity* ctor, syntax::Slice<syntax::Expr*> args, uint32_t at)
	{
		if (args.size == 1)
			return whole_range(view, state, ctor, args[0], at);
		if (args.size != 2 || !stores_range(ctor, state.type))
			return unknown("unsupported-view-construction", at);
		if (const auto slot = call_owner(args[0], "data"))
			return borrow_container(slot, view, state, args, at);
		if (args[0] && args[0]->kind == syntax::ExprKind::Call)
			return temporary_data(view, state, args, at);
		const auto* owner = variable(args[0]);
		const auto region = regions_.find(owner);
		if (region == regions_.end() || region->second.ended || !id(owner) || !args[0]->facts->conversion ||
			args[0]->facts->conversion->first != LvalueTransform::ArrayToPointer)
			return unknown("untracked-storage", at);
		uint64_t n = 0;
		if (!integer(args[1], n))
			return unknown("dynamic-extent", args[1]->location);
		const auto& storage = region->second;
		if (!storage.block->items.closing_location)
			return unknown("unavailable-scope-end", at);
		if (loans_.size() >= 256)
			return unknown("observation-budget", at);
		loans_.push_back({ id(current_), id(view), id(owner), state.kind, owner, owner->type->canonical->bound, n,
			storage.declaration, at, storage.block->items.closing_location });
		state.active = loans_.size();
		auto& loan = loans_.back();
		if (n > loan.bound)
		{
			loan.issue = "extent-exceeds-storage";
			loan.violation = args[1]->location;
		}
		return true;
	}
	bool assignment(const syntax::BinaryExpr& expr)
	{
		const auto* view = variable(expr.left);
		auto found = views_.find(view);
		const auto* op = expr.facts ? function(expr.facts->entity) : nullptr;
		const auto slot = path(expr.left);
		if (slot && containers_.count(slot))
			return assign_owner(expr, slot, op);
		if (found == views_.end() || !op || op->owner != found->second.type->scope ||
			(op->copy_kind != CopyKind::MoveAssignment && op->copy_kind != CopyKind::CopyAssignment) ||
			(!op->implicit && !op->defaulted) || !expr.right || expr.right->kind != syntax::ExprKind::FunctionalCast ||
			!expr.right->facts)
			return unknown("untracked-assignment", expr.location);
		const auto& cast = static_cast<const syntax::FunctionalCastExpr&>(*expr.right);
		return bind(view, found->second, function(cast.facts->entity), cast.arguments, expr.location);
	}
	bool read(const syntax::Expr* expr, bool returning = false, const CheckedIndex* check = nullptr)
	{
		using namespace syntax;
		if (!expr || expr->kind == ExprKind::Literal || expr->kind == ExprKind::KeywordLiteral)
			return true;
		if (expr->kind == ExprKind::Id && expr->facts && expr->facts->type &&
			expr->facts->type->canonical->kind == TypeKind::Fundamental)
			return true;
		if (returning && expr->kind == ExprKind::Id)
		{
			const auto found = views_.find(variable(expr));
			const auto* conversion = expr->facts ? expr->facts->conversion : nullptr;
			const auto* result = current_->type->canonical->element;
			if (found == views_.end() || !found->second.active || !result || ClassOf(result) != found->second.type ||
				!conversion || conversion->form != ConversionForm::Standard || !conversion->target ||
				ClassOf(conversion->target) != found->second.type)
				return unknown("unsupported-return", expr->location);
			// Trivial transfer of the view itself does not extend the array.
			auto& loan = loans_[found->second.active - 1];
			loan.last = expr->location;
			if (!loan.issue)
			{
				loan.issue = "escaping-local-view";
				loan.violation = expr->location;
			}
			return true;
		}
		const auto* target = expr->facts ? function(expr->facts->entity) : nullptr;
		if (!target || !(expr->facts->flags & kDirectCall))
			return unknown("unsupported-use", expr->location);
		if (expr->kind == ExprKind::Call &&
			((target->member && !named(target, "front") && !named(target, "back")) || move_operand(expr)))
			return owner_call(static_cast<const CallExpr&>(*expr), target);

		// Follow only a checked, by-value local view parameter forwarded
		// unchanged through a single return statement. No guessed summary
		// for an absent body, alias, overload, or recursive reader.
		const Expr* access = expr;
		const Entity* view = nullptr;
		const Entity* parameter = nullptr;
		std::vector<Reader> readers;
		while (access->kind == ExprKind::Call && !target->member)
		{
			const auto& call = static_cast<const CallExpr&>(*access);
			if (!id(target) || !target->defined || !target->scope || !target->body || target->body->try_block ||
				!target->body->body || target->body->body->items.size != 1 || target->contracts ||
				target->type->canonical->param_count != 1 || target->type->canonical->variadic ||
				target->type->canonical->element->kind != TypeKind::Fundamental || !call.callee ||
				call.callee->kind != ExprKind::Id || !call.callee->facts || call.callee->facts->entity != target ||
				call.arguments.size != 1 || !call.arguments[0] || call.arguments[0]->kind != ExprKind::Id ||
				!call.arguments[0]->facts || !call.arguments[0]->facts->type)
				return unknown("untracked-reader", access->location);
			const auto* type = ClassOf(target->type->canonical->params[0]);
			const auto* from = call.arguments[0]->facts->entity;
			const auto* binding = target->scope->bindings;
			if (!kind(type) || ClassOf(call.arguments[0]->facts->type) != type || !from ||
				(parameter && from != parameter) || !binding || binding->kind != BindingKind::Parameter ||
				!binding->entity || binding->entity->kind != EntityKind::Parameter)
				return unknown("untracked-reader", access->location);
			if (!parameter)
				view = from;
			parameter = binding->entity;
			const auto* stmt = target->body->body->items[0];
			if (!stmt || stmt->kind != StmtKind::Return)
				return unknown("untracked-reader", access->location);
			const auto* value = static_cast<const ValueStmt*>(stmt)->value;
			if (!value || !value->facts || !(value->facts->flags & kDirectCall) || !function(value->facts->entity))
				return unknown("untracked-reader", access->location);
			if (readers.size() >= 4 || ++changes_ > 2048)
				return unknown("reader-limit", access->location);
			for (const auto& edge : readers)
				if (edge.callee == id(target))
					return unknown("recursive-reader", access->location);
			readers.push_back({ id(target), access->location, value->location });
			access = value;
			target = function(value->facts->entity);
		}
		const Expr* receiver = nullptr;
		uint64_t index = 0;
		if (access->kind == ExprKind::Subscript && target->is_operator &&
			target->operator_token == TokenKind::OP_LSQUARE)
		{
			const auto& sub = static_cast<const SubscriptExpr&>(*access);
			receiver = sub.base;
			if (!check && !integer(sub.index, index))
				return unknown("dynamic-index", access->location);
		}
		else if (access->kind == ExprKind::Call && (named(target, "front") || named(target, "back")))
		{
			const auto& call = static_cast<const CallExpr&>(*access);
			if (call.callee && call.callee->kind == ExprKind::Member && call.arguments.empty())
				receiver = static_cast<const MemberExpr&>(*call.callee).base;
		}
		if (parameter)
		{
			if (!receiver || receiver->kind != ExprKind::Id || !receiver->facts || receiver->facts->entity != parameter)
				return unknown("untracked-reader", access->location);
		}
		else
			view = variable(receiver);
		const auto found = views_.find(view);
		if (found == views_.end() || !found->second.active || target->owner != found->second.type->scope)
			return unknown("untracked-view-use", access->location);
		auto& loan = loans_[found->second.active - 1];
		bool ended = false;
		const auto* element = loan.element;
		if (loan.temporary && !loan.holder)
		{
			// A local view can only be read in a subsequent full-expression.
			ended = true;
		}
		else if (loan.holder)
		{
			const auto holder = containers_.find(loan.holder);
			if (holder == containers_.end())
				return unknown("untracked-storage", expr->location);
			ended = holder->second.ended;
		}
		else
		{
			const auto storage = regions_.find(loan.storage);
			if (storage == regions_.end())
				return unknown("untracked-storage", expr->location);
			ended = storage->second.ended;
			element = loan.storage->type->canonical->element->unqualified;
		}
		const auto* result = target->type->canonical->element;
		if (!result || result->kind != TypeKind::LValueReference || result->element->unqualified != element)
			return unknown("unsupported-accessor", expr->location);
		for (const auto& reader : readers)
			loan.readers.push_back(reader);
		loan.last = expr->location;
		++loan.reads;
		if (check)
			loan.check = *check;
		if (!loan.issue && (ended || index >= loan.extent || loan.invalidation))
		{
			loan.issue = loan.invalidation
				? loan.invalidation
				: (ended ? (loan.temporary && !loan.holder ? "read-after-temporary" : "read-after-scope")
						 : "index-out-of-range");
			loan.violation = access->location;
		}
		if (check && !loan.issue && check->upper > loan.extent)
		{
			loan.issue = "possible-index-out-of-range";
			loan.violation = check->index;
		}
		if (returning && current_->type->canonical->element->is_reference())
		{
			const auto* binding = expr->facts->conversion;
			if (!binding || binding->form != ConversionForm::Reference || binding->temporary || !binding->target ||
				binding->target->canonical != current_->type->canonical->element)
				return unknown("unsupported-reference-return", expr->location);
			if (!loan.issue)
			{
				loan.issue = "escaping-element-reference";
				loan.violation = expr->location;
			}
		}
		return true;
	}
	bool declaration(const syntax::Decl* decl, const syntax::CompoundStmt& scope)
	{
		using namespace syntax;
		if (!decl || decl->kind != DeclKind::Simple)
			return unknown("unsupported-declaration", scope.location);
		for (const auto& item : static_cast<const SimpleDecl&>(*decl).declarators)
		{
			const auto* entity = item.declared ? item.declared->entity : nullptr;
			const auto* name = NameOfDeclarator(item.declarator);
			if (!entity || entity->kind != EntityKind::Variable || !entity->type || !name || name->components.empty() ||
				!id(entity) || !automatic(*static_cast<const VariableEntity*>(entity)))
				return unknown("untracked-local", decl->location);
			const auto at = name->last().location;
			const auto* type = entity->type->canonical;
			const auto* init = item.initializer;
			if (type->kind == TypeKind::Array && type->bound && type->element->kind == TypeKind::Fundamental)
			{
				if (init)
				{
					const auto* value = init->expression;
					if (!value)
						return unknown("unsupported-storage-initializer", at);
					if (value->kind == ExprKind::BracedInit)
					{
						for (const auto* e : static_cast<const BracedInitList&>(*value).elements)
							if (!read(e))
								return false;
					}
					else if (value->kind != ExprKind::Literal)
						return unknown("unsupported-storage-initializer", at);
				}
				regions_.emplace(entity, Region{ &scope, at, false });
				live_.push_back(entity);
			}
			else if (type->kind == TypeKind::Fundamental)
			{
				if (init && (init->kind != InitializerKind::Assign || !init->expression))
					return unknown("unsupported-initializer", at);
				if (init && !read(init->expression))
					return false;
			}
			else if (type->kind == TypeKind::LValueReference)
			{
				if (!extended_owner(entity, init, scope, at))
					return false;
			}
			else
			{
				const auto* cls = ClassOf(type);
				const auto* view_kind = kind(cls);
				if (!view_kind)
				{
					if (!local_owner(static_cast<const VariableEntity*>(entity), init, scope, at))
						return false;
					continue;
				}
				auto& state = views_[entity];
				state = { cls, view_kind, 0 };
				if (!init)
					continue;
				auto args = init->arguments;
				auto* assigned = init->expression;
				if (init->kind == InitializerKind::Assign && assigned)
					args = { &assigned, 1 };
				else if (init->kind == InitializerKind::Braced && init->expression &&
					init->expression->kind == ExprKind::BracedInit)
					args = static_cast<const BracedInitList*>(init->expression)->elements;
				else if (init->kind != InitializerKind::Parenthesized)
					return unknown("unsupported-view-construction", at);
				if (!bind(entity, state, static_cast<const VariableEntity*>(entity)->constructor, args, at))
					return false;
			}
		}
		return true;
	}
	bool block(const syntax::CompoundStmt& scope, unsigned depth)
	{
		using namespace syntax;
		const auto checkpoint = live_.size();
		const auto containers = holders_.size();
		for (const auto* stmt : scope.items)
		{
			if (depth > 32 || ++nodes_ > 16384)
				return unknown("observation-budget", stmt->location);
			switch (stmt->kind)
			{
			case StmtKind::Declaration:
				if (!declaration(static_cast<const DeclarationStmt*>(stmt)->declaration, scope))
					return false;
				break;
			case StmtKind::Compound:
				if (!block(*static_cast<const CompoundStmt*>(stmt), depth + 1))
					return false;
				break;
			case StmtKind::If:
				if (depth)
					return unknown("control-flow", stmt->location);
				return checked_return(scope, *static_cast<const IfStmt*>(stmt));
			case StmtKind::Expression:
			{
				const auto* e = static_cast<const ExpressionStmt*>(stmt)->expression;
				if (e && e->kind == ExprKind::Assign)
				{
					if (!assignment(*static_cast<const BinaryExpr*>(e)))
						return false;
				}
				else if (!read(e))
					return false;
				break;
			}
			case StmtKind::Return:
				if (depth || scope.items[scope.items.size - 1] != stmt)
					return unknown("control-flow", stmt->location);
				if (!read(static_cast<const ValueStmt*>(stmt)->value, true))
					return false;
				break;
			default:
				return unknown("control-flow", stmt->location);
			}
		}
		while (holders_.size() > containers)
		{
			containers_.find(holders_.back())->second.ended = true;
			holders_.pop_back();
		}
		while (live_.size() > checkpoint)
		{
			regions_.find(live_.back())->second.ended = true;
			live_.pop_back();
		}
		return true;
	}
	void point(std::ostream& out, uint32_t at) const
	{
		if (at == kNoLocation || !unit_.positions().has_diagnostic_location(at))
		{
			out << "null";
			return;
		}
		const auto p = editor_location(unit_.positions(), at);
		if (!p.hasPoint)
		{
			out << "null";
			return;
		}
		out << "{\"file\":";
		editor_dump_detail::WriteString(out, p.file);
		out << ",\"line\":" << p.line << ",\"column\":" << p.column << '}';
	}

public:
	BorrowFacts(const syntax::SyntaxUnit& unit, const SemanticGraph& graph, const Entities& ids)
		: unit_(unit), global_(graph.global), ids_(ids)
	{}
	void write(std::ostream& out, const std::vector<const Entity*>& entities)
	{
		using editor_dump_detail::WriteString;
		std::unordered_set<const FunctionEntity*> walked;
		for (const auto* entity : entities)
		{
			if (entity->kind != EntityKind::Variable || !entity->type || !kind(ClassOf(entity->type)))
				continue;
			const auto* scope = entity->owner;
			if (!scope || (scope->kind != ScopeKind::Block && scope->kind != ScopeKind::Function))
				continue;
			while (scope && scope->kind == ScopeKind::Block)
				scope = scope->parent;
			const auto* fn = scope ? function(scope->entity) : nullptr;
			if (!fn || !id(fn))
			{
				truncated_ = true;
				continue;
			}
			if (!walked.insert(fn).second)
				continue;
			if (walked.size() > 128 || nodes_ >= 16384)
			{
				truncated_ = true;
				break;
			}
			regions_.clear();
			live_.clear();
			views_.clear();
			containers_.clear();
			holders_.clear();
			current_ = fn;
			const auto checkpoint = loans_.size();
			if (!fn->body || !fn->body->body || fn->body->try_block)
				unknown("unsupported-function", kNoLocation);
			else if (block(*fn->body->body, 0))
				continue;
			// A later escape or conditional rebind can invalidate an earlier
			// claim about the last use. Drop this function's partial rows.
			loans_.resize(checkpoint);
		}
		bool has_containers = false;
		for (const auto& loan : loans_)
			if (loan.container)
				has_containers = true;
		out << ",\"borrowFacts\":{\"schema\":\"cxc.native-borrow-facts.v1\",\"scope\":";
		WriteString(out, has_containers ? "local-storage-views-v1" : "local-array-views-v1");
		out << ",\"truncated\":" << (truncated_ ? "true" : "false") << ",\"observations\":[";
		bool first = true;
		for (const auto& loan : loans_)
		{
			if (!first)
				out << ',';
			first = false;
			out << "{\"functionId\":" << loan.function << ",\"viewId\":" << loan.view << ",\"ownerId\":";
			if (loan.owner)
				out << loan.owner;
			else
				out << "null";
			out << ",\"viewKind\":";
			WriteString(out, loan.kind);
			out << ",\"ownerBound\":" << loan.bound << ",\"extent\":" << loan.extent << ",\"reads\":" << loan.reads;
			if (loan.container)
			{
				out << ",\"storageKind\":";
				WriteString(out, loan.container);
				out << ",\"ownerFieldId\":" << loan.field << ",\"holderId\":";
				if (loan.holder)
					out << (loan.holder >> 32);
				else
					out << "null";
				out << ",\"holderFieldId\":" << static_cast<uint32_t>(loan.holder) << ",\"changes\":[";
				bool next = false;
				for (const auto& change : loan.changes)
				{
					if (next)
						out << ',';
					next = true;
					out << "{\"operation\":";
					WriteString(out, change.operation);
					out << ",\"point\":";
					point(out, change.at);
					out << ",\"toId\":" << (change.destination >> 32)
						<< ",\"toFieldId\":" << static_cast<uint32_t>(change.destination) << '}';
				}
				out << ']';
			}
			if (loan.temporary)
			{
				out << ",\"temporary\":{\"constructorId\":" << loan.temporary << ",\"expression\":";
				point(out, loan.materialization);
				out << ",\"lifetimeEnd\":";
				WriteString(out, loan.owner ? "reference-scope" : "full-expression");
				out << '}';
			}
			if (loan.check.parameter)
			{
				out << ",\"checkedIndex\":{\"parameterId\":" << loan.check.parameter << ",\"condition\":";
				point(out, loan.check.condition);
				out << ",\"expression\":";
				point(out, loan.check.index);
				out << ",\"bound\":";
				point(out, loan.check.limit);
				out << ",\"nonnegativeBy\":";
				WriteString(out, loan.check.lower);
				out << ",\"upperExclusive\":" << loan.check.upper
					<< ",\"fits\":" << (loan.check.upper <= loan.extent ? "true" : "false") << ",\"counterexample\":";
				if (loan.check.upper > loan.extent)
					out << loan.extent;
				else
					out << "null";
				out << '}';
			}
			if (!loan.readers.empty())
			{
				out << ",\"readerCalls\":[";
				bool next = false;
				for (const auto& reader : loan.readers)
				{
					if (next)
						out << ',';
					next = true;
					out << "{\"calleeId\":" << reader.callee << ",\"call\":";
					point(out, reader.call);
					out << ",\"access\":";
					point(out, reader.access);
					out << '}';
				}
				out << ']';
			}
			out << ",\"origin\":";
			point(out, loan.origin);
			out << ",\"borrow\":";
			point(out, loan.borrow);
			out << ",\"ownerEnd\":";
			point(out, loan.end);
			out << ",\"lastUse\":";
			point(out, loan.last);
			out << ",\"issue\":";
			if (loan.issue)
				WriteString(out, loan.issue);
			else
				out << "null";
			out << ",\"violation\":";
			point(out, loan.violation);
			out << '}';
		}
		out << "],\"unknown\":[";
		first = true;
		for (const auto& x : unknown_)
		{
			if (!first)
				out << ',';
			first = false;
			out << "{\"functionId\":" << x.function << ",\"reason\":";
			WriteString(out, x.reason);
			out << ",\"point\":";
			point(out, x.location);
			out << '}';
		}
		out << ']';
		write_enum_checks(out, entities);
		out << '}';
	}
	// Value-domain observations are independent of loans. In particular,
	// enum-only translation units need no dummy view or consumer.
private:
	struct EnumBudget
	{
		size_t steps = 0, names = 0, rows = 0;
		bool truncated = false;
		bool step(unsigned depth)
		{
			if (depth > 48 || ++steps > 65536)
				truncated = true;
			return !truncated;
		}
	};
	struct Labels
	{
		std::unordered_map<uint64_t, uint32_t> values;
		uint32_t fallback = kNoLocation;
	};
	// Case constants have already undergone the switch's actual promotions.
	// Keep nested switches separate. Unsupported ranges/control must never
	// allow a partial set of labels to stand in for a complete one.
	static bool collect_cases(const syntax::Stmt* stmt, Labels& labels, EnumBudget& budget, unsigned depth)
	{
		using namespace syntax;
		if (!stmt)
			return true;
		if (!budget.step(depth))
			return false;
		while (stmt->kind == StmtKind::Case || stmt->kind == StmtKind::Default || stmt->kind == StmtKind::Labeled)
		{
			if (!budget.step(depth))
				return false;
			if (stmt->kind == StmtKind::Case)
			{
				const auto& c = static_cast<const CaseStmt&>(*stmt);
				if (c.range_end || !c.value || !c.value->facts || !c.value->facts->conversion ||
					!labels.values.emplace(c.converted, c.location).second)
					return false;
			}
			else if (stmt->kind == StmtKind::Default)
				labels.fallback = stmt->location;
			stmt = LabelBody(*stmt);
			if (!stmt)
				return false;
		}
		switch (stmt->kind)
		{
		case StmtKind::Compound:
			for (auto* item : static_cast<const CompoundStmt&>(*stmt).items)
				if (!collect_cases(item, labels, budget, depth + 1))
					return false;
			return true;
		case StmtKind::If:
		{
			const auto& test = static_cast<const IfStmt&>(*stmt);
			return collect_cases(RuntimeThen(test), labels, budget, depth + 1) &&
				collect_cases(RuntimeElse(test), labels, budget, depth + 1);
		}
		case StmtKind::Switch:
		case StmtKind::Expression:
		case StmtKind::Declaration:
		case StmtKind::Return:
		case StmtKind::Throw:
		case StmtKind::Break:
		case StmtKind::Continue:
		case StmtKind::Goto:
			return true;
		default:
			return false;
		}
	}
	void enum_row(
		std::ostream& out, uint32_t function_id, const syntax::ConditionalLoopStmt& sw, EnumBudget& budget) const
	{
		using editor_dump_detail::WriteString;
		const auto* cond = sw.condition.expression;
		const auto* facts = cond ? cond->facts : nullptr;
		if (!facts || !facts->type)
			return;
		const auto* type = facts->type->canonical;
		if (type->kind != TypeKind::Enum || !type->entity || type->entity->kind != EntityKind::Enum)
			return;
		const auto* en = static_cast<const EnumEntity*>(type->entity);
		const auto* definition = en->definition;
		if (budget.rows >= 128)
		{
			budget.truncated = true;
			return;
		}
		if (budget.rows++)
			out << ',';
		out << "{\"functionId\":" << function_id << ",\"switch\":";
		point(out, sw.location);
		out << ",\"condition\":";
		point(out, cond->location);
		out << ",\"enumOrigin\":";
		point(out, definition ? definition->location : kNoLocation);
		out << ",\"enumName\":";
		if (en->name && en->name->length <= 256)
			editor_dump_detail::WriteStringBytes(out, en->name->spelling, en->name->length);
		else
			out << "null";
		const auto skip = [&](const char* reason) {
			out << ",\"unknown\":";
			WriteString(out, reason);
			out << '}';
		};
		const auto* conversion = facts->conversion;
		IntegralKind promoted{}, base{};
		if (!en->defined || !definition || !definition->has_body || !en->underlying || !conversion ||
			!conversion->target || !IntegralKindOf(conversion->target, promoted) || promoted.bits > 64 ||
			!IntegralKindOf(en->underlying, base) || base.bits > 64 || facts->flags & kUserConverted)
			return skip("untracked-enum-domain");
		const auto members = definition->enumerators;
		if (members.size > 256 || budget.names + members.size > 1024)
		{
			budget.truncated = true;
			return skip("enum-budget");
		}
		budget.names += members.size;
		Labels labels;
		if (!collect_cases(sw.body, labels, budget, 0))
			return skip("untracked-case-labels");
		// Omitted enumerators do not necessarily occur in the ordinary
		// expression table. Resolve them from the enum's own bindings.
		std::unordered_map<const Identifier*, uint64_t> values;
		const auto* scope = en->scoped ? en->scope : en->owner;
		if (!scope)
			return skip("untracked-enum-scope");
		for (auto* b = scope->bindings; b && values.size() < members.size; b = b->next)
		{
			if (!budget.step(0))
				return skip("enum-budget");
			if (b->kind != BindingKind::Enumerator || !b->entity || b->entity->kind != EntityKind::Enumerator)
				continue;
			const auto* e = static_cast<const EnumeratorEntity*>(b->entity);
			if (e->enumeration != en)
				continue;
			if (e->value_dependent || e->extended_value || !e->name || e->name->length > 256)
				return skip("untracked-enumerator");
			values.emplace(e->name, ConvertIntegral(e->value.bits, promoted));
		}
		for (const auto& member : members)
			if (!values.count(member.name))
				return skip("untracked-enumerator");
		out << ",\"unknown\":null,\"default\":";
		point(out, labels.fallback);
		out << ",\"enumerators\":[";
		bool first = true, missing = false;
		for (const auto& member : members)
		{
			if (!first)
				out << ',';
			first = false;
			const auto bits = values.find(member.name)->second;
			const auto match = labels.values.find(bits);
			out << "{\"name\":";
			editor_dump_detail::WriteStringBytes(out, member.name->spelling, member.name->length);
			out << ",\"declaration\":";
			point(out, member.location);
			out << ",\"valueBits\":\"" << bits << "\",\"case\":";
			point(out, match == labels.values.end() ? kNoLocation : match->second);
			const bool absent = match == labels.values.end() && labels.fallback == kNoLocation;
			out << ",\"missing\":" << (absent ? "true" : "false") << '}';
			if (absent)
				missing = true;
		}
		out << "],\"issue\":" << (missing ? "\"missing-enumerator\"" : "null") << '}';
	}
	void scan_switches(
		std::ostream& out, uint32_t fn, const syntax::Stmt* stmt, EnumBudget& budget, unsigned depth) const
	{
		using namespace syntax;
		if (!stmt || !budget.step(depth))
			return;
		while (const auto* body = LabelBody(*stmt))
		{
			if (!budget.step(depth))
				return;
			stmt = body;
		}
		switch (stmt->kind)
		{
		case StmtKind::Compound:
			for (const auto* item : static_cast<const CompoundStmt&>(*stmt).items)
			{
				scan_switches(out, fn, item, budget, depth + 1);
				if (budget.truncated)
					return;
			}
			break;
		case StmtKind::If:
		{
			const auto& test = static_cast<const IfStmt&>(*stmt);
			scan_switches(out, fn, RuntimeThen(test), budget, depth + 1);
			scan_switches(out, fn, RuntimeElse(test), budget, depth + 1);
			break;
		}
		case StmtKind::Switch:
		case StmtKind::While:
		{
			const auto& selection = static_cast<const ConditionalLoopStmt&>(*stmt);
			if (stmt->kind == StmtKind::Switch)
				enum_row(out, fn, selection, budget);
			scan_switches(out, fn, selection.body, budget, depth + 1);
			break;
		}
		case StmtKind::For:
			scan_switches(out, fn, static_cast<const ForStmt&>(*stmt).body, budget, depth + 1);
			break;
		case StmtKind::Do:
			scan_switches(out, fn, static_cast<const DoStmt&>(*stmt).body, budget, depth + 1);
			break;
		case StmtKind::RangeFor:
			scan_switches(out, fn, static_cast<const RangeForStmt&>(*stmt).body, budget, depth + 1);
			break;
		default:
			break;
		}
	}
	void write_enum_checks(std::ostream& out, const std::vector<const Entity*>& entities) const
	{
		EnumBudget budget;
		out << ",\"enumCoverage\":{\"switches\":[";
		for (auto* entity : entities)
		{
			const auto* fn = function(entity);
			if (!fn || !id(fn) || !fn->defined || fn->templated || !fn->body || fn->body->try_block)
				continue;
			scan_switches(out, id(fn), fn->body->body, budget, 0);
			if (budget.truncated)
				break;
		}
		out << "],\"truncated\":" << (budget.truncated ? "true" : "false") << '}';
	}
};

void write_borrow_facts(std::ostream& out, const syntax::SyntaxUnit& unit, const SemanticGraph& graph,
	const std::unordered_map<const Entity*, uint32_t>& ids, const std::vector<const Entity*>& entities)
{
	BorrowFacts(unit, graph, ids).write(out, entities);
}

} // namespace sema::native_borrow_detail
