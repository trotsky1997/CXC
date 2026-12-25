#include "sema/analyzer.h"

#include "preprocess/preprocessor.h"
#include "sema/aggregates.h"
#include "sema/constant_interpreter.h"
#include "sema/vtable_records.h"

// The declaration rules of constexpr (7.1.5, 3.9p10): literal types, and
// what a constexpr function, constructor or variable requires of its
// types and initializations. A template's declaration is checked where its
// types do not depend on its parameters; an instantiated specialization is
// not checked again (the PA16 boundary: 7.1.5p6 makes a specialization that
// fails the rules merely not constexpr).
namespace sema {

namespace {

bool UserProvidedMember(const FunctionEntity* function)
{
	return !function->implicit && !function->defaulted && !function->deleted;
}

bool DefinesType(const syntax::DeclSpecifier& specifier)
{
	return specifier.kind == syntax::DeclSpecKind::Class ||
		(specifier.kind == syntax::DeclSpecKind::Enum && specifier.enum_specifier->has_body);
}

// N3485 [dcl.constexpr] permits these auxiliary declarations before C++14.
bool Cxx11ConstexprDeclaration(const syntax::Decl& decl)
{
	switch (decl.kind)
	{
	case syntax::DeclKind::StaticAssert:
	case syntax::DeclKind::UsingDeclaration:
	case syntax::DeclKind::UsingDirective:
		return true;
	case syntax::DeclKind::Alias:
		for (const auto& specifier : static_cast<const syntax::AliasDecl&>(decl).type->specifiers)
			if (DefinesType(specifier))
				return false;
		return true;
	case syntax::DeclKind::Simple:
	{
		bool is_typedef = false;
		for (const auto& specifier : static_cast<const syntax::SimpleDecl&>(decl).specifiers)
		{
			if (DefinesType(specifier))
				return false;
			is_typedef |= specifier.kind == syntax::DeclSpecKind::Keyword && specifier.keyword == TokenKind::KW_TYPEDEF;
		}
		return is_typedef;
	}
	default:
		return false;
	}
}

// Clang classifies loops and switch statements as hard grammar
// requirements in C++11. Warn about the remaining relaxed forms so
// system headers and scoped pragmas can admit them.
bool Cxx11ConstexprHardRequirement(syntax::StmtKind kind)
{
	return kind == syntax::StmtKind::Switch || kind == syntax::StmtKind::While || kind == syntax::StmtKind::Do ||
		kind == syntax::StmtKind::For || kind == syntax::StmtKind::RangeFor;
}

// Whether a constructor's plan initializes the subobject: a mem-initializer
// or brace-or-equal-initializer for it, or for a member of an anonymous
// member object (which initializes that object, 9.5p5, 12.6.2p8).
bool PlanInitializes(const SubobjectInit& init)
{
	if (init.mem_initializer != nullptr || init.default_initializer != nullptr)
		return true;
	for (uint32_t i = 0; i < init.inner_count; ++i)
	{
		if (PlanInitializes(init.inner[i]))
			return true;
	}
	return false;
}

// An array's element type (3.9.3p5: its cv-qualifiers), or the type.
const Type* ObjectType(const Type* type)
{
	while (type->kind == TypeKind::Array)
		type = type->element;
	return type;
}

bool ImplicitThis(const ExprFacts* facts)
{
	return facts != nullptr && (facts->flags & kImmediateValue) == 0 &&
		((facts->flags & kImplicitThis) != 0 ||
			((facts->flags & kUserConverted) != 0 && facts->original != nullptr &&
				(facts->original->flags & kImplicitThis) != 0));
}

// Whether a member's brace-or-equal-initializer may use the object it
// initializes (`this`, or a member named alone, 9.3.1p3) in a potentially
// evaluated operand; forms not examined are taken as using it.
bool UsesObject(const syntax::Expr& expr, uint32_t depth)
{
	const syntax::Expr* e = &expr;
	while (e->kind == syntax::ExprKind::Paren)
		e = static_cast<const syntax::ParenExpr*>(e)->inner;
	if (depth > 64 || ImplicitThis(e->facts))
		return true;
	switch (e->kind)
	{
	case syntax::ExprKind::Id:
	case syntax::ExprKind::Literal:
	case syntax::ExprKind::Sizeof:
	case syntax::ExprKind::SizeofPack:
	case syntax::ExprKind::TypeTrait:
	case syntax::ExprKind::BuiltinTrait:
		return false;
	case syntax::ExprKind::KeywordLiteral:
		return static_cast<const syntax::KeywordLiteralExpr*>(e)->keyword == TokenKind::KW_THIS;
	case syntax::ExprKind::Binary:
	case syntax::ExprKind::Assign:
		return UsesObject(*static_cast<const syntax::BinaryExpr*>(e)->left, depth + 1) ||
			UsesObject(*static_cast<const syntax::BinaryExpr*>(e)->right, depth + 1);
	case syntax::ExprKind::Unary:
	case syntax::ExprKind::Postfix:
		return UsesObject(*static_cast<const syntax::UnaryExpr*>(e)->operand, depth + 1);
	case syntax::ExprKind::Conditional:
	{
		const syntax::ConditionalExpr* choice = static_cast<const syntax::ConditionalExpr*>(e);
		return UsesObject(*choice->condition, depth + 1) || UsesObject(*choice->then_expr, depth + 1) ||
			UsesObject(*choice->else_expr, depth + 1);
	}
	case syntax::ExprKind::Subscript:
		return UsesObject(*static_cast<const syntax::SubscriptExpr*>(e)->base, depth + 1) ||
			UsesObject(*static_cast<const syntax::SubscriptExpr*>(e)->index, depth + 1);
	case syntax::ExprKind::Member:
		return UsesObject(*static_cast<const syntax::MemberExpr*>(e)->base, depth + 1);
	case syntax::ExprKind::Cast:
		return UsesObject(*static_cast<const syntax::CastExpr*>(e)->operand, depth + 1);
	case syntax::ExprKind::Call:
	{
		const syntax::CallExpr* call = static_cast<const syntax::CallExpr*>(e);
		bool uses = UsesObject(*call->callee, depth + 1);
		for (uint32_t i = 0; !uses && i < call->arguments.size; ++i)
			uses = UsesObject(*call->arguments[i], depth + 1);
		return uses;
	}
	case syntax::ExprKind::FunctionalCast:
	case syntax::ExprKind::BracedInit:
	{
		const syntax::Slice<syntax::Expr*>* operands = nullptr;
		if (e->kind == syntax::ExprKind::BracedInit)
			operands = &static_cast<const syntax::BracedInitList*>(e)->elements;
		else
		{
			const syntax::FunctionalCastExpr* cast = static_cast<const syntax::FunctionalCastExpr*>(e);
			operands = cast->braced != nullptr ? &cast->braced->elements : &cast->arguments;
		}
		bool uses = false;
		for (uint32_t i = 0; !uses && i < operands->size; ++i)
			uses = UsesObject(*(*operands)[i], depth + 1);
		return uses;
	}
	default:
		return true;
	}
}

} // namespace

bool Analyzer::literal_type(const Type* type)
{
	// 3.9p10: a scalar, a reference (C++11: to a literal type; as C++14 and
	// the implementations have it, any), an array of a literal type, or a
	// class with a trivial (C++20: constexpr) destructor that is an
	// aggregate or has a constexpr non-copy/move constructor, whose
	// bases and non-variant members are of non-volatile literal types.
	// void is none (C++11). A type that depends on template parameters is
	// taken as one.
	if (type->is_reference())
		return true;
	while (type->kind == TypeKind::Array)
		type = type->element;
	if (template_depth_ != 0 && dependent_type(type))
		return true;
	if (IsVoid(type))
		return false;
	if (IsScalar(type))
		return true;
	ClassEntity* cls = type->unqualified->kind == TypeKind::Class ? static_cast<ClassEntity*>(type->unqualified->entity)
																  : nullptr;
	if (cls == nullptr)
		return true;
	if (cls->literal_state == 1 || cls->literal_state == 3)
		return true;
	if (cls->literal_state == 2)
		return false;
	if (!require_complete(cls) || cls->scope == nullptr)
		return false;
	cls->literal_state = 3;
	bool literal = cxx20_ ? constexpr_destructor(cls, 0) : cls->destructor == nullptr || cls->destructor->trivial;
	for (const BaseClass* base = cls->bases; literal && base != nullptr; base = base->next)
		literal = !base->is_virtual && literal_type(base->base->type);
	const bool is_union = cls->key == TokenKind::KW_UNION;
	bool literal_variant = false;
	bool has_variant = false;
	for (const DataMember* member = cls->members; literal && member != nullptr; member = member->next)
	{
		if (member->variable->kind != EntityKind::Variable)
			continue;
		const Type* type = member->variable->type;
		const bool eligible = literal_type(type) && (type->is_reference() || (ObjectType(type)->cv & kVolatile) == 0);
		if (!is_union)
			literal = eligible;
		else
		{
			has_variant = true;
			literal_variant |= eligible;
			if (literal_variant)
				break;
		}
	}
	// A union can be used in constant evaluation with a literal variant active.
	literal = literal && (!is_union || !has_variant || literal_variant);
	if (literal && !IsAggregateClass(cls) && !(cxx17_ && graph_.closure_facts(cls) != nullptr))
	{
		// A constexpr constructor (or constructor template) other than a
		// copy or move constructor; an implicit default constructor is one
		// when it initializes every member (12.1p6).
		bool has_constexpr = false;
		const NameEntry* entry = names_.find(cls->scope, constructor_key_);
		for (const FunctionList* node = entry != nullptr ? entry->functions : nullptr;
			node != nullptr && !has_constexpr; node = node->next)
		{
			// Inheriting and first-declaration-defaulted constructors can
			// be constexpr without the keyword (12.9p6, 8.4.2p2). The latter
			// needs its implicit initialization plan before the query.
			const FunctionEntity* constructor = static_cast<const FunctionEntity*>(node->binding->entity);
			has_constexpr = constructor->copy_kind == CopyKind::None &&
				(constructor->is_constexpr ||
					(constructor->inherited != nullptr && constexpr_constructor(constructor, 0)) ||
					(constructor->defaulted && constexpr_constructor(queried_default_constructor(cls), 0)));
		}
		if (!has_constexpr && !cls->user_declared_constructor)
			has_constexpr = constexpr_constructor(queried_default_constructor(cls), 0);
		literal = has_constexpr;
	}
	cls->literal_state = literal ? 1 : 2;
	return literal;
}

SubobjectMutability Analyzer::present_mutable_subobjects(const Type* type, uint32_t depth)
{
	if (type->is_reference())
		return SubobjectMutability::None;
	while (type->kind == TypeKind::Array)
	{
		if (type->bound == 0)
			return SubobjectMutability::None;
		type = type->element;
	}
	ClassEntity* cls = const_cast<ClassEntity*>(ClassOf(type));
	if (cls == nullptr)
		return SubobjectMutability::None;
	if (cls->mutable_subobject_presence != SubobjectMutability::Unknown)
		return cls->mutable_subobject_presence;
	if (depth > kInstantiationDepthLimit || !require_complete(cls))
		return SubobjectMutability::Unknown;
	SubobjectMutability result = SubobjectMutability::None;
	for (const BaseClass* base = cls->bases; base != nullptr && result == SubobjectMutability::None; base = base->next)
		result = present_mutable_subobjects(base->base->type, depth + 1);
	for (const DataMember* member = cls->members; member != nullptr && result == SubobjectMutability::None;
		member = member->next)
	{
		if (member->variable->kind != EntityKind::Variable || (member->bit_field && member->variable->name == nullptr))
			continue;
		const VariableEntity* variable = static_cast<const VariableEntity*>(member->variable);
		result = variable->is_mutable ? SubobjectMutability::Mutable
									  : present_mutable_subobjects(variable->type, depth + 1);
	}
	if (result != SubobjectMutability::Unknown)
		cls->mutable_subobject_presence = result;
	return result;
}

SubobjectMutability Analyzer::mutable_subobjects(const Type* type, uint32_t depth)
{
	if (type->is_reference())
		return SubobjectMutability::None;
	while (type->kind == TypeKind::Array)
	{
		if (type->bound == 0)
			return SubobjectMutability::None;
		type = type->element;
	}
	ClassEntity* cls = const_cast<ClassEntity*>(ClassOf(type));
	if (cls == nullptr)
		return SubobjectMutability::None;
	if (cls->subobject_mutability != SubobjectMutability::Unknown)
		return cls->subobject_mutability;
	if (depth > kInstantiationDepthLimit || !require_complete(cls))
		return SubobjectMutability::Unknown;
	SubobjectMutability result = SubobjectMutability::None;
	for (const BaseClass* base = cls->bases; base != nullptr && result == SubobjectMutability::None; base = base->next)
		result = mutable_subobjects(base->base->type, depth + 1);
	for (const DataMember* member = cls->members; member != nullptr && result == SubobjectMutability::None;
		member = member->next)
	{
		if (member->variable->kind != EntityKind::Variable || (member->bit_field && member->variable->name == nullptr))
			continue;
		const VariableEntity* variable = static_cast<const VariableEntity*>(member->variable);
		if (variable->is_mutable)
		{
			// A trivial copy of an empty mutable member reads no value.
			// Other members still use their actual stored values and lifetimes.
			const SubobjectValues values = copied_subobject_values(variable->type, depth + 1);
			if (values == SubobjectValues::None)
				continue;
			result = values == SubobjectValues::Unknown ? SubobjectMutability::Unknown : SubobjectMutability::Mutable;
		}
		else
			result = mutable_subobjects(variable->type, depth + 1);
	}
	// Class membership is fixed once complete. Never memoize an incomplete
	// or budget-limited answer, and never walk an array's logical elements.
	if (result != SubobjectMutability::Unknown)
		cls->subobject_mutability = result;
	return result;
}

SubobjectValues Analyzer::copied_subobject_values(const Type* type, uint32_t depth)
{
	if (type->is_reference())
		return SubobjectValues::Present;
	while (type->kind == TypeKind::Array)
	{
		if (type->bound == 0)
			return SubobjectValues::None;
		type = type->element;
	}
	ClassEntity* cls = const_cast<ClassEntity*>(ClassOf(type));
	if (cls == nullptr)
		return SubobjectValues::Present;
	if (cls->subobject_values != SubobjectValues::Unknown)
		return cls->subobject_values;
	if (depth > kInstantiationDepthLimit || !require_complete(cls))
		return SubobjectValues::Unknown;
	SubobjectValues result = cls->dynamic || (cls->key == TokenKind::KW_UNION && cls->members != nullptr)
		? SubobjectValues::Present
		: SubobjectValues::None;
	for (const BaseClass* base = cls->bases; base != nullptr && result == SubobjectValues::None; base = base->next)
		result = copied_subobject_values(base->base->type, depth + 1);
	for (const DataMember* member = cls->members; member != nullptr && result == SubobjectValues::None;
		member = member->next)
	{
		if (member->variable->kind != EntityKind::Variable || (member->bit_field && member->variable->name == nullptr))
			continue;
		result = copied_subobject_values(member->variable->type, depth + 1);
	}
	// Complete class membership is immutable. Share answers across repeated
	// subobject types, inspect array types once, and leave unknowns uncached.
	if (result != SubobjectValues::Unknown)
		cls->subobject_values = result;
	return result;
}

bool Analyzer::constexpr_destructor(const ClassEntity* cls, uint32_t depth)
{
	if (cls == nullptr)
		return true;
	if (depth > kInstantiationDepthLimit || !require_complete(cls))
		return false;
	const FunctionEntity* destructor = cls->destructor;
	if (destructor == nullptr || destructor->trivial)
		return true;
	// [dcl.constexpr]: explicit and implicitly defined constexpr
	// destructors require a constexpr destructor for each class subobject.
	if (destructor->deleted || !(destructor->is_constexpr || destructor->implicit || destructor->defaulted) ||
		VirtualBaseCount(cls) != 0)
		return false;
	for (const BaseClass* base = cls->bases; base != nullptr; base = base->next)
		if (base->is_virtual || !constexpr_destructor(ClassOf(base->base->type), depth + 1))
			return false;
	for (const DataMember* member = cls->members; member != nullptr; member = member->next)
		if (!constexpr_destructor(ObjectClassOf(member->variable->type), depth + 1))
			return false;
	return true;
}

bool Analyzer::constexpr_constructor(const FunctionEntity* constructor, uint32_t depth)
{
	// A user-provided constructor is constexpr as declared; an implicit or
	// defaulted one when the user-written one would satisfy 7.1.5p4: a
	// default constructor as 12.1p6, an inheriting one as 12.9p6, a copy
	// or move constructor as 12.8p13 say.
	if (constructor == nullptr || constructor->deleted)
		return false;
	if (UserProvidedMember(constructor))
		return constructor->is_constexpr;
	if (constructor->inherited != nullptr)
		return constexpr_inheriting(constructor, depth);
	return constructor->copy_kind != CopyKind::None ? constexpr_copy(constructor, depth)
													: constexpr_default(constructor, depth);
}

// One outermost question of constexpr_default/copy/assignment: answers
// recorded while it lasts (Analyzer::constexpr_members_), so a tree of
// classes asks each member function once, not once per path; the next
// query starts afresh (a class completed meanwhile may change an answer).
struct ConstexprQuery
{
	Analyzer& analyzer;
	explicit ConstexprQuery(Analyzer& owner) : analyzer(owner) { ++analyzer.constexpr_queries_; }
	~ConstexprQuery()
	{
		if (--analyzer.constexpr_queries_ == 0)
			analyzer.constexpr_members_.clear();
	}
};

bool Analyzer::remember_constexpr(const FunctionEntity* function, bool result)
{
	constexpr_members_.set(function, result ? 1 : 0);
	if (result && function->constructor && function->copy_kind == CopyKind::None &&
		static_cast<const ClassEntity*>(function->owner->entity)->complete &&
		settled_constructor_inits(function->inits, function->init_count, function->inherited != nullptr))
		constexpr_constructor_facts_.set(function, 1);
	return result;
}

bool Analyzer::settled_constructor_inits(const SubobjectInit* inits, uint32_t count, bool initializers)
{
	// A default plan depends on the presence of a member initializer, not
	// its value. An inheriting plan also evaluates such initializers: an
	// untyped one can change its answer, so that query stays provisional.
	for (uint32_t i = 0; i < count; ++i)
	{
		const SubobjectInit& init = inits[i];
		if (init.inner != nullptr)
		{
			if (!settled_constructor_inits(init.inner, init.inner_count, initializers))
				return false;
			continue;
		}
		if (init.default_initializer != nullptr)
		{
			if (!initializers)
				continue;
			if (!static_cast<const VariableEntity*>(init.member->variable)->initializer_typed)
				return false;
		}
		const FunctionEntity* selected = init.constructor;
		if (selected != nullptr &&
			!(UserProvidedMember(selected) ? selected->is_constexpr
										   : constexpr_constructor_facts_.find(selected) != PointerMap::kMissing))
			return false;
	}
	return true;
}

bool Analyzer::constexpr_default(const FunctionEntity* constructor, uint32_t depth)
{
	if (!constructor->deleted && constexpr_constructor_facts_.find(constructor) != PointerMap::kMissing)
		return true;
	const ConstexprQuery query(*this);
	const uint32_t known = constexpr_members_.find(constructor);
	return known != PointerMap::kMissing ? known != 0
										 : remember_constexpr(constructor, constexpr_default_plan(constructor, depth));
}

bool Analyzer::constexpr_inheriting(const FunctionEntity* constructor, uint32_t depth)
{
	if (!constructor->deleted && constexpr_constructor_facts_.find(constructor) != PointerMap::kMissing)
		return true;
	const ConstexprQuery query(*this);
	const uint32_t known = constexpr_members_.find(constructor);
	return known != PointerMap::kMissing
		? known != 0
		: remember_constexpr(constructor, constexpr_inheriting_plan(constructor, depth));
}

bool Analyzer::constexpr_copy(const FunctionEntity* constructor, uint32_t depth)
{
	const ConstexprQuery query(*this);
	const uint32_t known = constexpr_members_.find(constructor);
	return known != PointerMap::kMissing ? known != 0
										 : remember_constexpr(constructor, constexpr_copy_plan(constructor, depth));
}

bool Analyzer::constexpr_assignment(const FunctionEntity* assignment, uint32_t depth)
{
	const ConstexprQuery query(*this);
	const uint32_t known = constexpr_members_.find(assignment);
	return known != PointerMap::kMissing ? known != 0
										 : remember_constexpr(assignment, constexpr_assignment_plan(assignment, depth));
}

bool Analyzer::constexpr_default_plan(const FunctionEntity* constructor, uint32_t depth)
{
	// 12.1p6: the implicit definition of a default constructor (its plan)
	// satisfies 7.1.5p4: no virtual base; each non-variant member and base
	// initialized, by constexpr constructors, and a union's (or anonymous
	// union's) one member. Subobjects nest no deeper than instantiations.
	if (constructor->deleted || depth > kInstantiationDepthLimit)
		return false;
	const ClassEntity* cls = static_cast<const ClassEntity*>(constructor->owner->entity);
	for (const BaseClass* base = cls->bases; base != nullptr; base = base->next)
	{
		if (base->is_virtual)
			return false;
	}
	const bool is_union = cls->key == TokenKind::KW_UNION;
	uint32_t initialized = 0;
	for (uint32_t i = 0; i < constructor->init_count; ++i)
	{
		if (!constexpr_default_subobject(constructor->inits[i], is_union, initialized, depth))
			return false;
	}
	return !is_union || cls->members == nullptr || initialized == 1;
}

bool Analyzer::constexpr_default_subobject(
	const SubobjectInit& init, bool variant, uint32_t& initialized, uint32_t depth)
{
	// One subobject of constexpr_default's plan (a brace-or-equal-
	// initializer is taken as the constant initialization p4 requires).
	if (init.inner != nullptr)
	{
		// An anonymous member object that is another variant member than
		// the initialized one is not initialized (as a named one, 12.6.2p8;
		// 9.5p8: no member of it has a brace-or-equal-initializer).
		if (variant && !MemberInitialized(init.member))
			return true;
		// The members of a variant anonymous struct are variant members too
		// (they share the union's storage; GCC and Clang read it so).
		const ClassEntity* anonymous = ObjectClassOf(init.member->variable->type);
		const bool is_union = anonymous != nullptr && anonymous->key == TokenKind::KW_UNION;
		uint32_t inner_initialized = 0;
		for (uint32_t i = 0; i < init.inner_count; ++i)
		{
			if (!constexpr_default_subobject(init.inner[i], is_union || variant, inner_initialized, depth))
				return false;
		}
		if (is_union && init.inner_count != 0 && inner_initialized != 1)
			return false;
		initialized += inner_initialized != 0;
		return true;
	}
	if (init.base == nullptr &&
		(init.member == nullptr || init.member->variable->kind != EntityKind::Variable ||
			init.member->variable->name == nullptr))
		return true;
	if (init.default_initializer != nullptr)
	{
		++initialized;
		return true;
	}
	if (variant)
		return true;
	// CWG1360/P2448R2: an uninitialized scalar does not disqualify a
	// defaulted constructor. The actual constant evaluation still rejects
	// an indeterminate result/read; value-initialization zeroes it first.
	// An uninitialized reference still makes the constructor deleted.
	const Type* type = init.base != nullptr ? init.base->base->type : init.member->variable->type;
	if (type->is_reference())
		return false;
	if (ObjectClassOf(type) == nullptr)
		return true;
	++initialized;
	return constexpr_constructor(init.constructor, depth + 1);
}

bool Analyzer::constexpr_inheriting_plan(const FunctionEntity* constructor, uint32_t depth)
{
	// 12.9p6: an inheriting constructor is constexpr (a constructor
	// characteristic, 12.9p2) when its implicit definition, the user-written
	// constructor of 12.9p8, would satisfy 7.1.5p4: the inherited
	// constructor, which initializes its base, is constexpr (as its
	// default-initialized subobjects' are, as for 12.1p6), and the
	// brace-or-equal-initializers of its members are constant expressions.
	// Its plan is made before they are typed (see typed_inheriting_plans).
	if (constructor->deleted || depth > kInstantiationDepthLimit)
		return false;
	return constexpr_default_plan(constructor, depth) &&
		constant_member_initializers(constructor->inits, constructor->init_count, depth);
}

bool Analyzer::constant_member_initializers(const SubobjectInit* inits, uint32_t count, uint32_t depth)
{
	// 7.1.5p4 for the members of a plan that their brace-or-equal-
	// initializers initialize (an anonymous member object's within it): the
	// initialization's constructor is constexpr, and an initializer that
	// cannot depend on the object being constructed (see UsesObject)
	// evaluates as a constant expression. One not yet typed, or using the
	// object, is left to the evaluation that runs it.
	for (uint32_t i = 0; i < count; ++i)
	{
		const SubobjectInit& init = inits[i];
		if (init.inner != nullptr)
		{
			if (!constant_member_initializers(init.inner, init.inner_count, depth))
				return false;
			continue;
		}
		if (init.default_initializer == nullptr || init.member->variable->kind != EntityKind::Variable)
			continue;
		if (init.constructor != nullptr && !init.constructor->trivial &&
			!constexpr_constructor(init.constructor, depth + 1))
			return false;
		const VariableEntity* member = static_cast<const VariableEntity*>(init.member->variable);
		const syntax::Initializer* initializer = init.default_initializer;
		if (!member->initializer_typed || initializer->expression == nullptr || UsesObject(*initializer->expression, 0))
			continue;
		ConstantInterpreter interpreter(*this);
		const ConstValue* value = nullptr;
		if (!interpreter.initialize(member, initializer, value, true))
			return false;
	}
	return true;
}

bool Analyzer::constexpr_copy_plan(const FunctionEntity* constructor, uint32_t depth)
{
	// 12.8p13: the implicit definition of a copy or move constructor
	// satisfies 7.1.5p4: no virtual base, and each subobject copied by a
	// constexpr constructor (a scalar or reference as its value; a trivial
	// copy copies each subobject trivially, 12.8p12).
	if (constructor->deleted || depth > kInstantiationDepthLimit)
		return false;
	if (constructor->trivial)
		return true;
	const ClassEntity* cls = static_cast<const ClassEntity*>(constructor->owner->entity);
	for (const BaseClass* base = cls->bases; base != nullptr; base = base->next)
	{
		if (base->is_virtual)
			return false;
	}
	for (uint32_t i = 0; i < constructor->init_count; ++i)
	{
		const FunctionEntity* selected = constructor->inits[i].constructor;
		if (selected != nullptr && !constexpr_constructor(selected, depth + 1))
			return false;
	}
	return true;
}

bool Analyzer::constexpr_assignment_plan(const FunctionEntity* assignment, uint32_t depth)
{
	// C++14 12.8p26 (-std=c++14; C++11's assignment operators are never
	// constexpr): the implicit definition of a copy or move assignment
	// operator of a literal class is constexpr when the one selected for
	// each direct base and class member is (a user-provided one if declared
	// constexpr, an implicit one by this rule; scalars are assigned as
	// such).
	if (!cxx14_ || assignment->deleted || depth > kInstantiationDepthLimit)
		return false;
	const ClassEntity* cls = static_cast<const ClassEntity*>(assignment->owner->entity);
	if (!literal_type(cls->type))
		return false;
	for (uint32_t i = 0; i < assignment->init_count; ++i)
	{
		const FunctionEntity* selected = assignment->inits[i].constructor;
		if (selected == nullptr)
			continue;
		const bool implicit = selected->implicit || (selected->defaulted && !selected->is_constexpr);
		if (implicit ? !(selected->trivial || constexpr_assignment(selected, depth + 1)) : !selected->is_constexpr)
			return false;
	}
	return true;
}

const ClassEntity* Analyzer::ObjectClassOf(const Type* type)
{
	while (type->kind == TypeKind::Array)
		type = type->element;
	return ClassOf(type);
}

void Analyzer::check_cxx11_constexpr_body(const syntax::CompoundStmt& body, bool constructor)
{
	bool returned = false;
	bool relaxed = false;
	const char* message = "a relaxed constexpr function body requires C++14";
	for (const syntax::Stmt* statement : body.items)
	{
		switch (statement->kind)
		{
		case syntax::StmtKind::Return:
		{
			const bool first = !constructor && !returned;
			returned = true;
			if (first)
				continue;
			break;
		}
		case syntax::StmtKind::Expression:
			if (static_cast<const syntax::ExpressionStmt*>(statement)->expression == nullptr)
				continue;
			break;
		case syntax::StmtKind::Declaration:
			if (Cxx11ConstexprDeclaration(*static_cast<const syntax::DeclarationStmt*>(statement)->declaration))
				continue;
			break;
		default:
			break;
		}
		relaxed = true;
		const bool suppressible = !Cxx11ConstexprHardRequirement(statement->kind);
		if (positions_ == nullptr || !positions_->allow_cxx_extension(statement->location, 14, message, suppressible))
			error(statement->location, message);
	}
	if (!constructor && !returned && !relaxed)
		error(body.location, "a C++11 constexpr function requires a return statement");
}

void Analyzer::check_constexpr_function(const FunctionEntity* function, const Type* type, uint32_t location)
{
	// Lambda return types may still be deduced here. Their explicit or
	// inferred C++17 eligibility is settled after the typed body walk.
	if (cxx17_ && body_ != nullptr && body_->lambda != nullptr && body_->function == function)
		return;
	// 7.1.5p3: a constexpr function's return type and parameter types are
	// literal types (not void in C++11). CWG 1684 removes p8's restriction
	// on the enclosing class. p6: a
	// function template's or a class template's member's specialization
	// that fails them is merely no constexpr function, so neither a
	// template nor a member of a templated class or of an instance is
	// diagnosed.
	if (!function->is_constexpr || function->instantiated || function->deleted || function->templated ||
		(function->owner != nullptr && function->owner->kind == ScopeKind::Class &&
			(templated_class(function->owner) || WithinInstance(function->owner))))
		return;
	if (strict_cxx11_ && !function->defaulted && function->body != nullptr && function->body->body != nullptr)
		check_cxx11_constexpr_body(*function->body->body, function->constructor);
	if (cxx20_ && function->destructor)
	{
		// P2448R2: C++23 destructor declaration suitability does not
		// require constexpr member destruction. Keep the virtual-base
		// restriction; actual destruction is evaluated separately.
		// Defaulted compatibility is checked after class completion.
		const ClassEntity* cls = static_cast<const ClassEntity*>(function->owner->entity);
		if (cxx_edition_ >= 23)
		{
			if (function->defaulted)
				return;
			if (VirtualBaseCount(cls) != 0)
				error(location, "a constexpr destructor of a class with a virtual base");
			for (const BaseClass* base = cls->bases; base != nullptr; base = base->next)
				if (base->is_virtual)
					error(location, "a constexpr destructor of a class with a virtual base");
			return;
		}
		if (!constexpr_destructor(cls, 0))
			error(location, "a constexpr destructor requires constexpr subobject destruction");
		return;
	}
	// P2448R2: literal parameter and result type requirements no
	// longer constrain a C++23 constexpr function declaration.
	// Actual constant evaluation still checks the executed operations.
	if (cxx_edition_ >= 23)
		return;
	const Type* canonical = type->canonical;
	if (!function->constructor)
	{
		// void is a literal type under -std=c++14 (N3652, see set_cxx14).
		if (!literal_type(canonical->element) && !(cxx14_ && IsVoid(canonical->element)))
			error(location, "a constexpr function's return type is not a literal type");
		// CWG 1684 removes the enclosing-class literal-type requirement,
		// for non-static members as well as static ones. The function's
		// own parameter and result types still have to be literal.
	}
	for (uint32_t i = 0; i < canonical->param_count; ++i)
	{
		if (!literal_type(canonical->params[i]))
			error(location, "a constexpr function's parameter type is not a literal type");
	}
}

void Analyzer::finish_constexpr_lambda(FunctionEntity* function, const BodyContext& body, uint32_t location)
{
	const Type* type = function->type->canonical;
	// P2448R2 removes literal parameter/result declaration
	// suitability restrictions, including lambda call operators.
	bool eligible = !body.constexpr_lambda_ineligible && !body.undeduced &&
		(cxx_edition_ >= 23 || IsVoid(type->element) || literal_type(type->element));
	for (uint32_t i = 0; cxx_edition_ < 23 && eligible && i < type->param_count; ++i)
		eligible = literal_type(type->params[i]);
	if (body.lambda->expr->is_constexpr && !eligible && !function->instantiated && !function->templated)
		error(location, "a constexpr lambda does not satisfy the constexpr function requirements");
	function->is_constexpr = eligible;
}

void Analyzer::constexpr_lambda_local(
	const VariableEntity* variable, const syntax::Initializer* initializer, uint32_t location)
{
	if (variable->is_extern)
		return;
	bool initialized = initializer != nullptr;
	if (!initialized && variable->constructor != nullptr)
		initialized = !variable->constructor->trivial || constexpr_constructor(variable->constructor, location);
	// C++23 lambda call operators use the relaxed constexpr function
	// declaration suitability rules. A block static declaration alone
	// no longer disqualifies a lambda; actual constant evaluation
	// checks whether executed static declarations are usable.
	body_->constexpr_lambda_ineligible = body_->constexpr_lambda_ineligible ||
		(cxx_edition_ < 23 && (variable->is_static || !literal_type(variable->type) || !initialized)) ||
		variable->is_thread_local;
}

void Analyzer::check_constexpr_constructor(const FunctionEntity* constructor, uint32_t location)
{
	// 7.1.5p4: no virtual bases; every base and non-static data member
	// initialized (a non-empty union's one member), each by a constexpr
	// constructor where one runs (a delegating constructor's target is the
	// one that initializes them).
	if (!constructor->is_constexpr || constructor->instantiated || constructor->deleted || constructor->implicit ||
		constructor->defaulted)
		return;
	const ClassEntity* cls = static_cast<const ClassEntity*>(constructor->owner->entity);
	// P2448R2 keeps the virtual-base restriction, but no longer
	// requires each selected subobject or delegating constructor to
	// be constexpr at declaration time. The constant interpreter
	// rejects non-constexpr construction when actually evaluated.
	if (cxx_edition_ >= 23)
	{
		for (const BaseClass* base = cls->bases; base != nullptr; base = base->next)
			if (base->is_virtual)
				error(location, "a constexpr constructor of a class with a virtual base");
		return;
	}
	if (constructor->delegation != nullptr)
	{
		if (constructor->delegate != nullptr && !constexpr_constructor(constructor->delegate, 0))
			error(location, "a constexpr constructor delegates to a constructor that is not constexpr");
		return;
	}
	for (const BaseClass* base = cls->bases; base != nullptr; base = base->next)
	{
		if (base->is_virtual)
			error(location, "a constexpr constructor of a class with a virtual base");
	}
	const bool is_union = cls->key == TokenKind::KW_UNION;
	uint32_t initialized = 0;
	for (uint32_t i = 0; i < constructor->init_count; ++i)
	{
		// A variant member another initializes is not checked (an anonymous
		// struct's members are its own, initialized only with it).
		const SubobjectInit& init = constructor->inits[i];
		const bool initializes = PlanInitializes(init);
		if (is_union && initializes)
			++initialized;
		if (!is_union || initializes)
			check_constexpr_subobject(init, is_union, location);
	}
	// (Several are rejected with the plan, 12.6.2p8.)
	if (is_union && initialized == 0 && cls->members != nullptr)
		error(location, "a constexpr constructor of a union initializes no member");
}

void Analyzer::check_constexpr_subobject(const SubobjectInit& init, bool variant, uint32_t location)
{
	// The constructor initializing the subobject is constexpr (an implicit
	// or defaulted one as 12.1p6 and 12.8p13 make it); value-initialization
	// by a trivial default constructor zero-initializes, running none
	// (8.5p7).
	const syntax::MemInitializer* written = init.mem_initializer;
	const bool value_initialized = written != nullptr && written->arguments.size == 0 &&
		(written->list == nullptr || written->list->elements.empty());
	if (init.constructor != nullptr && !init.constructor->deleted &&
		!(value_initialized && init.constructor->trivial) && !constexpr_constructor(init.constructor, 0))
		error(location, "a constexpr constructor initializes a subobject by a constructor that is not constexpr");
	if (init.base != nullptr || init.member == nullptr)
		return;
	if (init.mem_initializer == nullptr && init.default_initializer != nullptr)
		check_constexpr_member_initializer(init, location);
	if (init.inner != nullptr)
	{
		// A variant anonymous member the constructor does not initialize is
		// not checked; a variant anonymous struct's members are variant
		// members too (see constexpr_default_subobject).
		if (variant && !PlanInitializes(init))
			return;
		const ClassEntity* anonymous = ObjectClassOf(init.member->variable->type);
		const bool is_union = anonymous != nullptr && anonymous->key == TokenKind::KW_UNION;
		uint32_t initialized = 0;
		for (uint32_t i = 0; i < init.inner_count; ++i)
		{
			const SubobjectInit& inner = init.inner[i];
			const bool initializes = PlanInitializes(inner);
			if (is_union && initializes)
				++initialized;
			if (!is_union || initializes)
				check_constexpr_subobject(inner, is_union || variant, location);
		}
		if (is_union && initialized == 0 && init.inner_count != 0)
			error(location, "a constexpr constructor initializes no member of an anonymous union");
		return;
	}
	const Entity* member = init.member->variable;
	if (member->kind != EntityKind::Variable || member->name == nullptr || variant)
		return;
	const Type* type = member->type;
	if (init.mem_initializer != nullptr || init.default_initializer != nullptr)
		return;
	// Default-initialized: a class member by its (constexpr) default
	// constructor. C++20 permits trivial default-initialization here;
	// evaluation still rejects an indeterminate read or result.
	if (type->is_reference() || (!cxx20_ && ObjectClassOf(type) == nullptr))
		error(location, "a constexpr constructor leaves a non-static data member uninitialized");
}

void Analyzer::check_defaulted_constexpr(FunctionEntity* function, uint32_t location)
{
	// 8.4.2p2: an explicitly-defaulted function is declared constexpr only
	// if its implicit declaration would be: a default constructor as 12.1p6
	// and a copy or move constructor as 12.8p13 make it; an assignment
	// operator never is in C++11 (7.1.5p3: a C++11 constexpr body is one
	// return statement), under -std=c++14 as its 12.8p26 makes it.
	// C++20 permits a defaulted constexpr destructor.
	if (!function->is_constexpr || function->deleted ||
		(function->is_operator && IsComparisonOperatorToken(function->operator_token)))
		return;
	// P2448R2: copy/move assignment is constexpr-compatible in
	// C++23 even when the selected subobject assignment is not.
	// The constant interpreter invokes those actual selected functions,
	// so a runtime-only operation remains unusable during evaluation.
	if (cxx_edition_ >= 23 &&
		(function->copy_kind == CopyKind::CopyAssignment ||
			function->copy_kind == CopyKind::MoveAssignment))
		return;
	// P2448R2: a defaulted constructor or destructor is constexpr-
	// compatible in C++23 if its class has no virtual bases.
	// Non-constexpr member operations are checked when evaluated.
	if (cxx_edition_ >= 23 && (function->constructor || function->destructor))
	{
		const ClassEntity* cls = static_cast<const ClassEntity*>(function->owner->entity);
		const char* message = function->constructor
			? "a constexpr constructor of a class with a virtual base"
			: "a constexpr destructor of a class with a virtual base";
		if (VirtualBaseCount(cls) != 0)
			error(location, message);
		for (const BaseClass* base = cls->bases; base != nullptr; base = base->next)
			if (base->is_virtual)
				error(location, message);
		return;
	}
	bool implicit_constexpr = false;
	if (function->constructor && function->copy_kind != CopyKind::None)
		implicit_constexpr = constexpr_copy(function, 0);
	else if (!function->constructor && function->copy_kind != CopyKind::None)
		implicit_constexpr = constexpr_assignment(function, 0);
	else if (function->destructor && cxx20_)
		implicit_constexpr = constexpr_destructor(static_cast<const ClassEntity*>(function->owner->entity), 0);
	else if (function->constructor)
	{
		if (function->inits == nullptr)
			implicit_default_facts(static_cast<ClassEntity*>(function->owner->entity), function);
		implicit_constexpr = constexpr_default(function, 0);
	}
	if (!implicit_constexpr)
		error(location, "an explicitly defaulted function declared constexpr whose implicit declaration would not be");
}

void Analyzer::check_defaulted_constexprs()
{
	// Those defaulted on their first declaration, once every class of the
	// unit is complete (their plans use the members' brace-or-equal-
	// initializers, typed in the complete class, 9.2p2).
	for (const DefaultedConstexpr& pending : defaulted_constexprs_)
		check_defaulted_constexpr(pending.function, pending.location);
	defaulted_constexprs_.clear();
}

void Analyzer::check_constexpr_member_initializer(const SubobjectInit& init, uint32_t location)
{
	// 7.1.5p4: the brace-or-equal-initializer of a member no mem-initializer
	// names is a constant expression. Decided where it cannot depend on the
	// object being constructed: a scalar member's `= expression` that does
	// not use `this`, which the constant interpreter fails to evaluate.
	const syntax::Initializer* initializer = init.default_initializer;
	const Type* type = init.member->variable->type;
	if (initializer->kind != syntax::InitializerKind::Assign ||
		initializer->expression->kind == syntax::ExprKind::BracedInit || type->is_reference() || !IsScalar(type) ||
		UsesObject(*initializer->expression, 0))
		return;
	ConstantInterpreter interpreter(*this);
	ConstValue value;
	if (!interpreter.evaluate(*initializer->expression, true, value))
		error(interpreter.failure() != nullptr ? interpreter.failure_location() : location,
			"a constexpr constructor leaves a member to a brace-or-equal-initializer that is not a constant "
			"expression");
}

void Analyzer::integral_constant_operand(const syntax::Expr& expr, Scope* scope, const Type* target)
{
	// The operand of an integral constant expression typed as a constant
	// expression's. 5.19p6: one of literal class type is contextually
	// implicitly converted (4p5) to an integral or unscoped enumeration type
	// by its one such non-explicit conversion function; a converted
	// constant expression of type `target` (5.19p3: an array bound, 8.3.4p1;
	// an enumerator of a fixed underlying type, 7.2p5) converts by the
	// conversion function overload resolution selects (13.3.1.5). The
	// operand then stands for the call, which the evaluation requires to be
	// of a constexpr function (5.19p2).
	constant_operand(expr, scope);
	const ExprFacts* facts = expr.facts;
	if (facts == nullptr || facts->type == nullptr || facts->type->unqualified->kind != TypeKind::Class)
		return;
	BodyContext* saved_body = body_;
	BodyContext context = BodyContext();
	if (body_ == nullptr)
		body_ = &context;
	Scope* saved_scope = expression_scope_;
	expression_scope_ = scope;
	if (target != nullptr)
		convert_to_scalar(expr, target, false);
	else if (const FunctionEntity* converter = unique_conversion(ClassOf(facts->type), IsIntegralOrUnscopedEnum, facts))
		convert_class_operand(expr, converter);
	body_ = saved_body;
	expression_scope_ = saved_scope;
}

namespace {

bool CConstexprObjectType(Analyzer& analyzer, const Type* type)
{
	if (type->c_variably_modified)
		return false;
	while (type->kind == TypeKind::Array)
		type = type->element;
	if ((type->cv & (kAtomic | kRestrict | kVolatile)) != 0)
		return false;
	const ClassEntity* record = ClassOf(type);
	if (record == nullptr)
		return true;
	if (!analyzer.require_complete(record))
		return false;
	using Subobjects = ClassEntity::CConstexprSubobjects;
	Subobjects& state = record->c_constexpr_subobjects;
	if (state != Subobjects::Unchecked)
		return state == Subobjects::Allowed;
	state = Subobjects::Forbidden;
	for (const DataMember* member = record->members; member != nullptr; member = member->next)
		if (!CConstexprObjectType(analyzer, member->variable->type))
			return false;
	state = Subobjects::Allowed;
	return true;
}

} // namespace

void Analyzer::check_c_constexpr_type(const Type* type, uint32_t location)
{
	if (!CConstexprObjectType(*this, type))
		error(location, "invalid object or subobject type for a C constexpr definition");
}

void Analyzer::check_constexpr_variable(const VariableEntity* variable, uint32_t location)
{
	if (c_source_)
		return check_c_constexpr_type(variable->type, location);
	// 7.1.5p9: a constexpr object's type is a literal type.
	if (variable->is_constexpr && !literal_type(variable->type))
		error(location, "a constexpr variable of a type that is not a literal type");
}

} // namespace sema
