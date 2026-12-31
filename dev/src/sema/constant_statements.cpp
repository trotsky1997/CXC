#include "sema/constant_interpreter.h"
#include "sema/constant_floating.h"
#include "sema/floating/binary128.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

#include "lex/number_literal.h"
#include "lex/identifier_table.h"
#include "lex/interchange_float.h"
#include "lex/extended_float.h"
#include "lex/text_literal.h"
#include "preprocess/preprocessor.h"
#include "sema/analyzer.h"
#include "sema/constant_memo.h"
#include "sema/integral_arithmetic.h"
#include "sema/statement_facts.h"
#include "sema/vtable_records.h"
#include "support/small_list.h"

// Calls and function bodies in constant evaluation (5.19p2, 7.1.5): the
// function the analysis selected is invoked with its parameters bound to
// the arguments as their recorded conversions initialize them, and its
// body's statements are executed (C++14's local variables, assignments,
// branches and loops included).
namespace sema {

namespace {

const size_t kCallDepth = 512;

const syntax::Expr* WithoutParentheses(const syntax::Expr* expr)
{
	while (expr->kind == syntax::ExprKind::Paren)
		expr = static_cast<const syntax::ParenExpr*>(expr)->inner;
	return expr;
}

// The conversion the analysis recorded where an operand is used; none for
// an expression it left untyped (a hosted wrapper's deferred statement, see
// Analyzer::define_function), whose evaluation then fails.
const Conversion* RecordedConversion(const syntax::Expr* expr)
{
	const ExprFacts* facts = WithoutParentheses(expr)->facts;
	return facts != nullptr ? facts->conversion : nullptr;
}

// A function with a body of its own, not an implicit (or defaulted,
// 8.4.2p5) one's definition run by its plan.
bool UserProvidedFunction(const FunctionEntity* function)
{
	return !function->implicit && !function->defaulted && !function->synthesized;
}

bool IsAssignment(CopyKind kind)
{
	return kind == CopyKind::CopyAssignment || kind == CopyKind::MoveAssignment;
}

// The case or default label a switch on `value` transfers to (6.4.2p5),
// searched through the statements of its body outside nested switches.
const syntax::Stmt* SwitchTarget(
	const syntax::Stmt* stmt, const ConstValue& value, const syntax::Stmt*& fallback, uint32_t depth)
{
	if (stmt == nullptr || depth > 256)
		return nullptr;
	// Consecutive labels do not consume the nesting budget for blocks.
	while (const syntax::Stmt* body = syntax::LabelBody(*stmt))
	{
		if (stmt->kind == syntax::StmtKind::Default && fallback == nullptr)
			fallback = stmt;
		if (stmt->kind == syntax::StmtKind::Case)
		{
			const syntax::CaseStmt* label = static_cast<const syntax::CaseStmt*>(stmt);
			if (label->range_end != nullptr && IsWideIntegral(value.type))
			{
				const unsigned __int128 bits = (static_cast<unsigned __int128>(value.high) << 64) | value.bits;
				const unsigned __int128 first = (static_cast<unsigned __int128>(label->converted_high) << 64) |
					label->converted;
				const unsigned __int128 last = (static_cast<unsigned __int128>(label->range_end->converted_high)
												   << 64) |
					label->range_end->converted;
				if (bits - first <= last - first)
					return stmt;
			}
			else if (label->range_end != nullptr)
			{
				if (value.bits - label->converted <= label->range_end->converted - label->converted)
					return stmt;
			}
			else if (label->converted == value.bits &&
				(!IsWideIntegral(value.type) || label->converted_high == value.high))
				return stmt;
		}
		stmt = body;
	}
	if (stmt->kind == syntax::StmtKind::Compound)
	{
		for (const syntax::Stmt* item : static_cast<const syntax::CompoundStmt*>(stmt)->items)
		{
			if (const syntax::Stmt* found = SwitchTarget(item, value, fallback, depth + 1))
				return found;
		}
	}
	return nullptr;
}

// A declaration statement, labeled or not: its variables stay in scope
// after it, to the end of the block (3.3.3p1).
bool Declares(const syntax::Stmt* stmt)
{
	return syntax::ChosenReading(syntax::Unlabeled(*stmt)).kind == syntax::StmtKind::Declaration;
}

} // namespace

// ------------------------------------------------------------------ calls

bool ConstantInterpreter::call(const syntax::CallExpr& expr, Result& result)
{
	// 5.2.2: the function the analysis selected (a member function on its
	// object, the object of a class's operator()), or the one a function
	// pointer designates, with the arguments initializing its parameters.
	const ExprFacts* facts = expr.facts;
	const syntax::Expr* callee = WithoutParentheses(expr.callee);
	if ((facts->flags & kPseudoDestructor) != 0)
	{
		if (!cxx20_)
			return fail(expr.location, "a pseudo-destructor call in a constant expression");
		ConstPlace object;
		return member_base(static_cast<const syntax::MemberExpr&>(*callee), &object) &&
			end_lifetime(object, expr.location);
	}
	SmallList<Argument, 4> arguments;
	for (const syntax::Expr* written : expr.arguments)
	{
		Argument argument = Argument();
		argument.expr = written;
		argument.conversion = WithoutParentheses(written)->facts != nullptr
			? WithoutParentheses(written)->facts->conversion
			: nullptr;
		arguments.push_back(argument);
	}
	const uint32_t count = static_cast<uint32_t>(arguments.size());
	if ((facts->flags & kDirectCall) != 0)
	{
		const FunctionEntity* function = static_cast<const FunctionEntity*>(facts->entity);
		const bool virtual_call = (facts->flags & kVirtualCall) != 0;
		if (virtual_call && (!cxx20_ || function->destructor || (facts->flags & kOperatorCall) != 0))
			return fail(expr.location, "a virtual function call in a constant expression");
		ConstPlace object;
		const bool member = function->member && !function->is_static;
		const bool value_receiver = member && function->explicit_object &&
			!function->type->canonical->params[0]->is_reference();
		if (member && !value_receiver)
		{
			const ClassEntity* home = ClassOf(function->owner->entity->type);
			bool located = false;
			if ((facts->flags & kOperatorCall) != 0)
				located = object_place(*callee, object);
			else if ((callee->facts->flags & kImplicitThis) != 0)
				located = this_place(object, expr.location) &&
					through_naming(object, analyzer_.member_naming_class(expr), expr.location);
			else if (callee->kind == syntax::ExprKind::Member)
			{
				const syntax::MemberExpr& access = static_cast<const syntax::MemberExpr&>(*callee);
				located = member_base(access, &object);
				located = located && through_naming(object, analyzer_.member_naming_class(access), expr.location);
			}
			else
				return fail(expr.location, "a member function call without its object");
			if (!located || (ClassOf(object.type) != home && !to_base(object, home, expr.location)))
				return false;
		}
		else if (!value_receiver)
		{
			if (function->is_static && (facts->flags & kOperatorCall) != 0)
			{
				if (!discard(*callee))
					return false;
			}
			else if (callee->kind == syntax::ExprKind::Member &&
				!member_object(static_cast<const syntax::MemberExpr&>(*callee)))
				return false;
		}
		if (virtual_call)
		{
			// P1064R0: a C++20 constant evaluation can dispatch when
			// the dynamic type is known. Initial slice is an initialized
			// complete evaluation-local object, single nonvirtual
			// primary chain, no covariant result or construction-phase
			// dispatch. Unknown objects and other layouts remain rejected.
			if (!member || object.root != RootKind::Object || object.offset != 0 ||
				object.variant != nullptr || (object.flags & (kPastEnd | kInvalidView)) != 0)
				return fail(expr.location, "a virtual function call in a constant expression");
			for (const Frame& frame : frames_)
				if (frame.has_this && (frame.function->constructor || frame.function->destructor) &&
					frame.self.root == object.root && frame.self.object == object.object &&
					frame.self.generation == object.generation)
					return fail(expr.location, "a virtual function call during construction or destruction in a constant expression");
			ConstValue* live = nullptr;
			const Type* root = nullptr;
			if (!locate(object, false, live, expr.location) ||
				!root_type(object, root, expr.location))
				return false;
			if (live == nullptr || live->kind == ValueKind::OutsideLifetime)
				return fail(expr.location, "a virtual call outside an object's lifetime");
			const ClassEntity* dynamic = ClassOf(root);
			const ClassEntity* home = ClassOf(function->owner->entity->type);
			if (dynamic == nullptr || home == nullptr)
				return fail(expr.location, "a virtual function call with unknown dynamic type");
			const VirtualSlot* complete_slots = analyzer_.virtual_slots(dynamic);
			const VirtualSlot* home_slots = analyzer_.virtual_slots(home);
			if (complete_slots == nullptr || home_slots == nullptr || dynamic->virtuals == nullptr ||
				home->virtuals == nullptr || dynamic->virtuals->secondary_bases || VirtualBaseCount(dynamic) != 0)
				return fail(expr.location, "a virtual function call outside the supported constant-expression primary chain");
			const ClassEntity* chain = dynamic;
			while (chain != home && chain != nullptr)
			{
				const BaseClass* primary = chain->virtuals != nullptr ? chain->virtuals->primary_base : nullptr;
				chain = primary != nullptr && !primary->is_virtual && primary->offset == 0
					? static_cast<const ClassEntity*>(primary->base) : nullptr;
			}
			const uint32_t slot = function->vtable_slot;
			if (chain != home || slot >= home->virtuals->vtable_size ||
				slot >= dynamic->virtuals->vtable_size ||
				home_slots[slot].function != function ||
				complete_slots[slot].introducer != home_slots[slot].introducer ||
				complete_slots[slot].kind != SlotKind::Function)
				return fail(expr.location, "a virtual function call outside the supported constant-expression primary chain");
			const FunctionEntity* overrider = complete_slots[slot].function;
			if (overrider == nullptr || overrider->pure ||
				overrider->type->canonical->element != function->type->canonical->element)
				return fail(expr.location, "a virtual function call with unsupported final overrider in a constant expression");
			object.type = analyzer_.types_.qualified(root->unqualified, object.type->cv);
			const ClassEntity* final_home = ClassOf(overrider->owner->entity->type);
			if (final_home == nullptr || (dynamic != final_home && !to_base(object, final_home, expr.location)))
				return false;
			function = overrider;
		}
		if (function->destructor)
		{
			if (cxx20_)
				return end_lifetime(object, expr.location);
			if (function->trivial)
				return true;
		}
		if (function->explicit_object && member)
		{
			// Explicit receiver is ordinary argument zero. A value receiver
			// supplies its expression (not an already evaluated place) for
			// normal copy initialization, so it is evaluated exactly once.
			SmallList<Argument, 5> explicit_arguments;
			Argument receiver = Argument();
			if (value_receiver)
			{
				if (callee->kind != syntax::ExprKind::Member ||
					static_cast<const syntax::MemberExpr*>(callee)->op != TokenKind::OP_DOT)
					return fail(expr.location, "by-value explicit object requires a dot receiver");
				receiver.expr = static_cast<const syntax::MemberExpr*>(callee)->base;
				receiver.conversion = WithoutParentheses(receiver.expr)->facts->conversion;
			}
			else
			{
				receiver.bound = true;
				receiver.place = object;
			}
			explicit_arguments.push_back(receiver);
			for (const Argument& argument : arguments)
				explicit_arguments.push_back(argument);
			return invoke(function, nullptr, explicit_arguments.data(),
				static_cast<uint32_t>(explicit_arguments.size()), result, expr.location);
		}
		const bool done = invoke(function, member ? &object : nullptr, arguments.data(), count, result, expr.location);
		// Record only successful actual evaluation of a direct concrete
		// scalar function call. A witness does not make runtime calls
		// constant, and a later different value invalidates stability.
		const Type* value_type = done ? result.value.type : nullptr;
		if (done && failure_ == nullptr && !member && !virtual_call &&
			callee->kind == syntax::ExprKind::Id && function->denotes == nullptr &&
			(function->is_constexpr || function->is_consteval) && function->builtin == BuiltinFunction::None &&
			result.value.kind == ValueKind::Integer && value_type != nullptr &&
			value_type->kind == TypeKind::Fundamental &&
			(value_type->fundamental == FundamentalType::Int ||
			 value_type->fundamental == FundamentalType::UnsignedInt || value_type->fundamental == FundamentalType::Bool))
			analyzer_.graph_.note_constant_call(&expr, function, value_type->canonical, result.value.bits);
		return done;
	}
	if ((callee->facts->flags & kBoundMember) != 0)
	{
		// 5.5p6: through a pointer to member function, on the subobject of
		// the function's class it designates (a virtual function is no
		// constexpr function, 7.1.5p3).
		if (callee->kind != syntax::ExprKind::Binary)
			return fail(expr.location, "a bound member function call outside constant evaluation");
		ConstValue pointer;
		ConstPlace object;
		if (!member_pointer_object(static_cast<const syntax::BinaryExpr&>(*callee), pointer, object))
			return false;
		const FunctionEntity* function = static_cast<const FunctionEntity*>(pointer.address.entity);
		if (function->is_virtual)
			return fail(expr.location, "a virtual function call in a constant expression");
		return invoke(function, &object, arguments.data(), count, result, expr.location);
	}
	// An indirect call: the function a function lvalue or pointer designates.
	ConstPlace place;
	if (callee->facts->type->kind == TypeKind::Function)
	{
		if (!glvalue(*callee, place))
			return false;
	}
	else
	{
		ConstValue pointer;
		if (!operand(*callee, pointer))
			return false;
		if (pointer.kind != ValueKind::Pointer || pointer.root != RootKind::Function)
			return fail(expr.location, "a call through a pointer that designates no function");
		place = PlaceOf(pointer, pointer.type->element);
	}
	if (place.root != RootKind::Function)
		return fail(expr.location, "a call of an object that is no function");
	const FunctionEntity* function = static_cast<const FunctionEntity*>(place.entity);
	if (function->has_implicit_object())
		return fail(expr.location, "a member function called without its object");
	return invoke(function, nullptr, arguments.data(), count, result, expr.location);
}

bool ConstantInterpreter::operator_object(
	const FunctionEntity* function, const syntax::Expr& expr, ConstPlace& object, uint32_t location)
{
	const ClassEntity* home = ClassOf(function->owner->entity->type);
	return object_place(expr, object) && (ClassOf(object.type) == home || to_base(object, home, location));
}

bool ConstantInterpreter::operator_call(const syntax::Expr& expr, Result& result)
{
	// 13.3.1.2: the operator function the analysis selected, its operands
	// the call's arguments (a member's object first); a postfix operator's
	// int parameter takes zero (13.5.7).
	const syntax::Expr* e = WithoutParentheses(&expr);
	const FunctionEntity* function = static_cast<const FunctionEntity*>(e->facts->entity);
	if ((e->facts->flags & kVirtualCall) != 0)
		return fail(e->location, "a virtual function call in a constant expression");
	if ((e->facts->flags & kUserLiteral) != 0)
		return e->kind == syntax::ExprKind::Literal
			? user_literal(static_cast<const syntax::LiteralExpr&>(*e), result)
			: fail(e->location, "a user-defined literal outside constant evaluation");
	const syntax::Expr* operands[2] = { nullptr, nullptr };
	uint32_t count = 0;
	bool postfix = false;
	switch (e->kind)
	{
	case syntax::ExprKind::Binary:
	case syntax::ExprKind::Assign:
		operands[0] = static_cast<const syntax::BinaryExpr*>(e)->left;
		operands[1] = static_cast<const syntax::BinaryExpr*>(e)->right;
		count = 2;
		break;
	case syntax::ExprKind::Subscript:
		operands[0] = static_cast<const syntax::SubscriptExpr*>(e)->base;
		operands[1] = static_cast<const syntax::SubscriptExpr*>(e)->index;
		count = 2;
		break;
	case syntax::ExprKind::Postfix:
		postfix = true;
		// fall through
	case syntax::ExprKind::Unary:
		operands[0] = static_cast<const syntax::UnaryExpr*>(e)->operand;
		count = 1;
		break;
	case syntax::ExprKind::Call:
		return call(static_cast<const syntax::CallExpr&>(*e), result);
	default:
		return fail(e->location, "an operator call outside constant evaluation");
	}
	const bool rhs_first = e->kind == syntax::ExprKind::Assign && analyzer_.assignment_rhs_first();
	const bool member = function->has_implicit_object();
	const bool static_subscript = function->is_static && function->operator_token == TokenKind::OP_LSQUARE;
	ConstPlace object;
	uint32_t first = 0;
	if (static_subscript)
	{
		if (!discard(*operands[0]))
			return false;
		first = 1;
	}
	else if (member)
	{
		if (!rhs_first && !operator_object(function, *operands[0], object, e->location))
			return false;
		first = 1;
	}
	SmallList<Argument, 3> arguments;
	for (uint32_t i = first; i < count; ++i)
	{
		Argument argument = Argument();
		argument.expr = operands[i];
		argument.conversion = WithoutParentheses(operands[i])->facts->conversion;
		arguments.push_back(argument);
	}
	if (postfix)
	{
		Argument zero = Argument();
		zero.valued = true;
		zero.value = IntegerValue(analyzer_.types_.fundamental(FundamentalType::Int), 0);
		arguments.push_back(zero);
	}
	return invoke(function, member && !rhs_first ? &object : nullptr, arguments.data(),
		static_cast<uint32_t>(arguments.size()), result, e->location, rhs_first ? operands[0] : nullptr);
}

bool ConstantInterpreter::user_literal(const syntax::LiteralExpr& expr, Result& result)
{
	// 2.14.8: the literal operator the analysis selected, called with the
	// literal's array (its first code unit's address) and length (p5), with
	// its number's value as an unsigned long long or long double (p3-p4),
	// or without arguments (a literal operator template's specialization).
	const FunctionEntity* function = static_cast<const FunctionEntity*>(expr.facts->entity);
	const Type* const* parameters = function->type->canonical->params;
	SmallList<Argument, 2> arguments;
	Argument argument = Argument();
	argument.valued = true;
	if ((expr.facts->value & 255) == kLiteralCallString)
	{
		const ConstValue* units = literal_object(&expr, expr.location);
		if (units == nullptr)
			return false;
		ConstPlace first = ConstPlace();
		first.root = RootKind::Literal;
		first.entity = &expr;
		first.type = units->type->element;
		argument.value = PointerTo(first, parameters[0]->unqualified);
		arguments.push_back(argument);
		argument.value = IntegerValue(parameters[1]->unqualified, units->count - 1);
		arguments.push_back(argument);
	}
	else if ((expr.facts->value & 255) == kLiteralCallRaw)
	{
		// p3-p4: the number's characters, a string literal's array.
		const ConstValue* units = literal_object(&expr, expr.location);
		if (units == nullptr)
			return false;
		ConstPlace first = ConstPlace();
		first.root = RootKind::Literal;
		first.entity = &expr;
		first.type = units->type->element;
		argument.value = PointerTo(first, parameters[0]->unqualified);
		arguments.push_back(argument);
	}
	else if ((expr.facts->value & 255) == kLiteralCallCharacter)
	{
		// p6: the character's value converted to the parameter.
		const Type* type = parameters[0]->unqualified;
		IntegralKind kind;
		IntegralKindOf(type, kind);
		argument.value = IntegerValue(type, ConvertIntegral(expr.facts->value >> 8, kind));
		arguments.push_back(argument);
	}
	else if ((expr.facts->value & 255) == kLiteralCallCooked)
	{
		const uint32_t length = expr.facts->value >> 8;
		uint64_t digits = 0;
		if (!IsFloating(parameters[0]))
		{
			if (!UserIntegerValue(expr.spelling.text, length, digits))
				return fail(expr.location, "a user-defined integer literal beyond unsigned long long");
			argument.value = IntegerValue(parameters[0]->unqualified, digits);
		}
		else
		{
			unsigned char bytes[16];
			std::string scratch;
			long double value = 0;
			const Type* parameter = parameters[0]->unqualified;
			if (!ScanFloatingValue(
					expr.spelling.text, length, FundamentalType::LongDouble, scratch, bytes, parameter->target))
				return fail(expr.location, "a floating literal outside constant evaluation");
			if (Binary128Type(parameter))
			{
				uint64_t low = 0, high = 0;
				std::memcpy(&low, bytes, 8);
				std::memcpy(&high, bytes + 8, 8);
				argument.value = Binary128Value(parameter, low, high);
			}
			else
			{
				if (FloatingRepresentation(FundamentalType::LongDouble, parameter->target) == FundamentalType::Double)
				{
					double narrow;
					std::memcpy(&narrow, bytes, sizeof narrow);
					value = narrow;
				}
#if __LDBL_MANT_DIG__ == 53
				else
					return fail(expr.location, "an x87 constant requires a wider host floating representation");
#elif __LDBL_MANT_DIG__ == 113
				else
					value = LoadExtended80(bytes);
#else
				else
					std::memcpy(&value, bytes, sizeof value);
#endif
				argument.value = FloatingValue(parameter, value);
			}
		}
		arguments.push_back(argument);
	}
	return invoke(function, nullptr, arguments.data(), static_cast<uint32_t>(arguments.size()), result, expr.location);
}

bool ConstantInterpreter::conversion_call(
	const syntax::Expr& expr, const ExprFacts* facts, const FunctionEntity* function, Result& result)
{
	// A conversion function (12.3.2) called on the operand's object: the
	// operand evaluated with its own facts, converted to the function's
	// class (13.3.1p4).
	const syntax::Expr* e = WithoutParentheses(&expr);
	stacks_.swaps.push_back(Swap{ e, e->facts, facts });
	e->facts = facts;
	ConstPlace object;
	const bool located = object_place(*e, object);
	e->facts = stacks_.swaps.back().converted;
	stacks_.swaps.pop_back();
	const ClassEntity* home = ClassOf(function->owner->entity->type);
	if (!located || (ClassOf(object.type) != home && !to_base(object, home, e->location)))
		return false;
	if (function->is_virtual)
		return fail(e->location, "a virtual conversion function in a constant expression");
	return invoke(function, &object, nullptr, 0, result, e->location);
}

bool ConstantInterpreter::call_value(const syntax::Expr& expr, ConstValue& out)
{
	// A call's scalar value (a reference result's referent read).
	const syntax::Expr* e = WithoutParentheses(&expr);
	Result result = Result();
	const bool called = e->kind == syntax::ExprKind::Call && (e->facts->flags & kUserLiteral) == 0
		? call(static_cast<const syntax::CallExpr&>(*e), result)
		: operator_call(*e, result);
	if (!called)
		return false;
	if (e->facts->category != ValueCategory::PRValue)
		return read(result.place, out, e->location);
	out = result.value;
	return true;
}

bool ConstantInterpreter::call_place(const syntax::Expr& expr, ConstPlace& out)
{
	// A call returning a reference designates its referent (5.2.2p10).
	const syntax::Expr* e = WithoutParentheses(&expr);
	Result result = Result();
	if (e->facts->category == ValueCategory::PRValue && ClassOf(e->facts->type) != nullptr)
		return temporary(*e, out);
	const bool called = e->kind == syntax::ExprKind::Call ? call(static_cast<const syntax::CallExpr&>(*e), result)
														  : operator_call(*e, result);
	if (!called)
		return false;
	out = result.place;
	return true;
}

bool ConstantInterpreter::constexpr_candidate(const FunctionEntity* function)
{
	if (function->is_constexpr || function->implicit || (function->defaulted && function->member))
		return true;
	// Clang permits the standard addressof wrapper in constant expressions
	// before C++17 too; libc++ uses that extension in its C++11 headers.
	// Its ordinary body still supplies the operation and must be available.
	if (function->name == nullptr || std::strcmp(function->name->spelling, "addressof") != 0)
		return false;
	const Type* type = function->type->canonical;
	if (type->param_count != 1 || type->params[0]->kind != TypeKind::LValueReference ||
		type->element->kind != TypeKind::Pointer || type->element->element != type->params[0]->element)
		return false;
	for (const Scope* scope = function->owner; scope != nullptr && scope->kind == ScopeKind::Namespace;
		scope = scope->parent)
	{
		const auto* space = static_cast<const NamespaceEntity*>(scope->entity);
		if (space == nullptr)
			return false;
		if (space->name != nullptr && std::strcmp(space->name->spelling, "std") == 0)
			return scope->parent != nullptr && scope->parent->parent == nullptr;
		if (!space->is_inline)
			return false;
	}
	return false;
}

bool ConstantInterpreter::evaluable(const FunctionEntity* function, uint32_t location)
{
	// 5.19p2: a constexpr function or constructor, with a definition; an
	// implicitly defined special member function is constexpr when its
	// actions are (12.1p6, 12.8p13), which evaluating them checks.
	if (function->deleted)
		return fail(location, "a call of a deleted function");
	if (!constexpr_candidate(function))
		return fail(location, "a call of a function that is not constexpr");
	if (frames_.size() - first_frame_ >= kCallDepth) {
		++analyzer_.graph_.constant_depth_rejections;
		return fail(location, "constexpr calls nested too deeply");
	}
	if (!analyzer_.constexpr_definition(function))
		return fail(location, "a constexpr function called before its definition");
	// Instantiating a generic lambda's body settles its inferred constexpr
	// eligibility. The initial candidate flag alone does not establish it.
	return constexpr_candidate(function) || fail(location, "a call of a function that is not constexpr");
}

bool ConstantInterpreter::invoke(const FunctionEntity* function, const ConstPlace* object, const Argument* arguments,
	uint32_t count, Result& result, uint32_t location, const syntax::Expr* assignment_lhs)
{
	if (!step(location))
		return false;
	// A block declaration keeps its own defaults, but calls the namespace
	// entity's definition and binds that body's parameters (3.5p6).
	const FunctionEntity* declaration = function;
	if (function->denotes != nullptr)
		function = function->denotes;
	if (cxx20_ && function->is_operator && function->owner == analyzer_.graph_.global &&
		(function->operator_token == TokenKind::KW_NEW || function->operator_token == TokenKind::KW_DELETE))
		return allocator_operation(function, arguments, count, result, location);
	if (function->builtin != BuiltinFunction::None)
		return builtin(function, arguments, count, result, location);
	if (c_static_initializer_ && function->c_linkage && !function->defined && hosted_strlen(function))
		return library_strlen(function->type->canonical->element->unqualified, arguments, count, result, location);
	if (function->c_linkage && !function->defined && hosted_sine(function))
		return library_sine(function->type->canonical->element->unqualified, arguments, count, result, location);
	if (function->conversion && function->is_constexpr && function->owner->kind == ScopeKind::Class)
	{
		const ClosureFacts* closure = analyzer_.graph_.closure_facts(
			static_cast<const ClassEntity*>(function->owner->entity));
		if (closure != nullptr && closure->conversion == function)
		{
			ConstPlace address;
			if (!entity_place(closure->invoker, closure->invoker->type, address, location))
				return false;
			result.value = PointerTo(address, function->type->canonical->element);
			return true;
		}
	}
	if (function->constructor)
	{
		if (result.target == nullptr)
			return fail(location, "a constructor call without its object");
		return run_constructor(function, *result.target, arguments, count, location);
	}
	// [expr.ass] requires a complete RHS parameter initialization before
	// evaluating an implicit receiver. Default assignment binds its source
	// directly, while an ordinary function may require a conversion or a
	// by-value object with its own lifetime.
	const size_t locals = locals_.size();
	const bool deferred = assignment_lhs != nullptr && function->has_implicit_object();
	const bool copy = IsAssignment(function->copy_kind) && !UserProvidedFunction(function) &&
		(object != nullptr || deferred) && count >= 1;
	ConstPlace receiver, source;
	if (deferred)
	{
		if (copy)
		{
			if (!argument_place(arguments[0], function->type->canonical->params[0], source, location) ||
				!operator_object(function, *assignment_lhs, receiver, location))
				return false;
		}
		else if (!evaluable(function, location) ||
			!bind_parameters(declaration, arguments, count, location, assignment_lhs, &receiver))
			return false;
		object = &receiver;
	}
	if (cxx20_ && object != nullptr && (object->root == RootKind::Allocation || object->root == RootKind::Object))
	{
		ConstValue* storage = nullptr;
		if (!locate(*object, false, storage, location))
			return false;
		if (storage->kind == ValueKind::OutsideLifetime)
			return fail(location, "a call on an object outside its lifetime");
	}
	if (copy)
	{
		// An implicitly defined copy or move assignment operator (12.8p28):
		// each subobject assigned, the object the result.
		if ((!deferred && !argument_place(arguments[0], function->type->canonical->params[0], source, location)) ||
			!copy_subobjects(function, *object, source, location))
			return false;
		result.place = *object;
		return true;
	}
	// The arguments' temporaries and the parameter objects end with the
	// caller's full-expression (5.2.2p4 leaves a parameter's end to the
	// implementation); the callee's own objects with the call.
	if (!deferred &&
		(!evaluable(function, location) || !bind_parameters(declaration, arguments, count, location, assignment_lhs)))
		return false;
	if (object != nullptr && !bind_closure_captures(function, *object, location))
		return false;
	// A complex or vector result's parts or lanes outlive the callee's
	// storage: made in the caller's before it.
	const Type* returns = function->type->canonical->element;
	const uint32_t held = returns->is_reference() ? 0
		: IsComplex(returns)                      ? 2
		: LaneVector(returns)                     ? static_cast<uint32_t>(returns->unqualified->bound)
												  : 0;
	result.held = held != 0 ? arena_.allocate_array<ConstValue>(held) : nullptr;
	Region callee = region();
	callee.locals = locals;
	bool done;
	if (folding_)
	{
		Folding folding(folding_, false);
		done = invoke_body(function, object, locals, result, location);
	}
	else
		done = invoke_body(function, object, locals, result, location);
	end_parameters(function, locals);
	return release(callee) && done && valid_pointer(result.value, location);
}

bool ConstantInterpreter::invoke_body(
	const FunctionEntity* function, const ConstPlace* object, size_t first_local, Result& result, uint32_t location)
{
	++analyzer_.graph_.constant_call_body_requests;
	const bool scalar = object == nullptr && ConstantMemo::scalar_signature(function);
	if (scalar && !memo_)
		memo_.reset(new ConstantMemo);
	const bool eligible = scalar && memo_->eligible(function);
	SmallList<uint64_t, 8> arguments;
	if (eligible)
	{
		for (uint32_t i = 0; i < function->type->canonical->param_count; ++i)
		{
			// A by-value integral parameter is initialized storage of this
			// call. Reading its key is bookkeeping, not an interpreter step.
			const ConstPlace& parameter = locals_[first_local + i].place;
			const ConstValue& value = *objects_[parameter.object].value;
			arguments.push_back(value.bits);
			arguments.push_back(value.high);
		}
	}
	const ConstantCallKey key{ function, arguments.data(), static_cast<uint32_t>(arguments.size()) };
	if (eligible)
	{
		++analyzer_.graph_.constant_memo_requests;
		if (const auto* known = memo_->calls.find(key))
		{
			++analyzer_.graph_.constant_memo_hits;
			if (!reuse_call(known->steps, known->depth, location))
				return false;
			result.value = known->value;
			++analyzer_.graph_.constant_call_reuses;
			return true;
		}
		++analyzer_.graph_.constant_memo_misses;
	}
	++analyzer_.graph_.constant_call_body_executions;
	Frame frame = Frame();
	frame.function = function;
	frame.has_this = object != nullptr;
	if (object != nullptr)
		frame.self = *object;
	frame.first_local = first_local;
	frame.result = &result;
	frame.peak_depth = frames_.size() + 1;
	const size_t parent_depth = frames_.size();
	const uint64_t first_step = steps_;
	const uint32_t source_uses = source_site_uses_;
	frames_.push_back(frame);
	telemetry::note_peak(analyzer_.graph_.constant_call_depth_peak, frames_.size() - first_frame_);
	const size_t swaps = suspend_swaps();
	const SourceSite lexical_site(source_site_, kNoSourceSite, true);
	const bool done = body(function, result, location);
	resume_swaps(swaps);
	const size_t peak = frames_.back().peak_depth;
	frames_.pop_back();
	if (frames_.size() > first_frame_)
		frames_.back().peak_depth = std::max(frames_.back().peak_depth, peak);
	if (eligible && done && !incomplete_class_ && result.value.kind == ValueKind::Integer &&
		source_uses == source_site_uses_)
	{
		if (memo_->remember(key, ConstantCallResult{ result.value, steps_ - first_step, peak - parent_depth }))
			++analyzer_.graph_.constant_call_builds;
		else
			++analyzer_.graph_.constant_memo_saturated;
	}
	return done;
}

bool ConstantInterpreter::builtin(
	const FunctionEntity* function, const Argument* arguments, uint32_t count, Result& result, uint32_t location)
{
	// GCC's builtins with constant results: __builtin_expect's first
	// argument; __builtin_strlen of a constant string; the absolute values.
	const Type* type = function->type->canonical;
	switch (function->builtin)
	{
	case BuiltinFunction::Expect:
	{
		ConstValue value, expected;
		if (count != 2 || !converted(*arguments[0].expr, arguments[0].conversion, value) ||
			!converted(*arguments[1].expr, arguments[1].conversion, expected) ||
			!convert_scalar(value, type->element, location))
			return false;
		result.value = value;
		return true;
	}
	case BuiltinFunction::Strlen:
		return library_strlen(type->element->unqualified, arguments, count, result, location);
	case BuiltinFunction::Library:
	{
		const char* name = function->label;
		if (library_comparison(function, arguments, count, result, location) ||
			library_floating(function, arguments, count, result, location))
			return failure_ == nullptr;
		// GCC folds __builtin_abs, labs, llabs and fabs[f|l] of a constant
		// (the most negative integer's absolute value overflows, 5p4).
		const bool integer = std::strcmp(name, "__builtin_abs") == 0 || std::strcmp(name, "__builtin_labs") == 0 ||
			std::strcmp(name, "__builtin_llabs") == 0;
		const bool floating = std::strncmp(name, "__builtin_fabs", 14) == 0;
		ConstValue value;
		if ((!integer && !floating) || count != 1 || !converted(*arguments[0].expr, arguments[0].conversion, value))
			return fail(location, "a builtin function that is not a constant expression");
		const Type* result_type = type->element->unqualified;
		if (floating && value.kind == ValueKind::Binary128)
		{
			result.value = value;
			result.value.type = result_type;
			result.value.high &= ~(uint64_t(1) << 63);
			return true;
		}
		if (floating && value.kind == ValueKind::Floating)
		{
			result.value = FloatingValue(result_type, std::fabs(value.floating));
			return true;
		}
		IntegralKind kind;
		if (!integer || value.kind != ValueKind::Integer || !IntegralKindOf(result_type, kind))
			return fail(location, "an absolute value of no arithmetic constant");
		result.value = IntegerValue(result_type, value.bits);
		if (static_cast<int64_t>(value.bits) < 0 &&
			!IntegralOperation(TokenKind::OP_MINUS, kind, 0, value.bits, result.value.bits))
			return fail(location, "an absolute value that overflows");
		return true;
	}
	default:
		return fail(location, "a builtin function that is not a constant expression");
	}
}

bool ConstantInterpreter::library_comparison(
	const FunctionEntity* function, const Argument* arguments, uint32_t count, Result& result, uint32_t location)
{
	// __builtin_strcmp and __builtin_strncmp of constant strings, which
	// both host compilers fold: the code units compared as unsigned char
	// up to the first difference or null (or n), the result's sign theirs.
	// False when the call is neither (`result` untouched).
	const char* name = function->label;
	const bool bounded = std::strcmp(name, "__builtin_strncmp") == 0;
	if (!bounded && std::strcmp(name, "__builtin_strcmp") != 0)
		return false;
	ConstValue left, right, limit;
	if (count != (bounded ? 3u : 2u) || !converted(*arguments[0].expr, arguments[0].conversion, left) ||
		!converted(*arguments[1].expr, arguments[1].conversion, right) ||
		(bounded && !converted(*arguments[2].expr, arguments[2].conversion, limit)))
		return true;
	if (left.kind != ValueKind::Pointer || right.kind != ValueKind::Pointer)
		return fail(location, "a string comparison of no constant strings"), true;
	int64_t answer = 0;
	for (uint64_t i = 0; !bounded || i < limit.bits; ++i)
	{
		ConstValue a, b;
		if (!step(location) || !read(PlaceOf(left, left.type->element), a, location) ||
			!read(PlaceOf(right, right.type->element), b, location))
			return true;
		const uint64_t x = a.bits & 0xff, y = b.bits & 0xff;
		if (x != y || x == 0)
		{
			answer = x < y ? -1 : x > y ? 1 : 0;
			break;
		}
		if (!advance(left, 1, location) || !advance(right, 1, location))
			return true;
	}
	result.value = IntegerValue(function->type->canonical->element->unqualified,
		ConvertIntegral(static_cast<uint64_t>(answer), IntegralKind{ 32, true }));
	return true;
}

bool ConstantInterpreter::library_floating(
	const FunctionEntity* function, const Argument* arguments, uint32_t count, Result& result, uint32_t location)
{
	// GCC folds __builtin_fma, sin, copysign, fmax and fmin[f|l] of constants
	// (C99 7.12.11.1, 7.12.12.2-3: a NaN operand of fmax or fmin yields
	// the other). False when the call is none of them.
	const char* name = function->label;
	if (std::strncmp(name, "__builtin_", 10) != 0)
		return false;
	name += 10;
	const size_t length = std::strlen(name);
	const size_t base = length != 0 && (name[length - 1] == 'f' || name[length - 1] == 'l') &&
			std::strncmp(name, "copysign", 8) != 0
		? length - 1
		: length;
	if (base == 3 && std::strncmp(name, "fma", 3) == 0)
		return library_fma(function->type->canonical->element->unqualified, arguments, count, result, location);
	if (base == 3 && std::strncmp(name, "sin", 3) == 0)
		return library_sine(function->type->canonical->element->unqualified, arguments, count, result, location), true;
	const bool copysign = std::strncmp(name, "copysign", 8) == 0 && (length == 8 || length == 9);
	const bool maximum = base == 4 && std::strncmp(name, "fmax", 4) == 0;
	const bool minimum = base == 4 && std::strncmp(name, "fmin", 4) == 0;
	if (!copysign && !maximum && !minimum)
		return false;
	ConstValue x, y;
	if (count != 2 || !converted(*arguments[0].expr, arguments[0].conversion, x) ||
		!converted(*arguments[1].expr, arguments[1].conversion, y))
		return true;
	if (x.kind == ValueKind::Binary128 || y.kind == ValueKind::Binary128)
	{
		const Type* target = function->type->canonical->element->unqualified;
		if (!convert_scalar(x, target, location) || !convert_scalar(y, target, location))
			return true;
		if (x.kind != ValueKind::Binary128 || y.kind != ValueKind::Binary128)
			return fail(location, "a floating builtin with incompatible representations"), true;
		const binary128::Bits a{ x.bits, x.high }, b{ y.bits, y.high };
		if (copysign)
		{
			result.value = x;
			result.value.high = (x.high & ~(uint64_t(1) << 63)) | (y.high & (uint64_t(1) << 63));
		}
		else if (binary128::nan(a))
			result.value = y;
		else if (binary128::nan(b))
			result.value = x;
		else
			result.value = Binary128Comparison(maximum ? TokenKind::OP_GT : TokenKind::OP_LT, x, y) ? x : y;
		return true;
	}
	if (x.kind != ValueKind::Floating || y.kind != ValueKind::Floating)
		return fail(location, "a floating builtin of no floating constants"), true;
	const long double value = copysign ? std::copysign(x.floating, y.floating)
		: maximum                      ? std::fmax(x.floating, y.floating)
									   : std::fmin(x.floating, y.floating);
	result.value = FloatingValue(function->type->canonical->element->unqualified, value);
	return true;
}

bool ConstantInterpreter::hosted_strlen(const FunctionEntity* function) const
{
	if (!analyzer_.hosted() || function->owner != analyzer_.graph_.global || function->label == nullptr ||
		std::strcmp(function->label, "strlen") != 0)
		return false;
	const Type* signature = function->type->canonical;
	if (signature->param_count != 1 || signature->variadic || !IsIntegralType(signature->element) ||
		signature->params[0]->kind != TypeKind::Pointer)
		return false;
	IntegralKind result;
	IntegralKindOf(signature->element, result);
	const Type* element = signature->params[0]->element;
	return result.bits == analyzer_.types_.layout().pointer_bytes * 8u && !result.is_signed && element->cv == kConst &&
		element->kind == TypeKind::Fundamental && element->fundamental == FundamentalType::Char;
}

bool ConstantInterpreter::library_strlen(
	const Type* result_type, const Argument* arguments, uint32_t count, Result& result, uint32_t location)
{
	ConstValue pointer;
	if (count != 1 || !converted(*arguments[0].expr, arguments[0].conversion, pointer) ||
		pointer.kind != ValueKind::Pointer)
		return false;
	uint64_t length = 0;
	for (;;)
	{
		ConstValue unit;
		if (!step(location) || !read(PlaceOf(pointer, pointer.type->element), unit, location))
			return false;
		if (unit.bits == 0)
			break;
		++length;
		if (!advance(pointer, 1, location))
			return false;
	}
	result.value = IntegerValue(result_type, length);
	return true;
}

bool ConstantInterpreter::hosted_sine(const FunctionEntity* function) const
{
	if (!analyzer_.hosted() || function->owner != analyzer_.graph_.global || function->label == nullptr ||
		std::strncmp(function->label, "sin", 3) != 0)
		return false;
	const Type* signature = function->type->canonical;
	const Type* target = signature->element->unqualified;
	if (signature->param_count != 1 || signature->variadic || target != signature->params[0]->unqualified ||
		target->kind != TypeKind::Fundamental)
		return false;
	const auto* positions = analyzer_.source_positions();
	return (target->fundamental == FundamentalType::Double ? std::strcmp(function->label, "sin") == 0
				   : target->fundamental == FundamentalType::Float
				   ? std::strcmp(function->label, "sinf") == 0
				   : target->fundamental == FundamentalType::LongDouble && std::strcmp(function->label, "sinl") == 0) &&
		positions != nullptr && function->parameters != nullptr &&
		positions->in_system_header(function->parameters->location);
}

bool ConstantInterpreter::library_sine(
	const Type* target, const Argument* arguments, uint32_t count, Result& result, uint32_t location)
{
	if (count != 1)
		return fail(location, "a sine with the wrong number of arguments");
	ConstValue input;
	if (arguments[0].valued)
		input = arguments[0].value;
	else if (arguments[0].expr == nullptr || !converted(*arguments[0].expr, arguments[0].conversion, input))
		return false;
	if (!convert_scalar(input, target, location))
		return false;
	result.value = ConstantSine(input);
	return result.value.kind != ValueKind::Indeterminate ||
		fail(location, "a sine outside its constant range or supported precision");
}

bool ConstantInterpreter::library_fma(
	const Type* target, const Argument* arguments, uint32_t count, Result& result, uint32_t location)
{
	if (count != 3)
		return fail(location, "a fused multiply-add with the wrong number of arguments"), true;
	binary128::Bits inputs[3];
	for (uint32_t i = 0; i < count; ++i)
	{
		ConstValue value;
		if (!converted(*arguments[i].expr, arguments[i].conversion, value) || !convert_scalar(value, target, location))
			return true;
		if (value.kind == ValueKind::Binary128)
			inputs[i] = binary128::Bits{ value.bits, value.high };
		else if (value.kind != ValueKind::Floating || !binary128::from_host(value.floating, inputs[i]))
			return fail(location, "a fused multiply-add of no floating constants"), true;
	}

	const FundamentalType representation = FloatingRepresentation(target->fundamental, target->target);
	const InterchangeFormat binary32{ 24, 127 }, binary64{ 53, 1023 };
	const auto& format = representation == FundamentalType::Float ? binary32
		: representation == FundamentalType::Double               ? binary64
		: representation == FundamentalType::LongDouble           ? kExtended80
																  : kBinary128;
	binary128::Bits answer;
	if (!binary128::fused_multiply_add(inputs[0], inputs[1], inputs[2], format, answer))
		return fail(location, "a fused multiply-add outside its constant range"), true;

	if (Binary128Type(target))
		result.value = Binary128Value(target, answer.low, answer.high);
	else if (representation == FundamentalType::Float)
	{
		const uint32_t bits = static_cast<uint32_t>(answer.low);
		float value;
		std::memcpy(&value, &bits, sizeof value);
		result.value = FloatingValue(target, value);
	}
	else if (representation == FundamentalType::Double)
	{
		double value;
		std::memcpy(&value, &answer.low, sizeof value);
		result.value = FloatingValue(target, value);
	}
	else
	{
		unsigned char bytes[16] = {};
		std::memcpy(bytes, &answer.low, 8);
		std::memcpy(bytes + 8, &answer.high, 2);
#if __LDBL_MANT_DIG__ == 64
		long double value;
		std::memcpy(&value, bytes, sizeof value);
#elif __LDBL_MANT_DIG__ == 113
		const long double value = LoadExtended80(bytes);
#else
		const long double value = 0;
		return fail(location, "an x87 constant requires a wider host floating representation"), true;
#endif
		result.value = FloatingValue(target, value);
	}
	return true;
}

bool ConstantInterpreter::bind_parameters(const FunctionEntity* function, const Argument* arguments, uint32_t count,
	uint32_t location, const syntax::Expr* assignment_lhs, ConstPlace* receiver)
{
	// 5.2.2p4: each parameter initialized from its argument (a missing one
	// from the default argument, 8.3.6), evaluated in the caller's frame
	// before the callee's names are bound.
	const Type* type = function->type->canonical;
	if (count > type->param_count && !type->variadic)
		return fail(location, "a call with more arguments than parameters");
	// An argument matched by `...` (5.2.2p7) is evaluated, its value
	// unused: a constexpr function reads none (7.1.5p3 allows the
	// ellipsis, and no va_arg is a constant expression).
	for (uint32_t i = type->param_count; i < count; ++i)
	{
		const Argument& extra = arguments[i];
		if (extra.valued || extra.bound)
			continue;
		const ExprFacts* facts = WithoutParentheses(extra.expr)->facts;
		ConstValue value;
		if (facts != nullptr && ClassOf(facts->type) != nullptr)
		{
			ConstPlace place;
			if (!new_object(facts->type, place, location, ObjectStorage::Temporary) ||
				!initialize_from(*extra.expr, extra.conversion, place))
				return false;
			register_temporary(place, location);
		}
		else if (!converted(*extra.expr, extra.conversion, value))
			return false;
	}
	SmallList<const Entity*, 8> entities;
	const FunctionEntity* definition = function->denotes != nullptr ? function->denotes : function;
	for (const Binding* binding = definition->scope != nullptr ? definition->scope->bindings : nullptr;
		binding != nullptr; binding = binding->next)
	{
		if (binding->kind == BindingKind::Parameter)
			entities.push_back(binding->entity);
	}
	// Nonmember and explicit-object assignments have two ordinary
	// parameters. Evaluate them in reverse order but bind by position.
	const bool reverse = assignment_lhs != nullptr && receiver == nullptr;
	SmallList<Local, 8> bound(type->param_count, Local());
	for (uint32_t position = 0; position < type->param_count; ++position)
	{
		const uint32_t i = reverse ? type->param_count - 1 - position : position;
		const Type* parameter = type->params[i];
		const Entity* entity = i < entities.size() ? entities[i] : nullptr;
		Argument argument = Argument();
		// A default argument's source location builtins report the
		// outermost such use: this call (see Intrinsic::SourceFile).
		const SourceSite site(source_site_, i < count ? kNoSourceSite : location);
		if (i < count)
			argument = arguments[i];
		else
		{
			argument.expr = analyzer_.default_argument(function, i);
			if (argument.expr == nullptr)
				return fail(location, "a call without an argument for a parameter");
			argument.conversion = WithoutParentheses(argument.expr)->facts != nullptr
				? WithoutParentheses(argument.expr)->facts->conversion
				: nullptr;
		}
		Local& local = bound[i];
		local.entity = entity;
		if (parameter->is_reference())
		{
			if (!argument_place(argument, parameter, local.place, location))
				return false;
			continue;
		}
		const Type* object = entity != nullptr && !entity->type->is_reference() &&
				entity->type->kind != TypeKind::Array && entity->type->kind != TypeKind::Function
			? entity->type
			: parameter;
		ConstValue value;
		if (const ClassEntity* cls = ClassOf(parameter))
		{
			if (!new_object(object, local.place, location, ObjectStorage::Temporary))
				return false;
			if (argument.bound)
			{
				ConstValue source;
				if (!read(argument.place, source, location) || !write(local.place, source, location))
					return false;
			}
			else if (WithoutParentheses(argument.expr)->kind == syntax::ExprKind::BracedInit &&
				analyzer_.initializer_list_element(parameter) != nullptr)
			{
				// A list constructor's argument is the backing-array view,
				// even when this same list's facts name the enclosing object.
				// Materializing that object again would re-enter its constructor.
				const syntax::BracedInitList& list = static_cast<const syntax::BracedInitList&>(
					*WithoutParentheses(argument.expr));
				if (!list_object(cls, local.place, list, location))
					return false;
			}
			else if (!initialize_from(*argument.expr, argument.conversion, local.place))
				return false;
			// Match the call boundary: a parameter with a nontrivial
			// destructor is passed by address and destroyed by its caller.
			if (cls->destructor != nullptr && !cls->destructor->trivial)
				register_temporary(local.place, location);
			continue;
		}
		if (argument.valued)
			value = argument.value;
		else if (argument.bound)
		{
			if (!read(argument.place, value, location))
				return false;
		}
		else if (!converted(*argument.expr, argument.conversion, value))
			return false;
		if (!convert_scalar(value, parameter, location) || !new_object(object, local.place, location))
			return false;
		value.flags &= ~kValueZeroed;
		if (!write(local.place, value, location))
			return false;
	}
	// Resolve the receiver while the caller's frame is still visible.
	if (receiver != nullptr && !operator_object(function, *assignment_lhs, *receiver, location))
		return false;
	for (const Local& local : bound)
		locals_.push_back(local);
	return true;
}

void ConstantInterpreter::end_parameters(const FunctionEntity* function, size_t first)
{
	// The caller's cleanup ends a by-address parameter with a nontrivial
	// destructor. Other parameters' lifetimes end here.
	const Type* type = function->type->canonical;
	for (uint32_t i = 0; i < type->param_count && first + i < locals_.size(); ++i)
	{
		const ConstPlace& place = locals_[first + i].place;
		if (!type->params[i]->is_reference() && place.root == RootKind::Object && place.object < objects_.size() &&
			objects_[place.object].temporary == 0)
			objects_[place.object].generation = ++stacks_.generation;
	}
}

bool ConstantInterpreter::body(const FunctionEntity* function, Result& result, uint32_t location)
{
	// The function body's statements; flowing off the end of a function
	// that returns a value is undefined (6.6.3p2).
	(void)result;
	const syntax::FunctionBody* definition = function->body;
	if (definition == nullptr || definition->body == nullptr)
		return function->constructor || fail(location, "a constexpr function without a body");
	Flow flow = Flow::Next;
	if (!compound(*definition->body, flow))
		return false;
	if (flow == Flow::Return || function->constructor || IsVoid(function->type->canonical->element))
		return true;
	return fail(location, "a constexpr function flows off its end");
}

// -------------------------------------------------------------- statements

bool ConstantInterpreter::compound(const syntax::CompoundStmt& block, Flow& flow)
{
	// Each statement releases its scratch here. Destruction of its
	// temporaries follows its full-expressions, and variables end on block exit.
	const Region scope = region();
	bool done = true;
	for (const syntax::Stmt* item : block.items)
	{
		const Region statement = region();
		if (!execute(*item, flow))
		{
			done = false;
			break;
		}
		if (!Declares(item) && !release(statement))
		{
			done = false;
			break;
		}
		if (flow != Flow::Next)
			break;
	}
	return release(scope) && done;
}

bool ConstantInterpreter::execute_substatement(const syntax::Stmt& stmt, Flow& flow)
{
	// A single substatement has its own block scope. An explicit compound
	// already releases its declarations in compound().
	if (!analyzer_.cxx20_ || !Declares(&stmt))
		return execute(stmt, flow);
	const Region scope = region();
	const bool done = execute(stmt, flow);
	return release(scope) && done;
}

bool ConstantInterpreter::execute(const syntax::Stmt& first, Flow& flow)
{
	const syntax::Stmt* current = &first;
	while (const syntax::Stmt* body = syntax::LabelBody(*current))
	{
		if (!step(current->location))
			return false;
		if (current == seeking_)
			seeking_ = nullptr;
		current = body;
	}
	const syntax::Stmt& stmt = *current;
	if (!step(stmt.location))
		return false;
	// A switch transferring to its label skips preceding statements.
	if (seeking_ != nullptr && stmt.kind != syntax::StmtKind::Compound)
		return true;
	const Region statement = region();
	switch (stmt.kind)
	{
	case syntax::StmtKind::Ambiguous:
		return execute(static_cast<const syntax::AmbiguousStmt&>(stmt).reading(), flow);
	case syntax::StmtKind::Compound:
		return compound(static_cast<const syntax::CompoundStmt&>(stmt), flow);
	case syntax::StmtKind::Expression:
	{
		const auto& statement = static_cast<const syntax::ExpressionStmt&>(stmt);
		const syntax::Expr* expr = statement.expression;
		if (statement.contract_assertion)
		{
			bool accepted = false;
			return test_full_expression(*expr, accepted) &&
				(accepted || fail(stmt.location, "a contract assertion evaluated to false"));
		}
		return expr == nullptr || discard_full_expression(*expr);
	}
	case syntax::StmtKind::Declaration:
		return declaration(*static_cast<const syntax::DeclarationStmt&>(stmt).declaration);
	case syntax::StmtKind::If:
	{
		const syntax::IfStmt& branch = static_cast<const syntax::IfStmt&>(stmt);
		bool selected = false;
		bool done = true;
		if (branch.consteval_kind == syntax::IfStmt::Consteval::None)
			done = condition(branch.condition, selected, stmt.location);
		else
			selected = branch.consteval_kind == syntax::IfStmt::Consteval::Positive;
		if (done && selected)
			done = execute_substatement(*branch.then_branch, flow);
		else if (done && syntax::LiveElse(branch) != nullptr)
			done = execute_substatement(*branch.else_branch, flow);
		return release(statement) && done;
	}
	case syntax::StmtKind::While:
	{
		// Each iteration's objects end with it (6.5p2), and its scratch
		// with them (a region per iteration, as it may take a new block).
		const syntax::ConditionalLoopStmt& loop = static_cast<const syntax::ConditionalLoopStmt&>(stmt);
		for (;;)
		{
			const Region iteration = region();
			bool selected = false, leave = false;
			if (!step(stmt.location) || !condition(loop.condition, selected, stmt.location))
				return false;
			if (!selected)
				break;
			if (!loop_body(stmt, *loop.body, flow, leave))
				return false;
			if (!release(iteration))
				return false;
			if (leave)
				break;
		}
		return release(statement);
	}
	case syntax::StmtKind::Do:
	{
		const syntax::DoStmt& loop = static_cast<const syntax::DoStmt&>(stmt);
		for (;;)
		{
			const Region iteration = region();
			bool selected = false, leave = false;
			if (!step(stmt.location) || !loop_body(stmt, *loop.body, flow, leave))
				return false;
			if (leave)
				break;
			if (!test_full_expression(*loop.condition, selected))
				return false;
			if (!release(iteration))
				return false;
			if (!selected)
				break;
		}
		return release(statement);
	}
	case syntax::StmtKind::For:
	{
		const syntax::ForStmt& loop = static_cast<const syntax::ForStmt&>(stmt);
		bool done = loop.init_declaration != nullptr
			? declaration(*loop.init_declaration)
			: loop.init_expression == nullptr || discard_full_expression(*loop.init_expression);
		while (done)
		{
			const Region iteration = region();
			bool selected = true, leave = false;
			if (!step(stmt.location) ||
				(loop.condition != nullptr && !condition(*loop.condition, selected, stmt.location)))
			{
				done = false;
				break;
			}
			if (!selected)
				break;
			if (!loop_body(stmt, *loop.body, flow, leave))
			{
				done = false;
				break;
			}
			if (leave)
				break;
			if (loop.iteration != nullptr && !discard_full_expression(*loop.iteration))
			{
				done = false;
				break;
			}
			if (!release(iteration))
				return false;
		}
		return release(statement) && done;
	}
	case syntax::StmtKind::Switch:
		return switch_statement(static_cast<const syntax::ConditionalLoopStmt&>(stmt), flow);
	case syntax::StmtKind::RangeFor:
		return range_for(static_cast<const syntax::RangeForStmt&>(stmt), flow);
	case syntax::StmtKind::Try:
		// Analysis checks the edition at this declaration. An evaluated
		// throw still fails the constant expression before reaching a handler.
		return execute_substatement(*static_cast<const syntax::TryStmt&>(stmt).body, flow);
	case syntax::StmtKind::Break:
	case syntax::StmtKind::Continue:
		jump_target_ = static_cast<const syntax::JumpStmt&>(stmt).target;
		flow = stmt.kind == syntax::StmtKind::Break ? Flow::Break : Flow::Continue;
		return true;
	case syntax::StmtKind::Return:
	{
		const size_t first = temporary_mark();
		if (!returned(static_cast<const syntax::ValueStmt&>(stmt)) || !end_full_expression(first))
			return false;
		flow = Flow::Return;
		return true;
	}
	default:
		return fail(stmt.location, "a statement that is not allowed in a constexpr function");
	}
}

bool ConstantInterpreter::range_for(const syntax::RangeForStmt& stmt, Flow& flow)
{
	// 6.5.4p1 (C++14 constexpr bodies): the equivalent the analysis
	// recorded (sema::RangeForFacts) -- its variables, then the loop: the
	// condition, the for-range-declaration and the statement (an
	// iteration's objects end with it), the increment.
	const RangeForFacts* facts = stmt.facts;
	if (facts == nullptr)
		return fail(stmt.location, "a range-based for statement outside constant evaluation");
	const auto declare = [&](const syntax::InitDeclarator& declarator) {
		const Binding* binding = declarator.declared;
		return binding != nullptr && binding->kind == BindingKind::Variable &&
			local_variable(static_cast<const VariableEntity*>(binding->entity),
				VariableInitializer(binding->entity, declarator.initializer), stmt.location);
	};
	const Region statement = region();
	if ((facts->range != nullptr && !declare(*facts->range)) || !declare(*facts->begin) ||
		(facts->end != nullptr && !declare(*facts->end)))
		return false;
	for (;;)
	{
		const Region iteration = region();
		bool selected = false, leave = false;
		if (!step(stmt.location) || !test_full_expression(*facts->condition, selected))
			return false;
		if (!selected)
			break;
		if (!declare(facts->declaration) || !loop_body(stmt, *stmt.body, flow, leave))
			return false;
		if (leave)
			break;
		// The range declaration belongs to the body of the equivalent
		// for-loop. Destroy it before evaluating the increment.
		if (analyzer_.cxx20_ && !release(iteration))
			return false;
		if (!discard_full_expression(*facts->increment) || !release(iteration))
			return false;
	}
	return release(statement);
}

bool ConstantInterpreter::loop_body(const syntax::Stmt& owner, const syntax::Stmt& body, Flow& flow, bool& leave)
{
	if (!execute_substatement(body, flow))
		return false;
	if (flow == Flow::Break || flow == Flow::Continue)
	{
		if (jump_target_ != nullptr && jump_target_ != &owner)
		{
			leave = true;
			return true;
		}
		jump_target_ = nullptr;
	}
	if (flow == Flow::Break)
	{
		flow = Flow::Next;
		leave = true;
	}
	else if (flow == Flow::Continue)
		flow = Flow::Next;
	else if (flow == Flow::Return)
		leave = true;
	return true;
}

bool ConstantInterpreter::switch_statement(const syntax::ConditionalLoopStmt& stmt, Flow& flow)
{
	// 6.4.2: the condition's promoted value selects the case label (or the
	// default label) execution resumes at.
	const Region statement = region();
	const size_t first = temporary_mark();
	ConstValue value;
	const syntax::Condition& written = stmt.condition;
	if (written.declaration != nullptr)
	{
		const VariableEntity* variable = written.declaration->declared != nullptr
			? static_cast<const VariableEntity*>(written.declaration->declared->entity)
			: nullptr;
		ConstPlace place;
		if (variable == nullptr || !local_variable(variable, written.declaration->initializer, stmt.location) ||
			!local(variable, place) || !read(place, value, stmt.location))
			return false;
		const Conversion* conversion = written.declaration->conversion;
		if (conversion != nullptr && conversion->result != nullptr &&
			!convert_scalar(value, conversion->result, stmt.location))
			return false;
	}
	else if (!operand(*written.expression, value))
		return false;
	if (!end_full_expression(first))
		return false;
	if (value.kind != ValueKind::Integer)
		return fail(stmt.location, "a switch condition that is not an integer");
	const syntax::Stmt* fallback = nullptr;
	const syntax::Stmt* target = SwitchTarget(stmt.body, value, fallback, 0);
	if (target == nullptr)
		target = fallback;
	bool done = true;
	if (target != nullptr)
	{
		seeking_ = target;
		done = execute_substatement(*stmt.body, flow);
		seeking_ = nullptr;
		if (flow == Flow::Break && (jump_target_ == nullptr || jump_target_ == &stmt))
		{
			jump_target_ = nullptr;
			flow = Flow::Next;
		}
	}
	return release(statement) && done;
}

bool ConstantInterpreter::condition(const syntax::Condition& written, bool& out, uint32_t location)
{
	// 6.4p2-p4: an expression, or a declared variable's value, contextually
	// converted to bool.
	if (written.declaration == nullptr)
		return test_full_expression(*written.expression, out);
	const VariableEntity* variable = written.declaration->declared != nullptr
		? static_cast<const VariableEntity*>(written.declaration->declared->entity)
		: nullptr;
	ConstPlace place;
	ConstValue value;
	if (variable == nullptr || !local_variable(variable, written.declaration->initializer, location) ||
		!local(variable, place) || !read(place, value, location))
		return false;
	return truth_of(value, out, location);
}

bool ConstantInterpreter::declaration(const syntax::Decl& decl)
{
	// A block-scope declaration: its variables are created and initialized
	// (a structured binding's object e; a tuple-like E's names, reference
	// variables bound to get<i>(e); the other names designate parts of e);
	// types, aliases, static assertions and using-declarations do nothing.
	if (decl.kind != syntax::DeclKind::Simple)
		return true;
	for (const syntax::InitDeclarator& declarator : static_cast<const syntax::SimpleDecl&>(decl).declarators)
	{
		const Binding* binding = declarator.declared;
		if (binding == nullptr || binding->kind != BindingKind::Variable)
			continue;
		if (!local_variable(static_cast<const VariableEntity*>(binding->entity),
				VariableInitializer(binding->entity, declarator.initializer), decl.location))
			return false;
	}
	return true;
}

bool ConstantInterpreter::local_variable(
	const VariableEntity* variable, const syntax::Initializer* initializer, uint32_t location)
{
	// A block-scope extern can redeclare a namespace-scope entity.
	// There is no definition or lifetime to start in this frame.
	if (variable->is_extern || variable->owner->kind == ScopeKind::Namespace)
		return true;
	// P2647R1: C++23 permits control flow through a block static
	// declaration if the variable is usable in constant expressions.
	// That value is already evaluated and attached to its declaration;
	// do not create a fresh per-call automatic object or rerun its
	// initializer. Ordinary constant storage and identity remain intact.
	if (variable->is_static || variable->is_thread_local)
	{
		const Type* type = variable->type;
		const bool const_integral = !type->is_reference() &&
			(type->cv & kConst) != 0 && (type->cv & kVolatile) == 0 &&
			(IsIntegralType(type) || type->kind == TypeKind::Enum);
		if (analyzer_.cxx_edition_ >= 23 && variable->is_static &&
			!variable->is_thread_local && (type->cv & kVolatile) == 0 &&
			(variable->is_constexpr || const_integral) &&
			analyzer_.variable_value(variable) != nullptr)
			return true;
		return fail(location, "a static or thread_local variable in a constant expression");
	}
	Local local = Local();
	local.entity = variable;
	const Type* type = variable->type;
	const size_t first = temporary_mark();
	if (type->is_reference())
	{
		const syntax::Expr* single = reference_initializer(initializer);
		if (single != nullptr && single->kind == syntax::ExprKind::BracedInit && single->facts != nullptr &&
			(single->facts->flags & kInitializerList) != 0)
		{
			// A temporary std::initializer_list object the list initializes,
			// bound and extended (8.5.4p3, 12.2p5: `auto&& __range = {...}`).
			if (!new_object(single->facts->type, local.place, location))
				return false;
			locals_.push_back(local);
			return list_object(ClassOf(single->facts->type), local.place,
					   *static_cast<const syntax::BracedInitList*>(single), location) &&
				end_full_expression(first);
		}
		const Conversion* conversion = single != nullptr ? RecordedConversion(single) : nullptr;
		if (single == nullptr || !bind(*single, conversion, type, local.place))
			return fail(location, "a reference variable outside constant evaluation");
		if (analyzer_.cxx20_)
			extend_local_temporary(local.place, first, *single, conversion);
		locals_.push_back(local);
		return end_full_expression(first);
	}
	if (!new_object(type, local.place, location, ObjectStorage::Tracked))
		return false;
	locals_.push_back(local);
	if (!construct(type, local.place, initializer, variable->constructor, location))
		return false;
	if (analyzer_.cxx20_)
		register_destruction(local.place, location);
	return end_full_expression(first);
}

bool ConstantInterpreter::returned(const syntax::ValueStmt& stmt)
{
	// 6.6.3p2: the returned expression copy-initializes the result (a
	// reference binds to it).
	const Frame& frame = frames_.back();
	Result* result = frame.result;
	const syntax::Expr* value = stmt.value;
	const FunctionEntity* function = frame.function;
	const Type* returns = function->type->canonical->element;
	if (value == nullptr)
		return true;
	if (function->constructor || IsVoid(returns))
		return discard(*value);
	if (result == nullptr)
		return fail(stmt.location, "a return outside a constexpr call");
	const syntax::Expr* e = WithoutParentheses(value);
	if (returns->is_reference())
		return bind(*value, e->facts != nullptr ? e->facts->conversion : nullptr, returns, result->place);
	if (ClassOf(returns) != nullptr)
	{
		if (result->target == nullptr)
			return fail(stmt.location, "a class result without its object");
		if (e->kind == syntax::ExprKind::BracedInit)
			return materialize(*e, *result->target);
		return initialize_from(*value, e->facts->conversion, *result->target);
	}
	ConstValue returned_value;
	if (e->kind == syntax::ExprKind::BracedInit)
	{
		if (!rvalue(*e, returned_value))
			return false;
	}
	else if (!operand(*value, returned_value))
		return false;
	if (!convert_scalar(returned_value, returns, stmt.location))
		return false;
	if (result->held != nullptr && returned_value.kind == ValueKind::Array &&
		returned_value.count <= (IsComplex(returns) ? 2 : returns->unqualified->bound))
	{
		// Its parts or lanes in the caller's storage (see invoke).
		for (uint32_t i = 0; i < returned_value.count; ++i)
			result->held[i] = returned_value.elements[i];
		returned_value.elements = result->held;
		returned_value.flags &= ~kSharedElements;
	}
	returned_value.flags &= ~kValueZeroed;
	result->value = returned_value;
	return true;
}

} // namespace sema
