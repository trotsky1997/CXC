#include "gpu_compile/native_program_facts.hpp"
#include "lower/function_lowering.h"
#include "sema/native_strict_scope.h"
#include "sema/native_expected_projection_plan.h"
#include "sema/analyzer.h"

#include <algorithm>

#include "sema/aggregates.h"
#include "sema/c_initializer.h"
#include "sema/conversions.h"
#include "sema/constant_values.h"

// Class objects of the non-polymorphic object model (12.1, 12.4, 12.6,
// 6.6p2, 6.7p2): construction by the constructor the analysis selected for
// each initialization, destruction when an automatic object's scope ends
// (and on every jump out of it), and constructor and destructor bodies with
// their subobject initializations and destructions.
namespace lower {

namespace {

const syntax::Expr* WithoutParentheses(const syntax::Expr* expr)
{
	while (expr->kind == syntax::ExprKind::Paren)
		expr = static_cast<const syntax::ParenExpr*>(expr)->inner;
	return expr;
}

// A user-provided special member (8.4.2p4).
bool UserProvided(const sema::FunctionEntity* function)
{
	return !function->implicit && !function->defaulted && !function->deleted;
}

// The braced-init-list of `{...}` or `= {...}`, else null.
const syntax::BracedInitList* BracedList(const syntax::Initializer& init)
{
	if (init.kind == syntax::InitializerKind::Braced ||
		(init.kind == syntax::InitializerKind::Assign && init.expression->kind == syntax::ExprKind::BracedInit))
		return static_cast<const syntax::BracedInitList*>(init.expression);
	return nullptr;
}

} // namespace

const sema::ClassEntity* FunctionLowering::object_class(const sema::Type* type)
{
	while (type->kind == sema::TypeKind::Array)
		type = type->element;
	return sema::ClassOf(type);
}

bool FunctionLowering::needs_destruction(const sema::Type* type)
{
	// 12.4p5: a class object (or array of them) whose destructor is not
	// trivial.
	if (type->is_reference())
		return false;
	const sema::ClassEntity* entity = object_class(type);
	if (entity == nullptr || entity->destructor == nullptr || entity->destructor->trivial)
		return false;
	// A union's implicit destructor destroys no variant member (12.4p8).
	return entity->key != TokenKind::KW_UNION || !entity->destructor->implicit;
}

// ------------------------------------------------------------ construction

void FunctionLowering::call_special(const sema::FunctionEntity* function, EntryVariant variant, lowir::Value object,
	const syntax::Slice<syntax::Expr*>& written, uint32_t location, bool elision)
{
	// A constructor or destructor call: the object's address, then the
	// arguments converted to the parameters. A trivial copy or move
	// constructor copies the source's bytes (12.8p16).
	const sema::ClassEntity* owner = function->owner != nullptr && function->owner->kind == sema::ScopeKind::Class
		? static_cast<const sema::ClassEntity*>(function->owner->entity)
		: nullptr;
	// A base subobject whose tail is not its own (see construct_base): a
	// storage copy writes its data only.
	const bool data_only = zero_data_only_;
	zero_data_only_ = false;
	if (elision && !data_only && variant == EntryVariant::Complete)
	{
		// 12.8p31 permits the conditional's selected prvalue to construct
		// the complete destination, including a nontrivial copy or move.
		materialize(*written[0], object, location);
		return;
	}
	if (written.size == 1 && elides_conversion(function, WithoutParentheses(written[0])->facts->conversion))
	{
		// A copy of a conversion function's class prvalue is that result.
		const syntax::Expr* e = WithoutParentheses(written[0]);
		call_conversion(*e, e->facts, e->facts->conversion->constructor, object);
		return;
	}
	const bool declared = declaring_;
	declaring_ = false;
	if (written.size == 1 && copies_storage(function) &&
		!conversion_function(WithoutParentheses(written[0])->facts->conversion))
	{
		// A trivial copy of a prvalue of the class (a conditional's) is the
		// prvalue constructing the object itself.
		const syntax::Expr* e = WithoutParentheses(written[0]);
		if (e->facts->category == sema::ValueCategory::PRValue && sema::ClassOf(e->facts->type) == owner)
		{
			materialize(*e, object, location);
			return;
		}
	}
	// A trivial copy transfers storage; empty objects still evaluate any
	// effects of their source expression.
	if (written.size == 1 && copies_storage(function) &&
		!conversion_function(WithoutParentheses(written[0])->facts->conversion))
	{
		// An empty class copies nothing: a source without side effects is
		// not evaluated (the course's form).
		if (owner->empty && side_effect_free(written[0], false, 0))
			return;
		const lowir::Value source = bind_reference(
			*written[0], function->type->canonical->params[0], ConversionContext::Argument);
		if (!owner->empty && data_only)
			copy_span(source, object, owner->nvsize, lowering_.alignment_of(owner->type, location));
		else if (!owner->empty)
			copy_object(owner->type, source, object, location);
		return;
	}
	// An implicit destruction's unwinding is lowered by its caller's
	// explicit regions (destroy_cleanups, the destructor epilogue): the
	// alive objects' region would destroy the object again.
	const bool throws = !function->destructor && call_may_throw(function);
	declared_construction_ = declared;
	note_call_arguments(function, written);
	begin_call(throws);
	declared_construction_ = false;
	const size_t base = arguments_.size();
	arguments_.push_back(object);
	const bool hidden = ProgramLowering::HiddenBaseParameters(function, variant);
	if (hidden && function->constructor && written.size != 0)
		hidden_base_vtt(location);
	if (function->constructor)
		arguments(written, function->type->canonical, function, location);
	if (hidden)
		hidden_base_arguments(base, location);
	lowering_.demand(function, variant);
	const lowir::Value callee = lowir::Value::symbol(lowering_.entry_symbol(function, variant));
	emit_call(lowir::Type::scalar(lowir::TypeKind::Void), callee, base, lowir::kNoId, throws, elision);
	end_call(throws);
}

bool FunctionLowering::elidable_source(const syntax::Expr& expr, const sema::FunctionEntity* constructor)
{
	// 12.8p31: a temporary of the object's own class (cv aside), not a
	// derived class's the copy slices.
	const syntax::Expr* e = WithoutParentheses(&expr);
	return constructor != nullptr && !copies_storage(constructor) && e->kind == syntax::ExprKind::Conditional &&
		e->facts->category == sema::ValueCategory::PRValue && constructor->copy_kind != sema::CopyKind::None &&
		sema::ClassOf(e->facts->type) == sema::ClassOf(constructor->owner->entity->type);
}

bool FunctionLowering::copies_storage(const sema::FunctionEntity* function)
{
	// A trivial copy or move constructor: its call is the source's bytes
	// (12.8p16, the README's direct value transfer).
	if (function->copy_kind != sema::CopyKind::CopyConstructor &&
		function->copy_kind != sema::CopyKind::MoveConstructor)
		return false;
	if (!function->trivial)
		return false;
	const sema::ClassEntity* owner = sema::ClassOf(function->owner->entity->type);
	if (owner->layout != sema::FactState::Done)
		lowering_.size_of(owner->type, 0);
	return !owner->contains_volatile;
}

void FunctionLowering::call_constructor(const sema::FunctionEntity* constructor, lowir::Value object,
	const syntax::Expr& argument, const sema::Conversion* conversion, uint32_t location, bool elision)
{
	// A constructor called with one expression whose binding to its first
	// parameter is `conversion` (a converting constructor's user-defined
	// conversion, 13.3.3.1.2, or a copy or move of an object of its class);
	// its other parameters take their default arguments.
	const sema::Type* signature = constructor->type->canonical;
	const sema::ClassEntity* owner = sema::ClassOf(constructor->owner->entity->type);
	if (elision && !zero_data_only_)
	{
		materialize(argument, object, location);
		return;
	}
	if (elides_conversion(constructor, conversion))
	{
		// A copy of a conversion function's class prvalue is that result.
		call_conversion(argument, WithoutParentheses(&argument)->facts, conversion->constructor, object);
		return;
	}
	// An explicit conversion function's result (13.3.1.4, CWG 899) is a
	// temporary the constructor is called with, even a trivial one.
	if (copies_storage(constructor) && !conversion_function(conversion))
	{
		const syntax::Expr* e = WithoutParentheses(&argument);
		if (e->facts->category == sema::ValueCategory::PRValue && sema::ClassOf(e->facts->type) == owner)
		{
			materialize(*e, object, location);
			return;
		}
		const lowir::Value source = bind_converted(
			argument, conversion, signature->params[0], ConversionContext::Argument, false);
		if (!owner->empty)
			copy_object(owner->type, source, object, location);
		return;
	}
	const bool throws = call_may_throw(constructor);
	begin_call(throws);
	const size_t base = arguments_.size();
	arguments_.push_back(object);
	// `C(...)` takes its operand through the ellipsis (13.3.3.1.3).
	push_converted(argument, signature->param_count != 0 ? signature->params[0] : nullptr, conversion);
	for (uint32_t i = 1; i < signature->param_count; ++i)
	{
		if (constructor->default_arguments == nullptr || constructor->default_arguments[i] == nullptr)
			throw LoweringError(location, "a constructor call without an argument for a parameter");
		push_default_argument(constructor, i, signature->params[i], location);
	}
	lowering_.demand(constructor, EntryVariant::Complete);
	const lowir::Value callee = lowir::Value::symbol(lowering_.entry_symbol(constructor, EntryVariant::Complete));
	emit_call(lowir::Type::scalar(lowir::TypeKind::Void), callee, base, lowir::kNoId, throws, elision);
	end_call(throws);
}

void FunctionLowering::construct_from(
	const sema::FunctionEntity* constructor, lowir::Value object, lowir::Value source, uint32_t location)
{
	// A constructor whose first parameter, a reference, binds the object at
	// `source` (its others take their default arguments); a trivial copy or
	// move is the source's bytes (12.8p16).
	const sema::Type* signature = constructor->type->canonical;
	const sema::ClassEntity* owner = sema::ClassOf(constructor->owner->entity->type);
	if (copies_storage(constructor))
	{
		if (!owner->empty)
			copy_object(owner->type, source, object, location);
		return;
	}
	const bool throws = call_may_throw(constructor);
	begin_call(throws);
	const size_t base = arguments_.size();
	arguments_.push_back(object);
	arguments_.push_back(source);
	for (uint32_t i = 1; i < signature->param_count; ++i)
	{
		if (constructor->default_arguments == nullptr || constructor->default_arguments[i] == nullptr)
			throw LoweringError(location, "a constructor call without an argument for a parameter");
		push_default_argument(constructor, i, signature->params[i], location);
	}
	lowering_.demand(constructor, EntryVariant::Complete);
	const lowir::Value callee = lowir::Value::symbol(lowering_.entry_symbol(constructor, EntryVariant::Complete));
	emit_call(lowir::Type::scalar(lowir::TypeKind::Void), callee, base, lowir::kNoId, throws);
	end_call(throws);
}

bool FunctionLowering::elides_conversion(const sema::FunctionEntity* constructor, const sema::Conversion* conversion)
{
	// A copy or move constructor whose argument is a conversion function's
	// result of its class by value: the course constructs the object by the
	// conversion function (12.8p31).
	if (!conversion_function(conversion) || conversion->constructor->is_explicit ||
		(constructor->copy_kind != sema::CopyKind::CopyConstructor &&
			constructor->copy_kind != sema::CopyKind::MoveConstructor))
		return false;
	const sema::Type* returned = conversion->constructor->type->canonical->element;
	return !returned->is_reference() && returned->unqualified == constructor->owner->entity->type;
}

void FunctionLowering::initialize_from(
	const syntax::Expr& expr, const sema::Conversion* conversion, lowir::Value object, uint32_t location)
{
	if (conversion != nullptr && conversion->constructor != nullptr && conversion->constructor->constructor &&
		conversion->constructor->is_consteval)
	{
		const sema::ConstValue* value = lowering_.immediate_conversion(expr);
		if (value == nullptr)
			throw LoweringError(location, "an immediate constructor conversion without a constant result");
		Place source = Place();
		source.storage = lowir::Value::symbol(lowering_.constant_temporary(value, location));
		copy_object(value->type, address_of(source), object, location);
		return;
	}
	if (conversion_function(conversion))
	{
		// A conversion function's prvalue of the class initializes the
		// object itself (12.8p31); another result (a reference's glvalue, a
		// derived class prvalue in a temporary) is the argument of the
		// constructor the analysis recorded as the second step (8.5p16).
		const sema::FunctionEntity* function = conversion->constructor;
		const sema::Conversion* after = conversion->after;
		const sema::FunctionEntity* constructor = after != nullptr ? after->constructor : nullptr;
		if (constructor == nullptr)
		{
			call_conversion(expr, WithoutParentheses(&expr)->facts, function, object);
			return;
		}
		const sema::Type* returned = function->type->canonical->element;
		const lowir::Value result = returned->is_reference()
			? call_conversion(expr, WithoutParentheses(&expr)->facts, function, lowir::Value()).value
			: conversion_temporary(expr, function, false);
		const sema::Type* parameter = constructor->type->canonical->params[0];
		// A derived class result's temporary is addressed again for its
		// base subobject (the course's form).
		const lowir::Value source = after->argument != nullptr &&
				after->argument->second == sema::ValueConversion::DerivedToBase
			? to_base(returned->is_reference() ? result : slot_address_again(result),
				  sema::ClassOf(returned->is_reference() ? returned->element : returned),
				  sema::ClassOf(parameter->element), location)
			: result;
		construct_from(constructor, object, source, location);
		return;
	}
	// A class object copy-initialized from an expression (8.5p16) as its
	// recorded conversion says: by the constructor it selected (a
	// converting, copy or move constructor), else as the class prvalue
	// that constructs the object in place (12.8p31).
	const syntax::Expr* e = WithoutParentheses(&expr);
	if (conversion != nullptr && conversion->constructor != nullptr)
	{
		// `{}` value-initializing an aggregate by its implicit default
		// constructor is its aggregate initialization (see
		// materialize_prvalue), by the helper where it takes the list.
		const sema::ClassEntity* entity = sema::ClassOf(conversion->constructor->owner->entity->type);
		uint32_t count = 0;
		if (e->kind == syntax::ExprKind::BracedInit &&
			static_cast<const syntax::BracedInitList*>(e)->elements.empty() && conversion->constructor->implicit &&
			conversion->constructor->constructor && sema::IsAggregateClass(entity) &&
			helper_shape(entity, static_cast<const syntax::BracedInitList*>(e), count))
		{
			uint32_t next = 0;
			aggregate_helper_call(
				entity, count, object, static_cast<const syntax::BracedInitList*>(e), next, location, 0);
			return;
		}
		call_constructor(conversion->constructor, object, expr, conversion->argument, location,
			elidable_source(expr, conversion->constructor));
		return;
	}
	if (e->facts->category != sema::ValueCategory::PRValue)
	{
		if ((e->facts->type->cv & sema::kAtomic) != 0 && lowering_.analyzer_->c_source())
		{
			// Pass and return a C atomic record by taking one unqualified snapshot.
			const RValue value = load_glvalue(*e);
			Place target = {};
			target.storage = object;
			store(value.type, value, target);
			return;
		}
		// A glvalue whose copy the analysis left to the object's bytes.
		const sema::ClassEntity* target = sema::ClassOf(
			conversion != nullptr && conversion->result != nullptr ? conversion->result : e->facts->type);
		const bool c_source = lowering_.analyzer_->c_source();
		const lowir::Value storage = address(*e);
		const lowir::Value source = c_source ? storage
											 : to_base(storage, sema::ClassOf(e->facts->type), target, location);
		if ((e->facts->type->cv & sema::kVolatile) != 0 && c_source)
			copy_volatile_record(e->facts->type, source, object, true, false, location);
		else if (!target->empty)
			copy_object(target->type, source, object, location);
		return;
	}
	materialize(*e, object, location);
}

void FunctionLowering::construct(const sema::Type* type, lowir::Value object, const syntax::Initializer* init,
	const sema::FunctionEntity* constructor, EntryVariant variant, uint32_t location)
{
	// 8.5p16 for a class object at `object` (its address already computed):
	// default-initialization runs a default constructor that is not
	// trivial; an initializer runs the constructor the analysis selected
	// with its arguments, value-initializes (`()` and `{}`), initializes an
	// aggregate member by member, or lets a class prvalue initialize the
	// object itself.
	if (variant == EntryVariant::Base && constructor != nullptr && constructor->inherits_virtual)
	{
		forward_parameters(constructor, object, location);
		return;
	}
	const syntax::Slice<syntax::Expr*> none = syntax::Slice<syntax::Expr*>();
	if (init == nullptr)
	{
		if (constructor != nullptr && !constructor->trivial)
			call_special(constructor, variant, object, none, location);
		return;
	}
	const syntax::BracedInitList* list = BracedList(*init);
	if ((type->cv & sema::kAtomic) != 0 && type->kind == sema::TypeKind::Class && lowering_.analyzer_->c_source() &&
		sema::CInitializerOf(list) == nullptr)
		initialize_c_atomic_padding(type, AddressPath{ AddressPath::Root::Value, object, path_steps_.size() });
	if (list != nullptr)
	{
		if (list->result_source != nullptr)
		{
			materialize(*list->result_source, object, location);
			return;
		}
		if (constructor == nullptr && list->facts != nullptr && list->facts->single_class_element)
		{
			materialize(*list->elements[0], object, location);
			return;
		}
		// 8.5.4p5: std::initializer_list's object, or an initializer-list
		// constructor's call with one.
		if (list->facts != nullptr && (list->facts->flags & sema::kInitializerList) != 0)
		{
			if (constructor == nullptr)
				initializer_list_object(*list, object, sema::ClassOf(list->facts->type), nullptr, false, location);
			else
				list_constructor_call(constructor, variant, object, *list, location);
			return;
		}
		if (constructor == nullptr && type->unqualified->kind == sema::TypeKind::Class)
		{
			const AddressPath path = AddressPath{ AddressPath::Root::Value, object, path_steps_.size() };
			aggregate_object(type, path, list, false, location);
		}
		else if (constructor == nullptr)
			initialize_object(type, object, *list, location);
		else if (list->elements.empty())
			value_initialize(type, object, constructor, variant, location);
		else
			call_special(constructor, variant, object, list->elements, location);
		return;
	}
	if (init->kind == syntax::InitializerKind::Parenthesized)
	{
		if (init->arguments.empty())
			value_initialize(type, object, constructor, variant, location);
		else if (constructor != nullptr)
			call_special(constructor, variant, object, init->arguments, location);
		else
		{
			const syntax::Expr& source = *init->arguments[0];
			const sema::Conversion* conversion = WithoutParentheses(&source)->facts->conversion;
			if (conversion_function(conversion))
				initialize_from(source, conversion, object, location);
			else
				materialize(source, object, location);
		}
		return;
	}
	if (constructor == nullptr)
	{
		const sema::Conversion* conversion = WithoutParentheses(init->expression)->facts->conversion;
		if ((type->cv & sema::kVolatile) != 0 && sema::ClassOf(type) != nullptr && lowering_.analyzer_->c_source())
		{
			const syntax::Expr& source = *WithoutParentheses(init->expression);
			const bool lvalue = source.facts->category == sema::ValueCategory::LValue;
			const bool atomic = lvalue && (source.facts->type->cv & sema::kAtomic) != 0;
			const lowir::Value value = lvalue && !atomic ? address(source) : temporary_object(source);
			copy_volatile_record(type, value, object,
				lvalue && !atomic && (source.facts->type->cv & sema::kVolatile) != 0, true, location);
		}
		else if (conversion_function(conversion))
			initialize_from(*init->expression, conversion, object, location);
		else
			materialize(*init->expression, object, location);
		return;
	}
	syntax::Slice<syntax::Expr*> single;
	single.data = const_cast<syntax::Expr**>(&init->expression);
	single.size = 1;
	call_special(constructor, variant, object, single, location, elidable_source(*init->expression, constructor));
}

namespace {

const syntax::Expr* CaptureInitializer(const syntax::Initializer& initializer)
{
	return initializer.kind == syntax::InitializerKind::Parenthesized ? initializer.arguments[0]
																	  : initializer.expression;
}

} // namespace

void FunctionLowering::closure_capture(const sema::Capture& capture, const Place& member, uint32_t location)
{
	const sema::Type* type = capture.member->type;
	if (capture.initializer != nullptr)
	{
		if (sema::ClassOf(type) == nullptr && BracedList(*capture.initializer) == nullptr)
			store(lowering_.storage_type(type),
				fit(operand(*CaptureInitializer(*capture.initializer), ConversionContext::Initialization), type),
				member);
		else
			construct(type, member.storage, capture.initializer, capture.constructor, EntryVariant::Complete, location);
		return;
	}
	Place source = Place();
	if (capture.entity != nullptr)
		source = variable_place(capture.entity, capture.entity->type, location);
	else
		source.storage = object_pointer_as(sema::ClassOf(type), location);
	if (capture.constructor != nullptr && type->kind != sema::TypeKind::Array)
		construct_from(capture.constructor, member.storage, address_of(source), location);
	else if (capture.constructor != nullptr && !copies_storage(capture.constructor))
		copy_array_elements(type, capture.constructor, member.storage, address_of(source), location);
	else if (sema::ClassOf(type) != nullptr || type->kind == sema::TypeKind::Array)
		copy_object(type, address_of(source), member.storage, location);
	else
		store(lowering_.storage_type(type), load(lowering_.storage_type(type), source), member);
}

void FunctionLowering::closure_object(const syntax::LambdaExpr& lambda, lowir::Value object, uint32_t location)
{
	// Each member in order: the captured `this`, then each captured
	// entity's address, or its copy (5.1.2p21: a class object's by its
	// constructor, an array's elements in increasing subscript order, as
	// its bytes when they are copied so), as the enclosing body names it (a
	// capture of an enclosing lambda's through that closure). 15.2p2: a
	// member a later member's copy may throw after is destroyed by that
	// copy's unwinding, in a region of its own (the course's form for a
	// local aggregate's members); the closure owns them once complete.
	const sema::ClosureFacts* facts = lowering_.graph().closure_facts(sema::ClassOf(lambda.facts->type));
	if (facts == nullptr)
		return;
	const lowir::Type pointer = program_.pointer_type();
	const uint32_t first = facts->this_member != nullptr ? 1 : 0;
	const bool copied_this = first != 0 && sema::ClassOf(facts->this_member->type) != nullptr;
	const sema::Capture this_capture{ nullptr, facts->this_member, facts->this_constructor, nullptr };
	const uint32_t count = facts->capture_count + first;
	// Whether a member's copy calls a constructor that may throw; the last
	// such member.
	const auto copy_throws = [this](const sema::Capture& capture) {
		if (capture.initializer != nullptr &&
			static_cast<const sema::VariableEntity*>(capture.entity)->throwing_initializer)
			return true;
		const sema::FunctionEntity* constructor = capture.constructor;
		const sema::Type* type = capture.member->type;
		return constructor != nullptr && !type->is_reference() && call_may_throw(constructor) &&
			!copies_storage(constructor);
	};
	uint32_t last_throwing = 0;
	for (uint32_t i = first; i < count; ++i)
	{
		if (copy_throws(facts->captures[i - first]))
			last_throwing = i;
	}
	const bool tracking = !static_initializer_;
	const size_t members = cleanups_.size();
	bool tracked = false, pending = false;
	for (uint32_t i = 0; i < count; ++i)
	{
		const bool is_this = i < first;
		const sema::Capture* capture = is_this ? (copied_this ? &this_capture : nullptr) : &facts->captures[i - first];
		const uint64_t offset = lowering_.member_offset(is_this ? facts->this_member : capture->member, location);
		Place member = Place();
		member.storage = offset == 0 ? object : field_address(object, offset);
		const sema::Type* type = capture != nullptr ? capture->member->type : nullptr;
		if (pending && capture != nullptr && copy_throws(*capture))
		{
			closure_member_region();
			pending = false;
		}
		if (type != nullptr && !type->is_reference())
		{
			closure_capture(*capture, member, location);
			if (tracking && i < last_throwing && needs_destruction(type))
			{
				cleanups_.push_back(Cleanup{ member.storage, type, nullptr, lowir::kNoId, lowir::kNoId, lowir::kNoId,
					false, false, lowir::kNoId, false, 0, 0, 0, true });
				tracked = pending = true;
			}
			continue;
		}
		RValue value;
		value.type = pointer;
		value.value = is_this ? object_pointer_as(sema::ClassOf(facts->this_member->type->element), location)
			: capture->initializer != nullptr
			? bind_reference(*reference_initializer(CaptureInitializer(*capture->initializer)), type,
				  ConversionContext::Initialization)
			: address_of(variable_place(capture->entity, capture->entity->type, location));
		store(pointer, value, member);
	}
	if (!tracked)
		return;
	// The members leave the chain (temporaries the copies' default
	// arguments made stay until the full-expression ends, their chain
	// blocks made again).
	close_region();
	size_t kept = members;
	bool below = false;
	for (size_t i = members; i < cleanups_.size(); ++i)
	{
		if (cleanups_[i].member)
		{
			below = true;
			continue;
		}
		Cleanup cleanup = cleanups_[i];
		if (below)
		{
			cleanup.unwind = cleanup.shared_return = cleanup.conditional = lowir::kNoId;
			cleanup.eh_marked = cleanup.eh_unmarked = 0;
		}
		cleanups_[kept++] = cleanup;
	}
	cleanups_.resize(kept);
}

void FunctionLowering::closure_member_region()
{
	// The region a closure member's copy may throw in once members to
	// destroy were made: it opens here (not where the construction or the
	// segment began), its handler destroying them first.
	close_region();
	eager_pending_ = false;
	const bool construction = construction_;
	construction_ = false;
	open_region(false, true);
	construction_ = construction;
}

void FunctionLowering::initialize_array_copy(const sema::Type* type, const Place& place,
	const syntax::Initializer& init, const sema::FunctionEntity* constructor, uint32_t location)
{
	const syntax::Expr& expression = syntax::ArrayCopySource(init);
	const lowir::Value destination = address_of(place);
	if (expression.facts->category == sema::ValueCategory::PRValue)
	{
		materialize_prvalue(expression, destination, location);
		return;
	}
	const lowir::Value source = address(expression);
	const sema::Type* from = expression.facts->type;
	const sema::Type* element = type;
	while (element->kind == sema::TypeKind::Array)
	{
		from = from->element;
		element = element->element;
	}
	if (constructor == nullptr && ((from->cv | element->cv) & (sema::kVolatile | sema::kAtomic)) == 0)
		copy_object(type, source, destination, location);
	else
		copy_array_elements(type, constructor, destination, source, location, from, init.array_element);
}

void FunctionLowering::copy_array_elements(const sema::Type* type, const sema::FunctionEntity* constructor,
	lowir::Value destination, lowir::Value source, uint32_t location, const sema::Type* source_type,
	const syntax::Expr* array_element)
{
	// Copy elements in increasing subscript order, as one sequence for
	// multidimensional arrays. A constructor that throws destroys
	// the elements before it, last first (15.2p2), as construct_elements
	// does: each element after the first in a region of its own (eight or
	// fewer), else a loop over an index slot whose handler destroys the
	// elements before the index.
	const sema::Type* element = type;
	uint64_t count = 1;
	while (element->kind == sema::TypeKind::Array)
	{
		count *= element->bound;
		element = element->element;
	}
	const uint64_t size = lowering_.size_of(element, location);
	const uint32_t operand = static_cast<uint32_t>(locals_.size());
	if (array_element != nullptr)
	{
		const sema::ExprFacts* facts = array_element->facts;
		if ((facts->flags & sema::kUserConverted) != 0)
			facts = facts->original;
		local_index_.set(facts->entity, operand);
		locals_.emplace_back();
	}
	const auto copy = [&](lowir::Value to, lowir::Value from) {
		if (array_element != nullptr)
		{
			locals_[operand].address = from;
			call_constructor(constructor, to, *array_element, array_element->facts->conversion, location);
			return;
		}
		if (constructor != nullptr)
		{
			construct_from(constructor, to, from, location);
			return;
		}
		Place input = Place(), target = Place();
		input.storage = from;
		target.storage = to;
		qualify(input, source_type);
		qualify(target, element);
		const lowir::Type storage = lowering_.storage_type(element);
		store(storage, load(storage, input), target);
	};
	// An element's copy whose default arguments make temporaries ends them
	// with the element (begin_element_temporaries); a default argument that
	// may throw guards the elements too.
	bool throws = false;
	const bool defaults = element_temporaries(constructor, &throws);
	const bool temporaries = defaults || (array_element != nullptr && creates_temporaries(array_element));
	throws = throws || (array_element != nullptr && may_throw(array_element));
	const bool guarded = needs_destruction(element) && throws;
	if (temporaries && throws && count <= 8)
		before_throwing_call();
	// The element regions sit inside the region destroying the objects
	// alive (see enclose_element_region), which stays open across them:
	// no region opens or closes inside an element's, whose handler resumes
	// into it.
	size_t covered = SIZE_MAX;
	if (count <= 8)
	{
		for (uint64_t i = 0; i < count; ++i)
		{
			if (i == 0 || !guarded)
			{
				const ElementScope scope = begin_element_temporaries(temporaries, true);
				// (Operands emitted last first: see FunctionLowering::binary.)
				const lowir::Value from = element_address(source, i, size);
				copy(element_address(destination, i, size), from);
				end_element_temporaries(scope);
				continue;
			}
			enclose_element_region(covered);
			const lowir::BlockId dispatch = new_block(lowir::BlockKind::CallUnwindDispatch);
			const lowir::BlockId next = new_block(lowir::BlockKind::CallUnwindEnd);
			emit_marker(lowir::Opcode::EhCleanup, dispatch);
			++explicit_regions_;
			const ElementScope scope = begin_element_temporaries(temporaries);
			const lowir::Value from = element_address(source, i, size);
			copy(element_address(destination, i, size), from);
			end_element_temporaries(scope);
			--explicit_regions_;
			emit_marker(lowir::Opcode::EhEnd, lowir::kNoId);
			const bool segment = region_segment_;
			region_segment_ = segment && !region_open_;
			jump(next);
			place(dispatch);
			for (uint64_t j = i; j-- > 0;)
				destroy(element, element_address(destination, j, size), location);
			emit_resume();
			region_segment_ = segment;
			place(next);
		}
		return;
	}
	const lowir::Type i8 = lowir::Type::scalar(lowir::TypeKind::I8);
	const lowir::Type i64 = lowir::Type::scalar(lowir::TypeKind::I64);
	Place index_slot = Place();
	index_slot.storage = lowir::Value::slot(generated_slot(lowir::SlotKind::CopyArrayIndex, i64));
	store(i64, integer(i64, 0), index_slot);
	if (throws)
		before_throwing_call();
	// (The loop inside the region destroying the objects alive, open
	// across it, as the unrolled elements'.)
	const bool segment = region_segment_;
	if (guarded)
	{
		enclose_element_region(covered);
		region_segment_ = segment && !region_open_;
	}
	const lowir::BlockId condition = new_block(lowir::BlockKind::CopyArrayCond);
	const lowir::BlockId body = new_block(lowir::BlockKind::CopyArrayBody);
	const lowir::BlockId end = new_block(lowir::BlockKind::CopyArrayEnd);
	jump(condition);
	place(condition);
	const RValue current = load(i64, index_slot);
	branch(compare(lowir::ComparePredicate::Ult, i64, current, integer(i64, count)), body, end);
	place(body);
	lowir::BlockId cleanup = lowir::kNoId;
	if (guarded)
	{
		cleanup = new_block(lowir::BlockKind::CopyArrayCleanup);
		emit_marker(lowir::Opcode::EhCleanup, cleanup);
		++explicit_regions_;
	}
	const RValue offset = size != 1 ? binary(lowir::BinaryOp::Mul, i64, current, integer(i64, size)) : current;
	const ElementScope scope = begin_element_temporaries(temporaries);
	const lowir::Value from = index(i8, ir_model::IPK_ARRAY_ELEMENT, source, offset).value;
	copy(index(i8, ir_model::IPK_ARRAY_ELEMENT, destination, offset).value, from);
	end_element_temporaries(scope);
	if (guarded)
	{
		--explicit_regions_;
		emit_marker(lowir::Opcode::EhEnd, lowir::kNoId);
	}
	store(i64, binary(lowir::BinaryOp::Add, i64, current, integer(i64, 1)), index_slot);
	jump(condition);
	if (guarded)
	{
		const lowir::BlockId cleanup_body = new_block(lowir::BlockKind::ConstructorArrayCleanupBody);
		const lowir::BlockId resume = new_block(lowir::BlockKind::ConstructorArrayResume);
		place(cleanup);
		const RValue constructed = load(i64, index_slot);
		branch(compare(lowir::ComparePredicate::Ne, i64, constructed, integer(i64, 0)), cleanup_body, resume);
		place(cleanup_body);
		const RValue last = binary(lowir::BinaryOp::Sub, i64, constructed, integer(i64, 1));
		store(i64, last, index_slot);
		const RValue last_offset = size != 1 ? binary(lowir::BinaryOp::Mul, i64, last, integer(i64, size)) : last;
		destroy(element, index(i8, ir_model::IPK_ARRAY_ELEMENT, destination, last_offset).value, location);
		jump(cleanup);
		place(resume);
		emit_resume();
	}
	region_segment_ = segment;
	place(end);
}

void FunctionLowering::value_initialize(const sema::Type* type, lowir::Value object,
	const sema::FunctionEntity* constructor, EntryVariant variant, uint32_t location)
{
	// 8.5p7: a user-provided default constructor runs; otherwise the object
	// is zero-initialized (one span), then an implicit default constructor
	// that is not trivial runs.
	if (constructor != nullptr && UserProvided(constructor))
	{
		call_special(constructor, variant, object, syntax::Slice<syntax::Expr*>(), location);
		return;
	}
	zero_object(type, object, location);
	if (constructor != nullptr && !constructor->trivial)
		call_special(constructor, variant, object, syntax::Slice<syntax::Expr*>(), location);
}

namespace {

// An aggregate whose value-initialization is its zero-initialization: its
// class members (arrays' elements too) are such aggregates (none has a
// constructor, 8.5p7; a C++11 aggregate has no member initializers).
bool ZeroedByValue(const sema::ClassEntity* entity, unsigned depth)
{
	if (entity->members_initialized)
		return false;
	if (depth > 64)
		return false;
	for (const sema::BaseClass* base = entity->bases; base != nullptr; base = base->next)
	{
		const sema::ClassEntity* cls = static_cast<const sema::ClassEntity*>(base->base);
		if (!sema::IsAggregateClass(cls) || !ZeroedByValue(cls, depth + 1))
			return false;
	}
	for (const sema::DataMember* member = entity->members; member != nullptr; member = member->next)
	{
		const sema::Type* type = member->variable->type;
		while (type->kind == sema::TypeKind::Array)
			type = type->element;
		const sema::ClassEntity* cls = type->is_reference() ? nullptr : sema::ClassOf(type);
		if (cls != nullptr && (!sema::IsAggregateClass(cls) || !ZeroedByValue(cls, depth + 1)))
			return false;
	}
	return true;
}

} // namespace

void FunctionLowering::zero_object(const sema::Type* type, lowir::Value object, uint32_t location)
{
	// The size first: it lays the class out. A complete empty object's
	// byte is padding and is zero-initialized too (8.5p6). An overlapping
	// empty subobject must not overwrite another subobject's bytes.
	uint64_t size = lowering_.size_of(type, location);
	const sema::ClassEntity* entity = type->kind == sema::TypeKind::Array ? nullptr : sema::ClassOf(type);
	uint64_t alignment = lowering_.alignment_of(type, location);
	const bool data_only = entity != nullptr && zero_data_only_;
	if (data_only)
	{
		size = entity->nvsize;
		alignment = sema::NonVirtualAlignment(entity);
	}
	zero_data_only_ = false;
	if (entity != nullptr && entity->empty && overlapping_empty_)
		return;
	zero_bytes(object, size, alignment);
	// Pointers to data members zero-initialize to their null value (-1,
	// Itanium 2.3; 8.5p5).
	null_data_member_pointers(type, object, 0, !data_only);
}

void FunctionLowering::null_data_member_pointers(
	const sema::Type* type, lowir::Value object, uint64_t offset, bool complete)
{
	// The null value stored in each pointer to data member of a zeroed
	// object of `type` at `object` + `offset`: a class's in its non-virtual
	// bases, its members (a union's first, 8.5p5) and, for a complete
	// object, its virtual bases; an array's elements in a loop past four, so
	// the code stays proportional to the type, not the object.
	if (!lowering_.holds_data_member_pointer(type))
		return;
	type = type->canonical;
	const lowir::Type i64 = lowir::Type::scalar(lowir::TypeKind::I64);
	const lowir::Type i8 = lowir::Type::scalar(lowir::TypeKind::I8);
	const auto at = [&](uint64_t bytes) {
		return bytes == 0 ? object : index(i8, ir_model::IPK_NONE, object, integer(i64, bytes)).value;
	};
	if (type->kind == sema::TypeKind::Array)
	{
		const uint64_t size = lowering_.size_of(type->element, 0);
		if (type->bound <= 4)
		{
			for (uint64_t i = 0; i < type->bound; ++i)
				null_data_member_pointers(type->element, object, offset + i * size, true);
			return;
		}
		RValue elements;
		elements.value = at(offset);
		elements.type = program_.pointer_type();
		null_member_pointer_elements(elements, type->element, constant_value(i64, type->bound), 0);
		return;
	}
	if (type->unqualified->kind == sema::TypeKind::MemberPointer)
	{
		Place place = Place();
		place.storage = at(offset);
		const lowir::Type word = AbiWordType(program_.target);
		store(word, integer(word, static_cast<uint64_t>(lowering_.null_data_member())), place);
		return;
	}
	const sema::ClassEntity* cls = sema::ClassOf(type);
	lowering_.size_of(type, 0);
	for (const sema::BaseClass* edge = cls->bases; edge != nullptr; edge = edge->next)
	{
		if (!edge->is_virtual)
			null_data_member_pointers(
				static_cast<const sema::ClassEntity*>(edge->base)->type, object, offset + edge->offset, false);
	}
	for (const sema::DataMember* member = cls->members; member != nullptr; member = member->next)
	{
		if (!member->bit_field && !member->variable->type->is_reference())
			null_data_member_pointers(member->variable->type, object, offset + member->offset / 8, true);
		if (cls->key == TokenKind::KW_UNION)
			break;
	}
	for (uint32_t i = 0; complete && i < sema::VirtualBaseCount(cls); ++i)
	{
		const sema::BaseClass* edge = sema::VirtualBases(cls)[i].base;
		null_data_member_pointers(
			static_cast<const sema::ClassEntity*>(edge->base)->type, object, offset + edge->offset, false);
	}
}

void FunctionLowering::zero_bytes(lowir::Value object, uint64_t size, uint64_t alignment)
{
	if (size == 0)
		return;
	// Preliminary class-storage zeroing is one span, including union padding;
	// scalar initialization and subsequent volatile accesses remain separate.
	lowir::Instruction inst = lowir::make_instruction(
		lowir::Opcode::ZeroInit, lowir::Type::scalar(lowir::TypeKind::Void));
	inst.ops[0] = object;
	inst.immediate = static_cast<int64_t>(size);
	unsigned log2 = 0;
	while ((uint64_t(1) << log2) < alignment)
		++log2;
	inst.sub = static_cast<uint8_t>(log2);
	emit(inst);
}

void FunctionLowering::materialize(const syntax::Expr& expr, lowir::Value object, uint32_t location)
{
	// A class prvalue's own reference members' temporaries end with its
	// full-expression (not a local aggregate's, see local_object).
	const sema::Entity* saved = aggregate_extension_;
	aggregate_extension_ = nullptr;
	materialize_prvalue(expr, object, location);
	aggregate_extension_ = saved;
}

void FunctionLowering::materialize_extended(
	const syntax::Expr& expr, lowir::Value object, const sema::Entity* owner, bool persistent, uint32_t location)
{
	// A class prvalue whose object lives until `owner`'s scope ends (or the
	// program's, `persistent`): so do the temporaries its aggregate
	// reference members bind and its std::initializer_list members' arrays
	// (12.2p5, 8.5.4p6); none: as materialize.
	if (owner == nullptr && !persistent)
		return materialize(expr, object, location);
	const sema::Entity* saved = aggregate_extension_;
	const bool saved_static = static_object_;
	aggregate_extension_ = owner;
	static_object_ = owner == nullptr;
	materialize_prvalue(expr, object, location);
	aggregate_extension_ = saved;
	static_object_ = saved_static;
}

void FunctionLowering::materialize_prvalue(const syntax::Expr& expr, lowir::Value object, uint32_t location)
{
	// A class prvalue initializes the object it is materialized in (12.2,
	// 12.8p31): `T(args)`, `T{...}` and `T()` construct there.
	const syntax::Expr* e = WithoutParentheses(&expr);
	if (e->kind == syntax::ExprKind::Selection)
	{
		materialize_prvalue(*static_cast<const syntax::SelectionExpr&>(*e).selected, object, location);
		return;
	}
	if (e->kind == syntax::ExprKind::Coroutine)
		return materialize_prvalue(lower_coroutine_await(*e), object, location);
	const sema::ExprFacts* facts = e->facts;
	if (e->kind == syntax::ExprKind::Cast)
		if (const auto* plan = sema::CInitializerOf(e))
			return c_initialize(
				*plan, AddressPath{ AddressPath::Root::Value, object, path_steps_.size() }, facts->type->cv, location);
	if (lowering_.analyzer_->c_source() && sema::ClassOf(facts->type) != nullptr)
	{
		// C records initialize from their values, without a copy constructor.
		if (facts->category == sema::ValueCategory::LValue && (facts->type->cv & sema::kVolatile) != 0)
		{
			initialize_from(*e, facts->conversion, object, location);
			return;
		}
		if (facts->category == sema::ValueCategory::LValue || e->kind == syntax::ExprKind::Assign)
		{
			Place target = Place();
			target.storage = object;
			const RValue value = rvalue(*e);
			store(value.type, value, target);
			return;
		}
	}

	if (e->kind == syntax::ExprKind::Binary &&
		(facts->flags & (sema::kRewrittenComparison | sema::kUserConverted | sema::kImmediateValue)) ==
			sema::kRewrittenComparison)
	{
		materialize_prvalue(*facts->replacement, object, location);
		return;
	}
	if (e->kind == syntax::ExprKind::Binary &&
		static_cast<const syntax::BinaryExpr*>(e)->op == TokenKind::OP_SPACESHIP &&
		(facts->flags & (sema::kOperatorCall | sema::kUserConverted)) == 0)
	{
		materialize_comparison(static_cast<const syntax::BinaryExpr&>(*e), object);
		return;
	}
	const sema::FunctionEntity* constructor = facts != nullptr && facts->entity != nullptr &&
			facts->entity->kind == sema::EntityKind::Function
		? static_cast<const sema::FunctionEntity*>(facts->entity)
		: nullptr;
	const sema::Type* type = facts->type;
	if ((facts->flags & sema::kImmediateValue) != 0)
	{
		Place source = Place();
		source.storage = lowir::Value::symbol(lowering_.constant_temporary(immediate_result(*e), location));
		copy_object(type, address_of(source), object, location);
		return;
	}
	const syntax::BracedInitList* braced = e->kind == syntax::ExprKind::BracedInit
		? static_cast<const syntax::BracedInitList*>(e)
		: e->kind == syntax::ExprKind::FunctionalCast ? static_cast<const syntax::FunctionalCastExpr*>(e)->list()
													  : nullptr;
	if (braced != nullptr && type->kind == sema::TypeKind::Array)
	{
		Place array = Place();
		array.storage = object;
		aggregate_array_object(type, array, *braced, nullptr, location);
		return;
	}
	const sema::ClassEntity* entity = sema::ClassOf(type);
	uint32_t count = 0;
	const bool helper = braced != nullptr && (braced->facts == nullptr || !braced->facts->single_class_element) &&
		(constructor == nullptr || (braced->elements.empty() && constructor->implicit)) && entity != nullptr &&
		sema::IsAggregateClass(entity) && helper_shape(entity, braced, count);
	if (helper)
	{
		// An aggregate temporary by its class's initialization helper (the
		// course's form for an object at a computed address); `{}`'s value-
		// initialization by the implicit default constructor is the same as
		// its aggregate initialization (8.5.4p3 as CWG 1467 orders it).
		uint32_t next = 0;
		aggregate_helper_call(entity, count, object, braced, next, location, type->cv);
		return;
	}
	// `T{}` of another aggregate whose class members are such aggregates
	// too: its value-initialization zeroes the whole object (the course's
	// form for a temporary or result with members, and for a declared
	// object); a member with a constructor is initialized by it (8.5.1p7).
	if (braced != nullptr && braced->elements.empty() && entity != nullptr && (!entity->empty || declaring_) &&
		sema::IsAggregateClass(entity) && (constructor == nullptr || constructor->trivial) && ZeroedByValue(entity, 0))
	{
		zero_object(type, object, location);
		return;
	}
	// 5.1.2p14: a closure object's members hold its captures (a
	// captureless lambda's has nothing to initialize).
	if (e->kind == syntax::ExprKind::Lambda)
	{
		closure_object(static_cast<const syntax::LambdaExpr&>(*e), object, location);
		return;
	}
	if (e->kind == syntax::ExprKind::FunctionalCast)
	{
		const syntax::FunctionalCastExpr& cast = static_cast<const syntax::FunctionalCastExpr&>(*e);
		syntax::Initializer view = syntax::Initializer();
		if (cast.list() != nullptr)
		{
			view.kind = syntax::InitializerKind::Braced;
			view.expression = const_cast<syntax::BracedInitList*>(cast.list());
		}
		else
		{
			view.kind = syntax::InitializerKind::Parenthesized;
			view.arguments = cast.arguments;
		}
		view.location = cast.location;
		construct(type, object, &view, constructor, EntryVariant::Complete, location);
		return;
	}
	if (e->kind == syntax::ExprKind::BracedInit)
	{
		// A braced-init-list argument copy-list-initializes its parameter
		// (or a reference's temporary, 8.5.4p3).
		syntax::Initializer view = syntax::Initializer();
		view.kind = syntax::InitializerKind::Assign;
		view.expression = const_cast<syntax::Expr*>(e);
		view.location = e->location;
		construct(type, object, &view, constructor, EntryVariant::Complete, location);
		return;
	}
	if (e->kind == syntax::ExprKind::Cast)
	{
		// 5.2.9p4, 5.4p4: `(T)e` and `static_cast<T>(e)` are `T t(e);`.
		syntax::Expr* operand = static_cast<const syntax::CastExpr*>(e)->operand;
		syntax::Initializer view = syntax::Initializer();
		view.kind = syntax::InitializerKind::Parenthesized;
		view.arguments.data = &operand;
		view.arguments.size = 1;
		view.location = e->location;
		construct(type, object, &view, constructor, EntryVariant::Complete, location);
		return;
	}
	// An atomic builtin's class result (a __c11_atomic builtin's) is the
	// integer of its size: stored as the object's bytes.
	if (e->kind == syntax::ExprKind::Call && (facts->flags & sema::kIntrinsic) != 0)
	{
		const RValue bytes = intrinsic(static_cast<const syntax::CallExpr&>(*e));
		Place target = Place();
		target.storage = object;
		store(bytes.type, bytes, target);
		return;
	}
	// So are the class bytes read by __builtin_va_arg and __builtin_bit_cast.
	if (e->kind == syntax::ExprKind::BuiltinTrait &&
		(static_cast<const syntax::BuiltinTraitExpr*>(e)->trait == GnuTrait::VaArg ||
			static_cast<const syntax::BuiltinTraitExpr*>(e)->trait == GnuTrait::BitCast))
	{
		const RValue bytes = builtin_trait_value(static_cast<const syntax::BuiltinTraitExpr&>(*e));
		Place target = Place();
		target.storage = object;
		target.untyped = static_cast<const syntax::BuiltinTraitExpr*>(e)->trait == GnuTrait::BitCast;
		store(bytes.type, bytes, target);
		return;
	}
	if (e->kind == syntax::ExprKind::Call && static_cast<const syntax::CallExpr*>(e)->callee->facts == nullptr)
	{
		// `T(args)` whose type name the parser did not classify.
		syntax::Initializer view = syntax::Initializer();
		view.kind = syntax::InitializerKind::Parenthesized;
		view.arguments = static_cast<const syntax::CallExpr*>(e)->arguments;
		view.location = e->location;
		construct(type, object, &view, constructor, EntryVariant::Complete, location);
		return;
	}
	// 5.2.2p10, 12.2p1: a call's class result initializes the object.
	if (e->kind == syntax::ExprKind::Call)
	{
		call(static_cast<const syntax::CallExpr&>(*e), object);
		return;
	}
	if ((facts->flags & sema::kOperatorCall) != 0)
	{
		operator_call(*e, object);
		return;
	}
	// 2.14.8p1: so does a user-defined literal's literal operator call.
	if (e->kind == syntax::ExprKind::Literal && (facts->flags & sema::kUserLiteral) != 0)
	{
		literal(static_cast<const syntax::LiteralExpr&>(*e), object);
		return;
	}
	if (e->kind == syntax::ExprKind::Conditional)
	{
		// 5.16p6: the selected operand copy-initializes the object. Its
		// temporaries end with the full-expression, which may still copy
		// the object: guarded (5.16p1, 12.2p3).
		const syntax::ConditionalExpr& choice = static_cast<const syntax::ConditionalExpr&>(*e);
		const lowir::BlockId then_block = new_block(lowir::BlockKind::CondobjThen);
		const lowir::BlockId else_block = new_block(lowir::BlockKind::CondobjElse);
		const lowir::BlockId end = new_block(lowir::BlockKind::CondobjEnd);
		begin_guard_scope();
		branch(truth(*choice.condition), then_block, else_block);
		place(then_block);
		const uint32_t opened = regions_opened_;
		++guarded_branches_;
		conditional_operand(*choice.then_expr, object, location);
		--guarded_branches_;
		if (!terminated_)
			jump(end);
		place(else_block);
		// A tracked construction's region opens again at the second
		// operand's start, landing on the objects under the temporaries
		// (the course's form).
		const bool reopened = tracked_.active && tracked_.construction && full_expression_ && !region_open_ &&
			explicit_regions_ == 0 && regions_opened_ != opened;
		if (reopened)
		{
			const lowir::BlockId entry = eh_contexts_.empty() ? unwind_entry(tracked_.floor)
															  : region_landing(tracked_.floor);
			emit_marker(lowir::Opcode::EhTry, entry);
			region_open_ = true;
			region_depth_ = tracked_.floor;
			region_entry_ = entry;
			reopened_construction_ = true;
		}
		++guarded_branches_;
		conditional_operand(*choice.else_expr, object, location);
		--guarded_branches_;
		reopened_construction_ = false;
		if (!terminated_)
			jump(end);
		place(end);
		--guard_scopes_;
		return;
	}
	if (e->kind == syntax::ExprKind::Statement)
	{
		statement_expression(static_cast<const syntax::StatementExpr&>(*e), object);
		return;
	}
	if (e->kind == syntax::ExprKind::Binary && static_cast<const syntax::BinaryExpr*>(e)->op == TokenKind::OP_COMMA)
	{
		// 5.18p1: the right operand's prvalue after the left's effects.
		discard(*static_cast<const syntax::BinaryExpr*>(e)->left);
		materialize(*static_cast<const syntax::BinaryExpr*>(e)->right, object, location);
		return;
	}
	throw LoweringError(e->location, "a class prvalue outside the supported construction forms");
}

void FunctionLowering::conditional_operand(const syntax::Expr& operand_expr, lowir::Value object, uint32_t location)
{
	// A class conditional's selected operand initializing the object; a
	// throw-expression's initializes nothing (5.16p2).
	const syntax::Expr* e = WithoutParentheses(&operand_expr);
	if (e->kind == syntax::ExprKind::Throw)
	{
		discard(operand_expr);
		return;
	}
	// A std::initializer_list operand's object is made apart, its array
	// a temporary of the full-expression, then copied (the course's form).
	const syntax::BracedInitList* listed = list_object(operand_expr);
	const sema::Type* type = e->facts->type;
	if (listed != nullptr && sema::ClassOf(type) != nullptr && !listed->elements.empty())
	{
		if (tracked_.active && full_expression_ && !region_open_ && explicit_regions_ == 0)
			open_region(true, true);
		Place made = Place();
		made.storage = lowir::Value::slot(generated_slot(lowir::SlotKind::Argobj, lowering_.storage_type(type)));
		const lowir::Value address = address_of(made);
		initializer_list_object(*listed, address, sema::ClassOf(type), nullptr, false, location);
		copy_object(type, made.storage, object, location);
		return;
	}
	initialize_from(operand_expr, e->facts->conversion, object, location);
}

lowir::Value FunctionLowering::temporary_object(const syntax::Expr& expr, bool persistent, lowir::SlotKind kind)
{
	// 12.2p1: a temporary the prvalue initializes, destroyed when its
	// full-expression ends (12.2p3); a region opens for its construction.
	// A comma's left operand is evaluated before the temporary its right
	// operand makes (5.18p1; the course's form).
	const syntax::Expr* e = WithoutParentheses(&expr);
	if (e->kind == syntax::ExprKind::Binary &&
		(e->facts->flags & (sema::kRewrittenComparison | sema::kUserConverted | sema::kImmediateValue)) ==
			sema::kRewrittenComparison)
	{
		for (const syntax::Expr* path : persistent_path_)
			if (path == e)
			{
				persistent_path_.push_back(e->facts->replacement);
				break;
			}
		return temporary_object(*e->facts->replacement, persistent, kind);
	}
	if (e->kind == syntax::ExprKind::Selection)
		return temporary_object(*static_cast<const syntax::SelectionExpr&>(*e).selected, persistent, kind);
	if (e->kind == syntax::ExprKind::Binary && static_cast<const syntax::BinaryExpr*>(e)->op == TokenKind::OP_COMMA &&
		(e->facts->flags & sema::kOperatorCall) == 0)
	{
		// (A reference extending the comma's temporary extends its right
		// operand's.)
		const syntax::Expr* right = static_cast<const syntax::BinaryExpr*>(e)->right;
		for (size_t i = 0; i < persistent_path_.size(); ++i)
		{
			if (persistent_path_[i] == e)
			{
				persistent_path_.push_back(WithoutParentheses(right));
				break;
			}
		}
		discard(*static_cast<const syntax::BinaryExpr*>(e)->left);
		return temporary_object(*right, persistent, kind);
	}
	const sema::Type* type = e->facts->type;
	// 12.2p5: one a reference binds persists: a static reference's in a
	// global, a local one's until the reference's scope ends.
	bool extended = false;
	for (size_t i = 0; i < persistent_path_.size() && !extended; ++i)
		extended = persistent_path_[i] == e;
	const bool scoped = extended && scope_extension_ != nullptr;
	persistent = persistent || (extended && !scoped);
	// One whose destruction does nothing opens a pending region all the
	// same (the course's form); a conditional's, made in its branches, does
	// not unless it is destroyed (its region then opens at the
	// full-expression's start, before the condition).
	const bool destroyed = !persistent && destroyed_temporary(type);
	const bool branched = e->kind == syntax::ExprKind::Conditional;
	const sema::Entity* made = e->facts != nullptr ? e->facts->entity : nullptr;
	const bool zeroed = made == nullptr ||
		(made->kind == sema::EntityKind::Function && static_cast<const sema::FunctionEntity*>(made)->trivial);
	// A destroyed temporary's region opening with nothing alive opens at
	// the declaration's start, before the declared object's address.
	if (destroyed && branched && eager_pending_ && !region_open_ && declared_start_block_ == segment_block_ &&
		cleanups_.size() <= region_floor())
		segment_after_ = declared_start_after_;
	// A temporary a local reference extends, made with nothing alive: no
	// region for its construction; one opens once it is alive, covering
	// the reference's initialization (the course's staging).
	const bool staged = scoped && destroyed && !region_open_ && chain_empty() && full_expression_;
	if (staged)
		;
	// A call's result a local reference extends (its destruction doing
	// nothing) with objects alive: the region opens at the segment's start,
	// before its address (the course's form).
	else if (scoped && !destroyed && e->kind == syntax::ExprKind::Call && eager_pending_ && !region_open_ &&
		!cleanups_.empty() && full_expression_ && !tracked_.active && explicit_regions_ == 0 && guarded_branches_ == 0)
		open_region(true);
	else if (branched
			? destroyed && eager_pending_ && !region_open_ && guarded_branches_ == 0 && reopened_choices_ == 0
			: destroyed || (!persistent && eager_pending_ && guarded_branches_ == 0 && reopened_choices_ == 0))
		temporary_region(zeroed && e->kind == syntax::ExprKind::FunctionalCast, branched);
	Place place = Place();
	place.storage = temporary_storage(type, persistent, kind);
	const lowir::Value object = address_of(place);
	if (!persistent && !branched)
		region_event();
	// A std::initializer_list object a reference extends (or a static
	// one's) extends its array alike (8.5.4p6).
	const syntax::BracedInitList* list = extended || persistent ? list_object(expr) : nullptr;
	if (list != nullptr)
		initializer_list_object(
			*list, object, sema::ClassOf(type), scoped ? scope_extension_ : nullptr, persistent, expr.location);
	else if (extended && sema::IsSubaggregate(type))
		materialize_extended(expr, object, scoped ? scope_extension_ : nullptr, persistent, expr.location);
	else
		materialize(expr, object, expr.location);
	if (destroyed)
	{
		if (temporary_alive(object, type) && scoped)
		{
			extend_temporary(scope_extension_);
			// (A conditional's whose subobject the reference designates.)
			const bool subobject = extension_root_ == nullptr || WithoutParentheses(extension_root_) != e;
			if ((staged || (branched && subobject)) && !region_open_ && full_expression_)
			{
				eager_pending_ = false;
				open_region(false, true);
			}
		}
	}
	else if (persistent)
		persistent_alive(place.storage, type);
	// (A std::initializer_list object a local reference extends: its
	// region stays open across the reference's initialization.)
	else if (list == nullptr)
		temporary_done((list_object(expr) != nullptr && persistent_path_.empty()) || scoped);
	return object;
}

lowir::Value FunctionLowering::array_temporary(
	const syntax::FunctionalCastExpr& expr, bool persistent, lowir::SlotKind kind)
{
	return array_temporary(expr, *expr.braced, persistent, kind);
}

lowir::Value FunctionLowering::array_temporary(
	const syntax::Expr& expr, const syntax::BracedInitList& list, bool persistent, lowir::SlotKind kind)
{
	// `A{...}` naming an array type, a prvalue (5.2.3p3) used as a glvalue,
	// or a braced-init-list argument of a reference to an array (8.5.4p3):
	// converted to a pointer (4.2p1), bound to a reference (8.5.3p5) or
	// discarded, it is a temporary array its list initializes (8.5.4p3,
	// 12.2p1), its elements in order (8.5.4p4), destroyed when its
	// full-expression ends (12.2p3) unless a reference extends it (12.2p5)
	// as temporary_object's class temporaries.
	bool extended = false;
	for (size_t i = 0; i < persistent_path_.size() && !extended; ++i)
		extended = persistent_path_[i] == &expr;
	const bool scoped = extended && scope_extension_ != nullptr;
	return array_temporary(
		expr, list, expr.facts->type, persistent || (extended && !scoped), scoped ? scope_extension_ : nullptr, kind);
}

lowir::Value FunctionLowering::array_temporary(const syntax::Expr& expr, const syntax::BracedInitList& list,
	const sema::Type* type, bool persistent, const sema::Entity* owner, lowir::SlotKind kind)
{
	// The temporary array of `type` the list initializes: in a global
	// (`persistent`), alive until `owner`'s scope ends, or until its
	// full-expression ends.
	const bool scoped = owner != nullptr;
	const bool destroyed = !persistent && destroyed_temporary(type);
	if (destroyed || (!persistent && eager_pending_ && guarded_branches_ == 0 && reopened_choices_ == 0))
		temporary_region();
	Place place = Place();
	place.storage = temporary_storage(type, persistent, kind);
	if (persistent)
	{
		aggregate_array(
			type, AddressPath{ AddressPath::Root::Storage, place.storage, path_steps_.size() }, &list, expr.location);
		persistent_alive(place.storage, type);
		return address_of(place);
	}
	// Its address taken once, for its initialization and its use.
	const lowir::Value object = address_of(place);
	region_event();
	Place array = Place();
	array.storage = object;
	aggregate_array_object(type, array, list, nullptr, expr.location);
	if (!destroyed)
	{
		temporary_done();
		return object;
	}
	if (temporary_alive(object, type) && scoped)
		extend_temporary(owner);
	return object;
}

// ------------------------------------------------------------- destruction

lowir::Value FunctionLowering::slot_address_again(lowir::Value address)
{
	// A slot's address taken again (an address another instruction took
	// otherwise as it is).
	if (!address.is(lowir::ValueKind::Temp))
		return address;
	const lowir::FunctionBody& body = builder_.body();
	const lowir::InstId def = body.temps[address.index].def;
	if (def == lowir::kNoId || body.instructions[def].op != lowir::Opcode::Addr ||
		!body.instructions[def].ops[0].is(lowir::ValueKind::Slot))
		return address;
	Place place = Place();
	place.storage = body.instructions[def].ops[0];
	return address_of(place);
}

lowir::Value FunctionLowering::element_address(lowir::Value array, uint64_t element, uint64_t size)
{
	// An array element's address: its byte offset, scaled from the index
	// by a multiplication unless elements are bytes.
	const lowir::Type i64 = lowir::Type::scalar(lowir::TypeKind::I64);
	RValue offset = integer(i64, element);
	if (size != 1)
		offset = binary(lowir::BinaryOp::Mul, i64, offset, integer(i64, size));
	return index(lowir::Type::scalar(lowir::TypeKind::I8), ir_model::IPK_ARRAY_ELEMENT, array, offset).value;
}

void FunctionLowering::destroy(const sema::Type* type, lowir::Value object, uint32_t location, bool row)
{
	// 12.4p8: a class object's destructor; an array's elements in reverse
	// order of construction, a row's (an element of an enclosing array) at
	// their constant byte offsets in it.
	if (type->kind == sema::TypeKind::Array)
	{
		const sema::Type* element = type->element;
		const uint64_t size = lowering_.size_of(element, location);
		const lowir::Type i64 = lowir::Type::scalar(lowir::TypeKind::I64);
		for (uint64_t i = type->bound; i-- > 0;)
			destroy(element,
				row ? index(lowir::Type::scalar(lowir::TypeKind::I8), ir_model::IPK_ARRAY_ELEMENT, object,
						  integer(i64, i * size))
						  .value
					: element_address(object, i, size),
				location, true);
		return;
	}
	const sema::ClassEntity* entity = sema::ClassOf(type);
	if (entity == nullptr || entity->destructor == nullptr || entity->destructor->trivial)
		return;
	call_special(entity->destructor, EntryVariant::Complete, object, syntax::Slice<syntax::Expr*>(), location);
}

void FunctionLowering::destroy_local(const Cleanup& cleanup, lowir::BlockId below, bool unwinding)
{
	if (cleanup.restores_stack)
	{
		lowir::Instruction restore = lowir::make_instruction(lowir::Opcode::StackRestore, program_.pointer_type());
		restore.ops[0] = cleanup.storage;
		emit(restore);
		return;
	}
	// A static's initialization an exception leaves (Itanium 3.3.2).
	if (cleanup.aborts_guard)
	{
		guard_call(ProgramLowering::GuardCall::Abort, cleanup.storage.index);
		return;
	}
	// The object's address is taken again where its scope ends; a
	// destructor that may throw there runs in `below`'s region.
	const bool saved_destroying = destroying_;
	destroying_ = true;
	struct Restore
	{
		bool& flag;
		bool saved;
		~Restore() { flag = saved; }
	} restore{ destroying_, saved_destroying };
	// An automatic variable's destruction (not a temporary's, nor that of
	// one a reference or aggregate extends, whose owner is of another type)
	// demands a virtual destructor's entries together.
	const sema::ClassEntity* entity = object_class(cleanup.type);
	if (!cleanup.temporary && entity != nullptr && entity->destructor != nullptr && cleanup.variable != nullptr &&
		object_class(cleanup.variable->type) == entity)
		lowering_.demand_destruction(entity->destructor);
	Place place = Place();
	place.storage = cleanup.storage;
	const auto* callback = cleanup.scope_cleanup
		? lowering_.graph().scope_cleanup(static_cast<const sema::VariableEntity*>(cleanup.variable))
		: nullptr;
	lowir::BlockId done = lowir::kNoId;
	// 15.2p3: a destructor exiting by an exception during unwinding calls
	// std::terminate (15.5.1p1): such a destruction runs in a region of its
	// own whose handler does (a new-expression's storage is freed by a
	// deallocation function, which does not throw). The region encloses a
	// guarded temporary's test too.
	const bool terminates = unwinding && below == lowir::kNoId && cleanup.deallocator == nullptr &&
		(callback != nullptr ? call_may_throw(callback) : destructor_may_throw(cleanup.type));
	const lowir::BlockId guard = terminates ? cleanup_terminate(lexical_placing_) : lowir::kNoId;
	const bool region = below != lowir::kNoId || terminates;
	if (region)
		emit_marker(lowir::Opcode::EhTry, terminates ? guard : below);
	// (A tracked full-expression's region stays open across the test.)
	const bool segment = region_segment_;
	if (cleanup.guarded)
	{
		// A guarded temporary only if it was made: its flag cleared first.
		const lowir::Type u8 = lowir::Type::scalar(lowir::TypeKind::U8);
		Place flag = Place();
		flag.storage = lowir::Value::slot(cleanup.flag);
		const lowir::BlockId destroy_block = new_block(lowir::BlockKind::ConditionalTemporaryDestroy);
		done = new_block(lowir::BlockKind::ConditionalTemporaryDone);
		region_segment_ = segment && !tracked_.active;
		branch(load(u8, flag), destroy_block, done);
		this->place(destroy_block);
		store(u8, integer(u8, 0), flag);
	}
	if (callback != nullptr)
	{
		const size_t base = arguments_.size();
		lowir::SignatureId signature = lowir::kNoId;
		const lowir::Value callee = member_callee(callback, lowir::Value(), false, signature);
		if (lowering_.indirect_result(callback))
		{
			Place result{};
			result.storage = lowir::Value::slot(
				generated_slot(lowir::SlotKind::Tmpobj, lowering_.storage_type(callback->type->canonical->element)));
			arguments_.push_back(address_of(result));
		}
		arguments_.push_back(address_of(place));
		emit_call(result_type(callback), callee, base, signature, call_may_throw(callback));
	}
	else if (cleanup.deallocator != nullptr)
	{
		// A new-expression's storage (allocation): its deallocation
		// function, given a sized one's object size or a placement one's
		// further arguments again (5.3.4p20, 3.7.4.2p2).
		const RValue size = integer(lowir::Type::scalar(lowir::TypeKind::I64), lowering_.size_of(cleanup.type, 0));
		free_storage(cleanup.deallocator, cleanup.storage, size, 0, cleanup.saved_elements,
			lowering_.alignment_of(cleanup.type, 0));
	}
	else if (cleanup.counted)
	{
		// An array being made (aggregate_array_object): the elements its
		// slot counts, last first.
		const sema::Type* element = cleanup.type;
		while (element->kind == sema::TypeKind::Array)
			element = element->element;
		const uint64_t size = lowering_.size_of(element, 0);
		const lowir::Type i64 = lowir::Type::scalar(lowir::TypeKind::I64);
		Place count = Place();
		count.storage = lowir::Value::slot(cleanup.flag);
		const lowir::BlockId test = new_block(lowir::BlockKind::ConstructionArrayCleanup);
		const lowir::BlockId body = new_block(lowir::BlockKind::ConstructionArrayCleanupBody);
		const lowir::BlockId end = new_block(lowir::BlockKind::ConstructionArrayCleanupEnd);
		jump(test);
		this->place(test);
		const RValue made = load(i64, count);
		branch(compare(lowir::ComparePredicate::Ne, i64, made, integer(i64, 0)), body, end);
		this->place(body);
		const RValue last = binary(lowir::BinaryOp::Sub, i64, made, integer(i64, 1));
		store(i64, last, count);
		const RValue offset = size != 1 ? binary(lowir::BinaryOp::Mul, i64, last, integer(i64, size)) : last;
		destroy(element,
			index(lowir::Type::scalar(lowir::TypeKind::I8), ir_model::IPK_ARRAY_ELEMENT, address_of(place), offset)
				.value,
			0);
		jump(test);
		this->place(end);
	}
	else if (cleanup.saved_elements != 0 && cleanup.storage.is(lowir::ValueKind::Slot))
	{
		// A tracked list array's elements from its slot's address again.
		const lowir::Value base = address_of(place);
		const uint64_t size = lowering_.size_of(cleanup.type->element, 0);
		const lowir::Type i64 = lowir::Type::scalar(lowir::TypeKind::I64);
		for (uint64_t i = cleanup.type->bound; i-- > 0;)
			destroy(cleanup.type->element,
				index(
					lowir::Type::scalar(lowir::TypeKind::I8), ir_model::IPK_ARRAY_ELEMENT, base, integer(i64, i * size))
					.value,
				0);
	}
	else if (cleanup.saved_elements != 0)
	{
		for (uint64_t i = cleanup.type->bound; i-- > 0;)
			destroy(cleanup.type->element, element_values_[cleanup.saved_elements - 1 + i], 0);
	}
	else
		destroy_at(cleanup.type, place, 0, !unwinding);
	if (region && done == lowir::kNoId)
		emit_marker(lowir::Opcode::EhEnd, lowir::kNoId);
	if (done != lowir::kNoId)
	{
		jump(done);
		this->place(done);
		if (region)
			emit_marker(lowir::Opcode::EhEnd, lowir::kNoId);
		region_segment_ = segment;
	}
}

void FunctionLowering::destroy_at(const sema::Type* type, const Place& place, uint32_t location, bool guarded)
{
	// A named object's destruction takes its address again for each
	// element of an array (beyond eight, once for a loop).
	if (type->kind == sema::TypeKind::Array)
	{
		if (guarded && destructor_may_throw(type))
		{
			uint64_t count = 1;
			const sema::Type* element = type;
			for (; element->kind == sema::TypeKind::Array; element = element->element)
				count *= element->bound;
			destroy_elements_guarded(element, ArrayBase{ place, nullptr }, count, location);
			return;
		}
		const sema::Type* element = type->element;
		if (element->kind != sema::TypeKind::Array && type->bound > 8)
		{
			destroy_array_loop(element, address_of(place), type->bound, location);
			return;
		}
		// A multidimensional array row by row, each row's elements from
		// its address.
		const uint64_t size = lowering_.size_of(element, location);
		for (uint64_t i = type->bound; i-- > 0;)
			destroy(element, element_address(address_of(place), i, size), location, true);
		return;
	}
	destroy(type, address_of(place), location);
}

void FunctionLowering::destroy_cleanups(size_t depth, bool returning, size_t contexts)
{
	// 6.6p2: leaving scopes destroys their automatic objects in reverse
	// order of construction, and leaves the exception-handling contexts
	// above the first `contexts` where they began (their normal exits). The
	// unwinding blocks a destructor's region made follow the destructions.
	// The lexical landings' blocks wait for the next placement (the
	// course's form); a handler's throwing end's are placed here.
	bool placed = false;
	size_t context = eh_contexts_.size();
	for (size_t i = cleanups_.size();; --i)
	{
		for (; context > contexts && eh_contexts_[context - 1].floor >= i; --context)
		{
			const size_t pending = chain_blocks_.size();
			exit_context(context - 1);
			placed = placed || chain_blocks_.size() != pending;
		}
		if (i == depth)
			break;
		if (!returning || !cleanups_[i - 1].result)
			destroy_local(cleanups_[i - 1], lexical_handler(i - 1, context), false);
	}
	if (!placed)
		return;
	const lowir::BlockId next = new_block(lowir::BlockKind::CallUnwindEnd);
	jump(next);
	place_chain_blocks();
	place(next);
}

void FunctionLowering::leave_scope(size_t depth)
{
	if (!terminated_)
		destroy_cleanups(depth);
	cleanups_.resize(depth);
}

// ------------------------------------------------------- local class objects

namespace {
bool unexpected_same_value(lowir::Value a,lowir::Value b) {
    return a.kind==b.kind&&a.index==b.index;
}
const lowir::Instruction* unexpected_def(const lowir::FunctionBody& body,lowir::Value v,lowir::Type t,lowir::Opcode op) {
    if(!v.is(lowir::ValueKind::Temp)||v.index>=body.temps.size())return nullptr;
    const auto& tmp=body.temps[v.index];
    if(tmp.type!=t||tmp.def>=body.instructions.size())return nullptr;
    const auto& ins=body.instructions[tmp.def];
    return ins.op==op&&ins.result==v.index?&ins:nullptr;
}
bool unexpected_root(const lowir::FunctionBody& body,lowir::Value v,lowir::Value slot) {
    const auto* ins=unexpected_def(body,v,body.pointer_type(),lowir::Opcode::Addr);
    return ins&&slot.is(lowir::ValueKind::Slot)&&slot.index<body.slots.size()&&
        body.slots[slot.index].type==lowir::Type::object(16,3)&&unexpected_same_value(ins->ops[0],slot)&&
        !ins->flags&&!ins->extra_count&&ins->ops[1].kind==lowir::ValueKind::None&&ins->ops[2].kind==lowir::ValueKind::None;
}
const lowir::Instruction* unexpected_index(const lowir::FunctionBody& body,lowir::Value v,uint64_t offset) {
    const auto* i=unexpected_def(body,v,body.pointer_type(),lowir::Opcode::Index);
    if(!i||i->type!=lowir::Type::scalar(lowir::TypeKind::I8)||i->sub!=ir_model::IPK_FIELD||
       i->index_bounds()!=lowir::IndexBounds::InBounds||i->flags||i->extra_count||
       i->ops[2].kind!=lowir::ValueKind::None||!i->ops[1].is(lowir::ValueKind::Integer)||
       i->ops[1].index>=body.literals.size())return nullptr;
    const auto& lit=body.literals[i->ops[1].index];
    return !lit.high&&lit.low==offset?i:nullptr;
}
bool unexpected_region(const lowir::FunctionBody& body,lowir::Value leaf,lowir::Value slot,uint64_t off,bool nested) {
    const auto* i=unexpected_index(body,leaf,off);
    if(!i)return false;
    if(nested){i=unexpected_index(body,i->ops[0],0);if(!i)return false;}
    return unexpected_root(body,i->ops[0],slot);
}
}

// Exact source-enrolled ordinary local construction. Use the existing
// lifetime/cleanup path around this call; only the actual pure member
// value transfer replaces the selected local constructor call.
void FunctionLowering::lower_unexpected_local_copy(const sema::NativeStrictUnexpectedPlan& p,
        const sema::VariableEntity* variable,const Place& place,lowir::Value object,
        const syntax::Initializer* init,uint32_t loc) {
    const auto error=[&] {throw LoweringError(loc,"exact unexpected local fieldwise copy lacks recorded identity or width");};
    if(function_!=p.function||variable!=p.destination||lowering_.unexpected_copy_consumed_||
       !init||init->kind!=syntax::InitializerKind::Assign||!init->expression||
       WithoutParentheses(init->expression)!=p.initializer||
       !p.initializer||p.initializer->kind!=syntax::ExprKind::FunctionalCast||!p.initializer->facts||
       !p.constructor||p.initializer->facts->entity!=p.constructor||!p.source||!p.copy||!p.copy->trivial||
       p.copy->copy_kind!=sema::CopyKind::CopyConstructor||!p.parent||!p.parent->variable||
       !p.fields[0]||!p.fields[1]||!p.fields[0]->variable||!p.fields[1]->variable||static_local_||variable==returned_local_)error();
    const auto& cast=static_cast<const syntax::FunctionalCastExpr&>(*p.initializer);
    if(cast.arguments.size!=1||!p.argument||cast.arguments[0]!=p.argument||!p.argument->facts||
       p.argument->facts->entity!=p.source||cast.braced||cast.aggregate)error();
    const auto* owner=sema::ClassOf(variable->type);const auto* record=sema::ClassOf(p.source->type);
    if(!owner||!record||owner->layout!=sema::FactState::Done||record->layout!=sema::FactState::Done||
       owner->size!=16||record->size!=16||owner->alignment!=8||record->alignment!=8||
       owner->members!=p.parent||p.parent->next||p.parent->offset||
       record->members!=p.fields[0]||p.fields[0]->next!=p.fields[1]||p.fields[1]->next||
       p.fields[0]->offset||p.fields[1]->offset!=64)error();
    const auto* parent=static_cast<const sema::VariableEntity*>(p.parent->variable);
    const lowir::Type types[2]={lowir::Type::scalar(lowir::TypeKind::U8),lowir::Type::scalar(lowir::TypeKind::I64)};
    auto source_place=variable_place(p.source,p.source->type,loc);
    if(!source_place.storage.is(lowir::ValueKind::Slot)||!place.storage.is(lowir::ValueKind::Slot)||
       source_place.storage.index==place.storage.index||!unexpected_root(builder_.body(),object,place.storage))error();
    RValue values[2]={};
    // All source reads happen before either destination store.
    for(unsigned i=0;i<2;++i) {
        const auto* field=static_cast<const sema::VariableEntity*>(p.fields[i]->variable);
        if(!field||field->type->cv||lowering_.storage_type(field->type)!=types[i])error();
        const auto from=member_place(address_of(source_place),record,field,field->type,loc);
        if(from.is_atomic||from.is_volatile||from.bit_int_width||
           !unexpected_region(builder_.body(),from.storage,source_place.storage,i*8,false))error();
        values[i]=load(types[i],from);
        const auto* ld=unexpected_def(builder_.body(),values[i].value,types[i],lowir::Opcode::Load);
        if(!ld||ld->type!=types[i]||!unexpected_same_value(ld->ops[0],from.storage)||
           (ld->flags&~lowir::IF_TYPED)||ld->extra_count)error();
        ++lowering_.counters_.unexpected_fieldwise_loads;
    }
    for(unsigned i=0;i<2;++i) {
        const auto* field=static_cast<const sema::VariableEntity*>(p.fields[i]->variable);
        const auto root=i?address_of(place):object;
        const auto outer=member_place(root,owner,parent,parent->type,loc);
        const auto dest=member_place(address_of(outer),record,field,field->type,loc);
        if(dest.is_atomic||dest.is_volatile||dest.bit_int_width||
           !unexpected_region(builder_.body(),dest.storage,place.storage,i*8,true))error();
        const auto before=builder_.body().instructions.size();
        store_initializer(types[i],values[i],dest);
        const auto& body=builder_.body();
        if(body.instructions.size()!=before+1)error();
        const auto& st=body.instructions[before];
        if(st.op!=lowir::Opcode::Store||st.type!=types[i]||
           !unexpected_same_value(st.ops[0],values[i].value)||!unexpected_same_value(st.ops[1],dest.storage)||
           (st.flags&~lowir::IF_TYPED)||st.extra_count)error();
        ++lowering_.counters_.unexpected_fieldwise_stores;
    }
    lowering_.unexpected_copy_consumed_=true;
}

// Only the actual enrolled immediate value read is expanded. No
// glvalue/reference result is provided to any other lowering path.
RValue FunctionLowering::lower_unexpected_local_read(const sema::NativeStrictUnexpectedPlan& p,
        const syntax::Expr& e,unsigned i) {
    const auto error=[&] {throw LoweringError(e.location,"exact unexpected readonly local projection lacks recorded identity or width");};
    if(i>=2||function_!=p.function||!lowering_.unexpected_copy_consumed_||
       (lowering_.unexpected_getter_mask_&(1u<<i))||p.leaves[i]!=&e||e.kind!=syntax::ExprKind::Member||
       !e.facts||!p.getter||!p.destination||!p.parent||!p.parent->variable||!p.fields[i]||!p.fields[i]->variable||
       e.facts->entity!=p.fields[i]->variable)error();
    const auto& member=static_cast<const syntax::MemberExpr&>(e);
    const auto* call=WithoutParentheses(member.base);
    if(member.op!=TokenKind::OP_DOT||!call||call!=p.getter_calls[i]||call->kind!=syntax::ExprKind::Call||
       !call->facts||call->facts->entity!=p.getter||!(call->facts->flags&sema::kDirectCall))error();
    const auto& ce=static_cast<const syntax::CallExpr&>(*call);
    const auto* callee=WithoutParentheses(ce.callee);
    if(!ce.arguments.empty()||!callee||callee->kind!=syntax::ExprKind::Member)error();
    const auto& access=static_cast<const syntax::MemberExpr&>(*callee);
    const auto* actual_owner=WithoutParentheses(access.base);
    if(access.op!=TokenKind::OP_DOT||!actual_owner||actual_owner->kind!=syntax::ExprKind::Id||
       !actual_owner->facts||actual_owner->facts->entity!=p.destination)error();
    const auto* owner=sema::ClassOf(p.destination->type);
    const auto* parent=static_cast<const sema::VariableEntity*>(p.parent->variable);
    const auto* field=static_cast<const sema::VariableEntity*>(p.fields[i]->variable);
    const auto* record=sema::ClassOf(parent->type);
    auto root=variable_place(p.destination,p.destination->type,e.location);
    const auto* const_record=call->facts->type;
    const auto outer=member_place(address_of(root),owner,parent,const_record,e.location);
    const auto leaf=member_place(address_of(outer),record,field,e.facts->type,e.location);
    const auto type=lowir::Type::scalar(i?lowir::TypeKind::I64:lowir::TypeKind::U8);
    if(lowering_.storage_type(e.facts->type)!=type||leaf.is_atomic||leaf.is_volatile||leaf.bit_int_width||
       !unexpected_region(builder_.body(),leaf.storage,root.storage,i*8,true))error();
    auto value=load(type,leaf);
    const auto* ld=unexpected_def(builder_.body(),value.value,type,lowir::Opcode::Load);
    if(!ld||ld->type!=type||!unexpected_same_value(ld->ops[0],leaf.storage)||
       (ld->flags&~lowir::IF_TYPED)||ld->extra_count)error();
    lowering_.unexpected_getter_mask_|=uint8_t(1u<<i);
    ++lowering_.counters_.unexpected_fieldwise_getter_reads;
    return value;
}

// Exact guarded scalar value projection. Nothing here returns a reference,
// discharges a caller ABI fact or infers initialization from a declaration.
bool FunctionLowering::lower_expected_projection_read(const syntax::Expr& e,RValue& value) {
    const auto& plan=*lowering_.expected_projection_;
    unsigned i=0;while(i<plan.reads.size()&&plan.reads[i].leaf!=&e)++i;
    if(i==plan.reads.size())return false;
    const auto& p=plan.reads[i];
    const auto error=[&]{throw LoweringError(e.location,"exact expected guarded projection lacks recorded identity or width");};
    if(function_!=p.function||(lowering_.expected_projection_mask_&(1u<<i))||!p.owner||!p.storage||
        !p.active||!p.getter||!p.callee||!e.facts||!e.facts->conversion)error();
    const auto* leaf=p.nested?p.nested:p.active;const auto* conversion=e.facts->conversion;
    if(e.facts->category!=sema::ValueCategory::LValue||!e.facts->type||!e.facts->type->unqualified||
       !leaf->type||!conversion->target||!conversion->result||conversion->form!=sema::ConversionForm::Standard||
       conversion->rank!=sema::ConversionRank::Exact||conversion->constructor||conversion->argument||
       conversion->after||conversion->ambiguous||conversion->second!=sema::ValueConversion::None||
       e.facts->type->unqualified->canonical!=leaf->type->canonical||
       conversion->first!=sema::LvalueTransform::LvalueToRvalue||
       conversion->target->canonical!=leaf->type->canonical||conversion->result->canonical!=leaf->type->canonical)error();
    // Verify selected actual receiver/call and final scalar leaf again
    // before the normal reference-return path would lower it.
    if(p.nested) {
        if(e.kind!=syntax::ExprKind::Member||e.facts->entity!=p.nested)error();
        const auto& m=static_cast<const syntax::MemberExpr&>(e);
        if(m.op!=TokenKind::OP_DOT||!m.base||m.base->kind!=syntax::ExprKind::Call||!m.base->facts||
           m.base->facts->entity!=p.getter||!(m.base->facts->flags&sema::kDirectCall))error();
        const auto& call=static_cast<const syntax::CallExpr&>(*m.base);
        if(!call.arguments.empty()||!call.callee||call.callee->kind!=syntax::ExprKind::Member)error();
        const auto& method=static_cast<const syntax::MemberExpr&>(*call.callee);
        if(method.op!=TokenKind::OP_DOT||!method.base||!method.base->facts||
           method.base->kind!=syntax::ExprKind::Id||method.base->facts->entity!=p.owner)error();
    }else {
        if(e.kind!=syntax::ExprKind::Unary||e.facts->entity!=p.getter||
           !(e.facts->flags&sema::kOperatorCall)||!(e.facts->flags&sema::kDirectCall))error();
        const auto& deref=static_cast<const syntax::UnaryExpr&>(e);
        if(deref.op!=TokenKind::OP_STAR||!deref.operand||deref.operand->kind!=syntax::ExprKind::Id||
           !deref.operand->facts||deref.operand->facts->entity!=p.owner)error();
    }
    const auto* owner=sema::ClassOf(p.owner->type);const auto* u=sema::ClassOf(p.storage->type);
    if(!owner||!u||!p.storage->data_member||!p.active->data_member||
       p.storage->data_member->offset||p.active->data_member->offset)error();
    auto root=variable_place(p.owner,p.owner->type,e.location);
    auto storage=member_place(address_of(root),owner,p.storage,p.storage->type,e.location);
    auto active=member_place(address_of(storage),u,p.active,p.active->type,e.location);
    auto place=active;uint64_t off=0;
    if(p.nested) {
        const auto* rec=sema::ClassOf(p.active->type);
        if(!rec||!p.nested->data_member||p.nested->data_member->ordinal>1)error();
        off=8*p.nested->data_member->ordinal;
        if(p.nested->data_member->offset!=off*8)error();
        place=member_place(address_of(active),rec,p.nested,e.facts->type,e.location);
    }
    const auto type=lowir::Type::scalar(p.nested&&!off?lowir::TypeKind::U8:lowir::TypeKind::I64);
    if(lowering_.storage_type(e.facts->type)!=type||place.is_atomic||place.is_volatile||place.bit_int_width)error();
    const auto& body=builder_.body();
    const auto* idx=unexpected_index(body,place.storage,off);
    if(p.nested&&idx)idx=unexpected_index(body,idx->ops[0],0);
    if(idx)idx=unexpected_index(body,idx->ops[0],0);
    const auto* addr=idx?unexpected_def(body,idx->ops[0],body.pointer_type(),lowir::Opcode::Addr):nullptr;
    if(!addr||!root.storage.is(lowir::ValueKind::Slot)||root.storage.index>=body.slots.size()||
       body.slots[root.storage.index].type!=lowir::Type::object(24,3)||
       !unexpected_same_value(addr->ops[0],root.storage)||addr->flags||addr->extra_count||
       addr->ops[1].kind!=lowir::ValueKind::None||addr->ops[2].kind!=lowir::ValueKind::None)error();
    value=load(type,place);
    const auto* ld=unexpected_def(body,value.value,type,lowir::Opcode::Load);
    // Union projection stays untyped; never manufacture an aliasing fact.
    if(!ld||ld->type!=type||!unexpected_same_value(ld->ops[0],place.storage)||ld->flags||ld->extra_count)error();
    if(lowering_.program_sites_) {
        auto& rows=lowering_.program_sites_->reads;
        if(rows.size()>=6)error();
        rows.push_back({lowering_.existing_function_symbol(function_),
            lowering_.existing_function_symbol(p.callee),root.storage.index,
            lowering_.debug_location(e.location),
            {static_cast<lowir::InstId>(ld-body.instructions.data()),off,
             unsigned(p.nested&&!off?1:8),unsigned(p.nested?3:2)}});
        // Only actual selected metadata; missing evidence remains missing.
        if(p.boolean_getter&&p.tag&&p.tag->data_member&&p.tag->data_member->offset==128&&
            p.guard_bit<=1&&lowering_.storage_type(p.tag->type)==lowir::Type::scalar(lowir::TypeKind::U8)) {
            rows.back().boolean_getter=lowering_.existing_function_symbol(p.boolean_getter);
            rows.back().guard_bit=p.guard_bit;
        }
    }
    lowering_.expected_projection_mask_|=uint8_t(1u<<i);
    ++lowering_.counters_.expected_projection_reads;
    return true;
}

// Only the exact already-verified source Return, within its existing
// class-return full-expression and cleanup path. Existing exclusive ABI
// destination is checked from the actual lowered definition, not invented.
bool FunctionLowering::lower_expected_provider_return(const syntax::ValueStmt& stmt,
        const sema::ClassEntity* returned,lowir::Value destination) {
    const auto& plan=*lowering_.expected_provider_;
    unsigned n=0;while(n<plan.returns.size()&&plan.returns[n].statement!=&stmt)++n;
    if(n==plan.returns.size())return false;
    const auto& p=plan.returns[n];
    const auto error=[&]{throw LoweringError(stmt.location,"exact expected provider return lacks recorded destination or field proof");};
    if(function_!=p.function||returned!=p.result||(lowering_.expected_provider_mask_&(1u<<n))||
       !stmt.value||!stmt.value->facts||!stmt.value->facts->conversion||stmt.value->facts->conversion->constructor!=p.outer||
       !p.parameter||p.parameter->owner!=function_->scope||!p.value||!p.value->facts||
       p.value->facts->entity!=p.parameter||!p.storage||!p.active||!p.tag||!p.dtors[0]||!p.dtors[1]||!p.dtors[2]||
       lowering_.exceptions()||!result_type_.is_void()||!destination.is(lowir::ValueKind::Temp)||destination.index!=0)error();
    const auto symbol=lowering_.existing_function_symbol(function_);
    if(symbol>=program_.symbols.size()||program_.symbols[symbol].kind!=lowir::SymbolKind::FunctionDefinition||
       program_.symbols[symbol].detail>=program_.functions.size())error();
    const auto& definition=program_.functions[program_.symbols[symbol].detail];
    if(definition.signature>=program_.signatures.size())error();
    const auto& sig=program_.signatures[definition.signature];
    if(!sig.result.is_void()||sig.parameter_count!=2||sig.first_parameter>=program_.parameters.size()||
       sig.parameter_count>program_.parameters.size()-sig.first_parameter)error();
    const auto* args=program_.parameters_of(sig);
    const auto i64=lowir::Type::scalar(lowir::TypeKind::I64),u8=lowir::Type::scalar(lowir::TypeKind::U8);
    if(args[0].pass!=ir_model::PPM_INDIRECT_RESULT||args[0].alias!=ir_model::PALM_EXCLUSIVE_RESULT||
       args[0].type!=program_.pointer_type()||args[0].type.pointer_bytes()!=8||args[0].object_bytes!=24||
       args[1].pass!=ir_model::PPM_DIRECT||args[1].type!=i64||builder_.body().parameter_count!=2||
       builder_.body().temps.size()<2||builder_.body().temps[0].type!=args[0].type||
       builder_.body().temps[1].type!=i64||builder_.body().temps[0].def!=lowir::kNoId||
       builder_.body().temps[1].def!=lowir::kNoId)error();
    // Evaluate the sole scalar source as the normal, actual bound local
    // parameter object. For the aggregate braced operand, the enumerator
    // precedes the parameter read; neither has a side effect or materialized
    // ref. Outer and inner selected constructors/dtors were proved empty/
    // trivial, so the new value transfer need not copy intermediate padding.
    const auto first=builder_.body().instructions.size();
    const bool is_error=p.enumerator!=nullptr;
    RValue enum_value;
    if(is_error) {
        if(!p.kind||!p.index||!p.inner||!p.getter||!p.copy||!p.dtors[3]||!p.enumerator->facts||
           !p.enumerator->facts->entity||p.enumerator->facts->entity->kind!=sema::EntityKind::Enumerator)error();
        enum_value=operand(*p.enumerator,ConversionContext::MemberInitialization);
        if(enum_value.type!=u8||!enum_value.value.is(lowir::ValueKind::Integer)||
           enum_value.value.index>=builder_.body().literals.size())error();
        const auto& lit=builder_.body().literals[enum_value.value.index];
        if(lit.high||lit.low!=p.enumerator->facts->value||lit.low>255)error();
    }else if(p.kind||p.index||p.inner||p.getter||p.copy||p.dtors[3]||p.value!=stmt.value)error();
    auto source=variable_place(p.parameter,p.parameter->type,p.value->location);
    const auto& body=builder_.body();
    if(!source.storage.is(lowir::ValueKind::Slot)||source.storage.index>=body.slots.size()||
       body.slots[source.storage.index].type!=i64||source.is_atomic||source.is_volatile||source.bit_int_width)error();
    const auto scalar=load(i64,source);
    const auto* ld=unexpected_def(body,scalar.value,i64,lowir::Opcode::Load);
    if(!ld||ld->type!=i64||!unexpected_same_value(ld->ops[0],source.storage)||
       (ld->flags&~lowir::IF_TYPED)||ld->extra_count)error();
    const auto* uc=sema::ClassOf(p.storage->type);
    if(!uc||!p.storage->data_member||!p.active->data_member||!p.tag->data_member||
       p.storage->data_member->offset||p.active->data_member->offset||p.tag->data_member->offset!=128)error();
    const auto outer=member_place(destination,returned,p.storage,p.storage->type,stmt.location);
    const auto active=member_place(address_of(outer),uc,p.active,p.active->type,stmt.location);
    // Independently recheck the exact actually emitted field address and
    // Store width/operand/flags. No generic pointer arithmetic/byte copy.
    cxc::gpu_compile::NativeProgramProviderSite observed;
    if(lowering_.program_sites_) {
        observed.symbol=symbol;observed.parameter=source.storage.index;
        observed.source_temp=scalar.value.index;
        observed.location=lowering_.debug_location(stmt.location);observed.error=is_error;
        if(is_error)observed.enum_bits=p.enumerator->facts->value;
    }
    const auto put=[&](const Place& place,const RValue& value,lowir::Type t,uint64_t off,unsigned depth,bool tag) {
        if(value.type!=t||place.is_atomic||place.is_volatile||place.bit_int_width)error();
        const auto* i=unexpected_index(body,place.storage,off);
        for(unsigned k=1;k<depth&&i;++k)i=unexpected_index(body,i->ops[0],0);
        if(!i||!unexpected_same_value(i->ops[0],destination))error();
        store(t,value,place);
        const auto& ins=body.instructions.back();
        if(ins.op!=lowir::Opcode::Store||ins.type!=t||ins.result!=lowir::kNoId||ins.extra_count||
           (ins.flags&~(tag?lowir::IF_TYPED:0))||
           !unexpected_same_value(ins.ops[0],value.value)||!unexpected_same_value(ins.ops[1],place.storage)||
           ins.ops[2].kind!=lowir::ValueKind::None)error();
        if(lowering_.program_sites_) {
            if(observed.count>=observed.stores.size())error();
            observed.stores[observed.count++]={static_cast<lowir::InstId>(body.instructions.size()-1),
                off,unsigned(t==u8?1:8),depth};
        }
        ++lowering_.counters_.expected_provider_stores;
    };
    if(is_error) {
        const auto* rec=sema::ClassOf(p.active->type);
        if(!rec||!p.kind->data_member||!p.index->data_member||p.kind->data_member->offset||
           p.index->data_member->offset!=64||lowering_.storage_type(p.kind->type)!=u8||
           lowering_.storage_type(p.index->type)!=i64)error();
        const auto kind=member_place(address_of(active),rec,p.kind,p.kind->type,stmt.location);
        const auto index=member_place(address_of(active),rec,p.index,p.index->type,stmt.location);
        put(kind,enum_value,u8,0,3,false);
        put(index,scalar,i64,8,3,false);
    }else {
        if(lowering_.storage_type(p.active->type)!=i64)error();
        put(active,scalar,i64,0,2,false);
    }
    const auto tag=member_place(destination,returned,p.tag,p.tag->type,stmt.location);
    if(lowering_.storage_type(p.tag->type)!=u8)error();
    put(tag,integer(p.tag->type,is_error?0:1),u8,16,1,true);
    for(std::size_t i=first;i<body.instructions.size();++i)
        if(body.instructions[i].op==lowir::Opcode::Call||body.instructions[i].op==lowir::Opcode::CopyObject)error();
    if(lowering_.program_sites_) {
        auto& rows=lowering_.program_sites_->providers;
        if(rows.size()>=3)error();
        rows.push_back(observed);
    }
    lowering_.expected_provider_mask_|=uint8_t(1u<<n);
    ++lowering_.counters_.expected_provider_returns;
    return true;
}

void FunctionLowering::local_object(const sema::VariableEntity* variable, const Place& place,
	const syntax::Initializer* initializer, uint32_t location, const sema::Type* object_type,
	const StaticInitialization* initialization)
{
	// A class object (or array of them) of automatic storage: constructed
	// where declared, destroyed when its scope ends.
	const sema::Type* type = object_type != nullptr ? object_type : variable->type;
	if (variable->constructor != nullptr && variable->constructor->is_consteval)
	{
		const sema::ConstValue* value = lowering_.evaluated_value(variable);
		if (value == nullptr)
			throw LoweringError(location, "an immediate constructor without a constant result");
		Place source = Place();
		source.storage = lowir::Value::symbol(lowering_.constant_temporary(value, location));
		// Both addresses emit instructions. Allocate the destination temporary first.
		const lowir::Value dst = address_of(place);
		const lowir::Value src = address_of(source);
		copy_object(type, src, dst, location);
		return;
	}
	const syntax::Expr* array_source = initializer != nullptr && initializer->array_copy
		? &syntax::ArrayCopySource(*initializer)
		: nullptr;
	const syntax::BracedInitList* list = initializer != nullptr && array_source == nullptr ? BracedList(*initializer)
																						   : nullptr;
    const auto* parenthesized=initializer?initializer->parenthesized_aggregate:nullptr;
    if(parenthesized) {
        if(lowering_.object_slot_identities_||static_local_||variable->constructor||list||
           initializer->kind!=syntax::InitializerKind::Parenthesized||parenthesized->elements.data!=initializer->arguments.data||
           parenthesized->elements.size!=initializer->arguments.size)
            throw LoweringError(location,"parenthesized aggregate lacks ordinary finite local field plan");
        list=parenthesized;
    }
	// `T x = T{...}` of an aggregate: the list initializes x itself
	// (12.8p31), member by member as `T x = {...}` (the course's form).
	const syntax::Expr* source = array_source != nullptr ? WithoutParentheses(array_source)
		: initializer != nullptr && initializer->kind == syntax::InitializerKind::Assign
		? WithoutParentheses(initializer->expression)
		: nullptr;
	if (!static_local_ && variable->is_constexpr && source != nullptr && source->kind == syntax::ExprKind::Id &&
		source->facts != nullptr && source->facts->entity != nullptr &&
		source->facts->entity->kind == sema::EntityKind::Variable)
	{
		// A trivial constexpr copy can use the evaluated value of a static
		// constexpr member whose in-class initializer supplies no storage.
		const auto* origin = static_cast<const sema::VariableEntity*>(source->facts->entity);
		if (origin->is_static && origin->is_constexpr && !origin->defined && variable->constructor != nullptr &&
			copies_storage(variable->constructor) && !needs_destruction(type))
		{
			const sema::ConstValue* value = lowering_.evaluated_value(variable);
			const lowir::SymbolId symbol = value != nullptr ? lowering_.constant_temporary(value, location)
															: lowir::kNoId;
			if (symbol != lowir::kNoId)
			{
				if (terminated_)
					this->place(new_block(lowir::BlockKind::Unreachable));
				Place constant = Place();
				constant.storage = lowir::Value::symbol(symbol);
				const lowir::Value dst = address_of(place);
				const lowir::Value src = address_of(constant);
				copy_object(type, src, dst, location);
				return;
			}
		}
	}
	// `T x = e` of an aggregate T by a conversion function whose result is
	// no indirect class result: the course plans a staging object for the
	// converted value beside the variable, though the result initializes
	// the variable itself (12.8p31).
	const sema::Conversion* staged = source != nullptr && source->facts != nullptr ? source->facts->conversion
																				   : nullptr;
	if (conversion_function(staged) && type->kind != sema::TypeKind::Array &&
		sema::IsAggregateClass(sema::ClassOf(type)) && !lowering_.indirect_result(staged->constructor))
		generated_slot(lowir::SlotKind::Argobj, lowering_.storage_type(type));
	const syntax::BracedInitList* elided = type->kind != sema::TypeKind::Array && source != nullptr &&
			source->kind == syntax::ExprKind::FunctionalCast && source->facts->entity == nullptr &&
			source->facts->type->unqualified == type->unqualified && sema::IsAggregateClass(sema::ClassOf(type))
		? static_cast<const syntax::FunctionalCastExpr*>(source)->list()
		: nullptr;
	if (list == nullptr && elided != nullptr && !elided->elements.empty())
		list = elided;
	else
		elided = nullptr;
	// So does `std::initializer_list<E> x = std::initializer_list<E>{...}`'s.
	if (list == nullptr && variable->constructor == nullptr)
		list = elided_list(initializer, type);
	// An aggregate's initializer, or one that makes temporaries, is a
	// full-expression (a parenthesized list's arguments together, 1.9p10);
	// a constructor's call (or an array's) runs in a region when it may
	// throw.
	const syntax::Expr* single = array_source != nullptr ? array_source
		: initializer == nullptr || list != nullptr      ? list
		: initializer->kind == syntax::InitializerKind::Parenthesized
		? (initializer->arguments.size == 1 ? initializer->arguments[0] : nullptr)
		: initializer->expression;
	size_t first = cleanups_.size();
    const sema::NativeExpectedProjectionRead* lexical_site=nullptr;
    if(lowering_.program_sites_&&lowering_.expected_projection_)
        for(const auto& row:lowering_.expected_projection_->reads)if(row.owner==variable){lexical_site=&row;break;}
	bool region = false;
	// An object its constructor or a prvalue initializes: its address is
	// taken before its initializer's full-expression begins (the course's
	// form).
	const bool aggregate = list != nullptr && (list->facts == nullptr || !list->facts->single_class_element) &&
		(variable->constructor == nullptr || elided != nullptr);
	const bool moved = type->kind != sema::TypeKind::Array && source != nullptr &&
		source->kind == syntax::ExprKind::Cast && (source->facts->flags & sema::kReferenceCast) != 0 &&
		sema::ClassOf(source->facts->type) == sema::ClassOf(type) && variable->constructor != nullptr &&
		copies_storage(variable->constructor) && !sema::ClassOf(type)->empty;
	const bool constructed = type->kind != sema::TypeKind::Array && !aggregate && !moved;
	if (terminated_)
		this->place(new_block(lowir::BlockKind::Unreachable));
	const lowir::BlockId start_block = builder_.insertion_block();
	const lowir::InstId start_after = builder_.last_instruction(start_block);
	const lowir::Value object = constructed ? address_of(place) : lowir::Value::none();
	// The object's constructor is the full-expression's call (a declared
	// object's, 1.9p10). Its segment begins before the object's address
	// (where a region with nothing alive opens, the course's form).
	if (single != nullptr && (list != nullptr || creates_temporaries(single)))
	{
		const bool constructs = variable->constructor != nullptr && list == nullptr &&
			type->kind != sema::TypeKind::Array && !variable->constructor->trivial &&
			call_may_throw(variable->constructor);
		region = begin_full_expression(single, false, constructs);
		if (region && eager_pending_ && segment_block_ == start_block)
		{
			declared_start_block_ = start_block;
			declared_start_after_ = start_after;
		}
		// A tracked full-expression's flags are cleared before the object's
		// address.
		if (region && tracked_.active && tracked_.block == start_block && tracked_.first_reset == lowir::kNoId)
			tracked_.after = start_after;
	}
	else if (initializer != nullptr && initializer->kind == syntax::InitializerKind::Parenthesized)
	{
		bool temporaries = caller_destroys(variable->constructor);
		for (const syntax::Expr* argument : initializer->arguments)
			temporaries = temporaries || creates_temporaries(argument);
		region = temporaries && begin_initializer(initializer, variable->constructor);
	}
	else if (initializer != nullptr && caller_destroys(variable->constructor))
		region = begin_initializer(initializer, variable->constructor);
	if (!region)
		begin_construction(initializer);
	// 12.2p5: the temporaries its aggregate reference members are bound to
	// live as long as it (see bind_extended); a block-scope static's (or
	// thread_local's) in static storage, destroyed at exit after it (3.6.3,
	// as a namespace-scope static's and a static reference's are), not
	// with the block.
	const sema::Entity* saved_extension = aggregate_extension_;
	const bool saved_static_object = static_object_;
	aggregate_extension_ = list != nullptr && !parenthesized && !static_local_ ? variable : nullptr;
	struct DeclaredStart
	{
		lowir::BlockId& block;
		~DeclaredStart() { block = lowir::kNoId; }
	} declared_start{ declared_start_block_ };
	if (static_local_)
		static_object_ = true;
	if (type->kind == sema::TypeKind::Array)
		construct_array(type, place, initializer, variable, location);
	else if (list != nullptr && list->facts != nullptr && (list->facts->flags & sema::kInitializerList) != 0 &&
		variable->constructor == nullptr)
		initializer_list_object(
			*list, address_of(place), sema::ClassOf(type), static_local_ ? nullptr : variable, static_local_, location);
	else if (aggregate)
	{
		// 8.5.1: a class aggregate member by member from its root.
		const AddressPath path = AddressPath{ AddressPath::Root::Storage, place.storage, path_steps_.size() };
		aggregate_object(type, path, list, true, location);
	}
	else if (moved)
	{
		// `T x = static_cast<T&&>(y)` by a trivial copy: the object's value
		// read and stored (the course's form).
		const lowir::Type storage = lowering_.storage_type(type);
		store(storage, load(storage, glvalue(*source)), place);
	}
	else
	{
		declaring_ = true;
        if(lowering_.unexpected_plan_&&lowering_.unexpected_plan_->destination==variable)
            lower_unexpected_local_copy(*lowering_.unexpected_plan_,variable,place,object,initializer,location);
        else
		    construct(type, object, initializer, variable->constructor, EntryVariant::Complete, location);
		declaring_ = false;
	}
	aggregate_extension_ = saved_extension;
	static_object_ = saved_static_object;
	// A single object whose destructor has no effect is not destroyed (the
	// destructor stays defined). The returned local constructed in the
	// result's destination is the caller's once returned; unwinding and
	// the other exits from its scope destroy it (15.2p1, 6.6p2), a
	// temporary's destructor throwing at the initializer's end too.
	const bool result = variable == returned_local_;
	const bool inert = !static_local_ && needs_destruction(type) && type->kind != sema::TypeKind::Array &&
		lowering_.destructor_does_nothing(object_class(type));
	const bool destroyed = !static_local_ && needs_destruction(type) && !inert;
	const Cleanup made = Cleanup{ place.storage, type, variable, lowir::kNoId, lowir::kNoId, lowir::kNoId, false };
	// An aggregate whose members' landings destroyed members is destroyed
	// from its completed address when its temporaries' destruction
	// unwinds (the course's form, whatever their destructors).
	Cleanup completed = made;
	completed_landing_ = aggregate && completion_address_.kind != lowir::ValueKind::None;
	if (completed_landing_)
		completed.storage = completion_address_;
	completion_address_ = lowir::Value::none();
	// A class conditional's temporary result, the object made from it, is
	// destroyed in a region landing on the objects under it (the course's
	// form).
	const syntax::Expr* chosen = single != nullptr ? WithoutParentheses(single) : nullptr;
	if (region && chosen != nullptr && chosen->kind == syntax::ExprKind::Conditional && cleanups_.size() > first &&
		!tracked_.active && !region_open_ && explicit_regions_ == 0 && full_expression_ &&
		chosen->facts->category == sema::ValueCategory::PRValue && sema::ClassOf(chosen->facts->type) != nullptr)
	{
		const lowir::BlockId entry = eh_contexts_.empty() ? unwind_entry(first) : region_landing(first);
		emit_marker(lowir::Opcode::EhTry, entry);
		region_open_ = true;
		eager_pending_ = false;
		region_depth_ = first;
		region_entry_ = entry;
		++regions_opened_;
		open_serial_ = regions_opened_;
	}
	if (initialization != nullptr)
		complete_static_initialization(*initialization, first);
    const size_t observed_before=cleanups_.size();
	destroy_temporaries(first, true, destroyed ? &completed : nullptr);
	completed_landing_ = false;
	if (region)
		end_full_expression(region);
	else
		end_construction();
	if (static_local_)
		return;
	if (inert)
	{
		if (!result)
			lowering_.root_destructor(object_class(type)->destructor);
	}
	else if (destroyed)
	{
		cleanups_.push_back(made);
		cleanups_.back().result = result;
	}
    if(lexical_site) {
        // No actual cleanup or construction path is modified. Record only
        // the normal completion of this exact already-planned lexical local.
        const auto& p=*lexical_site;
        cxc::gpu_compile::NativeProgramLexicalLocal observed;
        observed.caller=lowering_.existing_function_symbol(function_);
        observed.callee=lowering_.existing_function_symbol(p.callee);
        observed.location=lowering_.debug_location(location);
        if(place.storage.is(lowir::ValueKind::Slot))observed.slot=place.storage.index;
        observed.start_block=start_block;observed.start_after=start_after;
        observed.end_block=builder_.insertion_block();observed.last=builder_.last_instruction(observed.end_block);
        observed.ordinal=p.lexical_ordinal;
        observed.cleanup_first=first;observed.cleanup_before=observed_before;observed.cleanup_after=cleanups_.size();
        observed.full_expression_region=region;observed.inert=inert;observed.destroyed=destroyed;observed.returned_local=result;
        observed.static_or_reference=static_local_||!sema::ClassOf(type);
        const auto* cls=sema::ClassOf(type);const auto* storage=p.storage?sema::ClassOf(p.storage->type):nullptr;
        const auto* record=storage&&storage->members&&storage->members->next&&storage->members->next->variable?
            sema::ClassOf(storage->members->next->variable->type):nullptr;
        const sema::ClassEntity* classes[]={cls,storage,record};
        for(unsigned i=0;i<3;++i) {
            const auto* c=classes[i];const auto* d=p.lexical_dtors[i];
            if(c&&c->complete&&d&&c->destructor==d&&d->owner==c->scope&&d->destructor&&d->defined&&d->trivial&&
                !d->deleted&&!d->is_virtual&&d->nothrow) {
                ++observed.destructor_checks;observed.destructor_symbols[i]=lowering_.existing_function_symbol(d);
            }
        }
        observed.source_identity=p.function==function_&&p.owner==variable&&p.lexical_scope&&
            variable->owner==p.lexical_scope&&p.lexical_scope->kind==sema::ScopeKind::Block&&
            p.lexical_scope->parent==function_->scope&&p.lexical_scope->guarded&&!p.lexical_scope->entity&&
            !p.lexical_scope->selection_init&&p.lexical_initializer&&single==p.lexical_initializer&&
            initializer&&initializer->kind==syntax::InitializerKind::Assign&&!variable->constructor&&
            single&&single->facts&&single->facts->entity==p.callee&&single->facts->category==sema::ValueCategory::PRValue&&
            constructed&&!aggregate&&!moved&&observed.destructor_checks==3;
        auto& rows=lowering_.program_sites_->lexical_locals;
        // More than the exact four rows is retained as a failure by the
        // observer, without changing the actual object lowering.
        if(rows.size()<5)rows.push_back(observed);
    }
}

void FunctionLowering::construct_array(const sema::Type* type, const Place& place, const syntax::Initializer* init,
	const sema::VariableEntity* variable, uint32_t location)
{
	const sema::FunctionEntity* constructor = variable->constructor;
	if (init != nullptr && init->array_copy)
	{
		initialize_array_copy(type, place, *init, constructor, location);
		return;
	}
	// An array of class objects: an aggregate initializer element by
	// element; otherwise each element default-initialized, in order.
	if (init != nullptr)
	{
		const syntax::BracedInitList* list = BracedList(*init);
		if (list == nullptr)
			throw LoweringError(location, "an array of class objects initialized from an expression");
		// A namespace-scope array's elements are addressed from its symbol
		// for each store, as its subscripts would be.
		if (place.storage.is(lowir::ValueKind::Symbol))
			aggregate_array(
				type, AddressPath{ AddressPath::Root::Storage, place.storage, path_steps_.size() }, list, location);
		else
			aggregate_array_object(type, place, *list, variable, location);
		return;
	}
	if (constructor == nullptr || constructor->trivial)
		return;
	// A multidimensional array's elements in order, as one sequence.
	uint64_t count = 1;
	const sema::Type* element = type;
	while (element->kind == sema::TypeKind::Array)
	{
		count *= element->bound;
		element = element->element;
	}
	construct_elements(element, ArrayBase{ place, nullptr }, count, constructor, location);
}

// ------------------------------------------------ namespace-scope objects

void FunctionLowering::construct_global(lowir::SymbolId global, const sema::VariableEntity* variable,
	const syntax::Initializer* initializer, uint32_t location)
{
	// 3.6.2: a class object (or array of them) of static storage duration
	// is constructed by the initialization function, in declaration order.
	Place place = Place();
	place.storage = lowir::Value::symbol(global);
	const sema::Type* type = variable->type;
	const syntax::Expr* array_source = initializer != nullptr && initializer->array_copy
		? &syntax::ArrayCopySource(*initializer)
		: nullptr;
	const syntax::BracedInitList* list = initializer != nullptr && array_source == nullptr ? BracedList(*initializer)
																						   : nullptr;
	if (list == nullptr && variable->constructor == nullptr)
		list = elided_list(initializer, type);
	// Its aggregate reference members' temporaries persist with it
	// (12.2p5); a thread's own object keeps them in frames (see
	// temporary_storage). The initializer's other temporaries end with it
	// (1.9p10, 12.2p3).
	static_object_ = !variable->is_thread_local;
	const size_t first = cleanups_.size();
	begin_static_initializer();
	const ProgramLowering::TemporaryNames names = lowering_.begin_temporary_names(variable, global);
	const syntax::Expr* single = array_source != nullptr ? array_source
		: initializer == nullptr                         ? nullptr
		: list != nullptr                                ? list
		: initializer->kind == syntax::InitializerKind::Parenthesized
		? (initializer->arguments.size == 1 ? initializer->arguments[0] : nullptr)
		: initializer->expression;
	const syntax::Expr* saved = full_root(single);
	if (type->kind == sema::TypeKind::Array)
		construct_array(type, place, initializer, variable, location);
	else if (list != nullptr && list->facts != nullptr && (list->facts->flags & sema::kInitializerList) != 0 &&
		variable->constructor == nullptr)
		initializer_list_object(*list, address_of(place), sema::ClassOf(type), variable, false, location);
	else if (list != nullptr && variable->constructor == nullptr)
	{
		// The initialization function takes the object's address per
		// member only (the course's form).
		aggregate_object(
			type, AddressPath{ AddressPath::Root::Storage, place.storage, path_steps_.size() }, list, false, location);
	}
	else
		construct(type, address_of(place), initializer, variable->constructor, EntryVariant::Complete, location);
	choice_root_ = saved;
	lowering_.end_temporary_names(names);
	destroy_temporaries(first);
	static_initializer_ = false;
	static_object_ = false;
}

void FunctionLowering::finalize_global(const Finalizer& finalizer)
{
	// 3.6.3p1: destroyed in reverse order of construction, an array's
	// elements last to first (unrolled up to eight).
	Place storage = Place();
	storage.storage = lowir::Value::symbol(finalizer.global);
	const lowir::Value callee = lowir::Value::symbol(finalizer.destructor);
	lowir::BlockId skip = lowir::kNoId;
	if (finalizer.constructed != lowir::kNoId)
	{
		// A static reference's temporary, if it was made.
		const lowir::Type i8 = lowir::Type::scalar(lowir::TypeKind::I8);
		Place flag = Place();
		flag.storage = lowir::Value::symbol(finalizer.constructed);
		const lowir::BlockId destroy_block = new_block(lowir::BlockKind::RefDestroy);
		skip = new_block(lowir::BlockKind::RefDestroyDone);
		branch(load(i8, flag), destroy_block, skip);
		place(destroy_block);
	}
	else if (finalizer.guard != lowir::kNoId)
	{
		// The thread's flag, read through its address.
		const lowir::Type i64 = lowir::Type::scalar(lowir::TypeKind::I64);
		Place flag = Place();
		flag.storage = lowir::Value::symbol(finalizer.guard);
		Place reached = Place();
		reached.storage = address_of(flag);
		const lowir::BlockId destroy_block = new_block(lowir::BlockKind::LocalStaticDestroy);
		skip = new_block(lowir::BlockKind::LocalStaticFiniNext);
		branch(compare(lowir::ComparePredicate::Ne, i64, load(i64, reached), integer(i64, 0)), destroy_block, skip);
		place(destroy_block);
	}
	if (finalizer.count > 8)
	{
		// More than eight elements: a loop from the last down, the array's
		// address taken once (as for an automatic array).
		const lowir::Type i64 = lowir::Type::scalar(lowir::TypeKind::I64);
		const lowir::Value base = address_of(storage);
		Place index_slot = Place();
		index_slot.storage = lowir::Value::slot(generated_slot(lowir::SlotKind::DestructorArrayIndex, i64));
		store(i64, integer(i64, finalizer.count), index_slot);
		const lowir::BlockId condition = new_block(lowir::BlockKind::DestructorArrayCond);
		const lowir::BlockId body = new_block(lowir::BlockKind::DestructorArrayBody);
		const lowir::BlockId end = new_block(lowir::BlockKind::DestructorArrayEnd);
		jump(condition);
		place(condition);
		const RValue remaining = load(i64, index_slot);
		branch(compare(lowir::ComparePredicate::Ne, i64, remaining, integer(i64, 0)), body, end);
		place(body);
		const RValue last = binary(lowir::BinaryOp::Sub, i64, remaining, integer(i64, 1));
		store(i64, last, index_slot);
		RValue offset = last;
		if (finalizer.element_size != 1)
			offset = binary(lowir::BinaryOp::Mul, i64, offset, integer(i64, finalizer.element_size));
		lowir::Value object =
			index(lowir::Type::scalar(lowir::TypeKind::I8), ir_model::IPK_ARRAY_ELEMENT, base, offset).value;
		++lowering_.counters().instructions;
		builder_.call(lowir::Type::scalar(lowir::TypeKind::Void), callee, &object, 1, lowir::kNoId, 0);
		jump(condition);
		place(end);
	}
	// (A reference's temporary array: its address taken once, each element
	// at its constant offset, the course's form.)
	const lowir::Value base = finalizer.reference_temporary && finalizer.array && finalizer.count <= 8
		? address_of(storage)
		: lowir::Value::none();
	for (uint64_t i = finalizer.count; finalizer.count <= 8 && i-- > 0;)
	{
		lowir::Value object = base.is(lowir::ValueKind::None) ? address_of(storage) : base;
		if (!base.is(lowir::ValueKind::None))
			object = index(lowir::Type::scalar(lowir::TypeKind::I8), ir_model::IPK_ARRAY_ELEMENT, base,
				integer(lowir::Type::scalar(lowir::TypeKind::I64), i * finalizer.element_size))
						 .value;
		else if (finalizer.array)
			object = element_address(object, i, finalizer.element_size);
		++lowering_.counters().instructions;
		if (terminated_)
			place(new_block(lowir::BlockKind::Unreachable));
		builder_.call(lowir::Type::scalar(lowir::TypeKind::Void), callee, &object, 1, lowir::kNoId, 0);
	}
	if (skip != lowir::kNoId)
	{
		jump(skip);
		place(skip);
	}
}

// --------------------------------------------- constructor and destructor bodies

lowir::Value FunctionLowering::subobject_address(
	const sema::BaseClass* base, const sema::DataMember* member, uint32_t location)
{
	// A base subobject at its offset; a member at its byte offset.
	const lowir::Value object = this_pointer(location);
	if (base != nullptr)
		return index(lowir::Type::scalar(lowir::TypeKind::I8), ir_model::IPK_NONE, object,
			integer(lowir::Type::scalar(lowir::TypeKind::I64), base->offset))
			.value;
	const sema::VariableEntity* variable = static_cast<const sema::VariableEntity*>(member->variable);
	const lowir::Value address = field_address(object, this_member_offset(variable, location));
	if (union_member(variable))
		mark_untyped(address);
	return address;
}

uint64_t FunctionLowering::this_holder_offset(const sema::VariableEntity* member, uint32_t location)
{
	uint64_t anonymous = 0;
	lowering_.member_holder(member, sema::ClassOf(function_->owner->entity->type), anonymous, location);
	return anonymous;
}

uint64_t FunctionLowering::this_member_offset(const sema::VariableEntity* member, uint32_t location)
{
	return this_holder_offset(member, location) + lowering_.member_offset(member, location);
}

lowir::Value FunctionLowering::anonymous_object(
	lowir::Value object, const sema::ClassEntity*& from, const sema::ClassEntity* to, uint32_t location)
{
	// Both objects' offsets in the named class holding them.
	if (from == to || from == nullptr || to == nullptr || (!from->anonymous && !to->anonymous))
		return object;
	uint64_t from_offset = 0, to_offset = 0;
	if (lowering_.anonymous_home(from, from_offset, location) != lowering_.anonymous_home(to, to_offset, location))
		return object;
	from = to;
	if (from_offset == to_offset)
		return object;
	return index(lowir::Type::scalar(lowir::TypeKind::I8), ir_model::IPK_NONE, object,
		integer(lowir::Type::scalar(lowir::TypeKind::I64), to_offset - from_offset))
		.value;
}

lowir::Value FunctionLowering::object_pointer_as(const sema::ClassEntity* typed, uint32_t location)
{
	const sema::ClassEntity* from = object_class();
	return anonymous_object(object_pointer(location), from, typed, location);
}

FunctionLowering::OverlapScope::OverlapScope(bool& flag, const sema::DataMember* member) : flag_(flag), saved_(flag)
{
	const sema::ClassEntity* cls = member != nullptr && member->overlapping ? sema::ClassOf(member->variable->type)
																			: nullptr;
	flag_ = flag_ || (cls != nullptr && cls->empty);
}

void FunctionLowering::immediate_construction(const void* key, lowir::Value object, uint64_t bytes, uint32_t location)
{
	const sema::ConstValue* value = lowering_.immediate_construction(key);
	if (value == nullptr)
		throw LoweringError(location, "an immediate subobject without a constant result");
	// The immediate constructor has already been evaluated. An empty
	// potentially-overlapping member owns no bytes: its complete-object
	// representation includes a padding byte that may alias a live
	// sibling member. Do not copy it over that member's value.
	const sema::ClassEntity* cls = value->type->kind == sema::TypeKind::Array
		? nullptr : sema::ClassOf(value->type);
	if (overlapping_empty_ && cls != nullptr && cls->empty)
		return;
	Place source = Place();
	source.storage = lowir::Value::symbol(lowering_.constant_temporary(value, location));
	copy_span(address_of(source), object, bytes, lowering_.alignment_of(value->type, location));
}

void FunctionLowering::initialize_subobjects(uint32_t location)
{
	// 12.6.2p10: the direct base, then the members in declaration order,
	// each by its mem-initializer, brace-or-equal-initializer or
	// default-initialization.
	bit_unit_ = 0;
	bit_high_ = 0;
	const sema::ClassEntity* entity = sema::ClassOf(function_->owner->entity->type);
	if (function_->delegation != nullptr)
	{
		// 12.6.2p6: the target constructor's entry of this entry's kind on
		// the object, a full-expression (p7); once it completes the object
		// is destroyed if the body throws (15.2p2).
		const sema::Type* type = function_->owner->entity->type;
		syntax::Initializer view = syntax::Initializer();
		const syntax::Initializer* written = mem_initializer_view(function_->delegation, view);
		const size_t first = cleanups_.size();
		const bool region = begin_initializer(written, function_->delegate);
		// A base-object entry passes its own VTT (and in the course's
		// convention virtual bases) on.
		if (base_entry_ && VirtualBaseCount(sema::ClassOf(type)) != 0)
			hidden_base_ = HiddenBase{ true, 0 };
		if (function_->delegate != nullptr && function_->delegate->is_consteval)
			immediate_construction(function_, this_pointer(location),
				base_entry_ ? entity->nvsize : lowering_.size_of(type, location), location);
		else
			construct(type, this_pointer(location), written, function_->delegate,
				base_entry_ ? EntryVariant::Base : EntryVariant::Complete, location);
		hidden_base_.active = false;
		destroy_temporaries(first);
		end_full_expression(region);
		if (needs_destruction(type))
			subobject_constructed(Subobject{ nullptr, nullptr, -1 }, location);
		return;
	}
	bit_limit_ = subobject_bit_limit();
	// Until its tables are stored, `this`'s virtual bases are found without
	// them (see virtual_base_address).
	tables_pending_ = VirtualBaseCount(entity) != 0;
	// 12.6.2p10: the complete object's constructor initializes the virtual
	// bases first (a base-object constructor leaves them to it).
	if (!base_entry_)
	{
		const std::vector<uint32_t>& planned = virtual_base_inits(entity);
		for (const sema::BaseClass* shared : virtual_base_order(entity))
		{
			const uint32_t i = planned[lowering_.virtual_base_position(entity, shared->base)];
			if (i != PointerMap::kMissing)
				construct_base(function_->inits[i], i, location);
		}
	}
	// 12.7p4: once the bases are constructed the object is of this class
	// (its table stored before the members are initialized).
	bool table_stored = false;
	for (uint32_t i = 0; i < function_->init_count; ++i)
	{
		const sema::SubobjectInit& init = function_->inits[i];
		if (init.base != nullptr && init.base->is_virtual)
			continue;
		if (init.base == nullptr && !table_stored)
		{
			tables_stored(location);
			table_stored = true;
		}
		if (init.member == nullptr || !init.member->bit_field)
			bit_unit_ = 0;
		if (init.base != nullptr)
		{
			construct_base(init, i, location);
			continue;
		}
		const size_t first = cleanups_.size();
		syntax::Initializer member_view = syntax::Initializer();
		const bool region = begin_initializer(init.mem_initializer != nullptr
				? mem_initializer_view(init.mem_initializer, member_view)
				: init.default_initializer,
			init.constructor);
		// 12.2p5: the temporaries its aggregate reference members bind, and
		// its std::initializer_list objects' arrays (8.5.4p6), persist until
		// the constructor exits.
		const sema::Entity* saved_extension = aggregate_extension_;
		aggregate_extension_ = function_;
		// A brace-or-equal-initializer's source location builtins report
		// the constructor running it (its body; an implicit one has none).
		const uint32_t saved_site = source_site_;
		if (init.mem_initializer == nullptr && function_->body != nullptr && source_site_ == kNoSourceSite)
			source_site_ = location;
		const OverlapScope overlap(overlapping_empty_, init.member);
		if (initialize_member(init, location))
			bit_high_ = std::max<uint64_t>(bit_high_, member_end_bits(init.member, location));
		source_site_ = saved_site;
		aggregate_extension_ = saved_extension;
		destroy_temporaries(first);
		end_full_expression(region);
		// CWG1866: initialized variants join construction cleanup, though
		// ordinary destruction still excludes them (12.4p8).
		const sema::DataMember* member = init.member;
		if (init.inner != nullptr || entity->key == TokenKind::KW_UNION)
			initialized_member_constructed(init, entity->key == TokenKind::KW_UNION, location);
		else if (member->variable->kind == sema::EntityKind::Variable && member->variable->name != nullptr &&
			needs_destruction(member->variable->type))
			subobject_constructed(Subobject{ nullptr, member, -1 }, location);
	}
	if (!table_stored)
		tables_stored(location);
	bit_limit_ = UINT64_MAX;
}

void FunctionLowering::initialized_member_constructed(const sema::SubobjectInit& init, bool variant, uint32_t location)
{
	// The semantic plan selects each variant, including anonymous members.
	// Unselected storage never joins the chain of constructed subobjects.
	if (variant && !init.designated && init.mem_initializer == nullptr && init.default_initializer == nullptr)
		return;
	if (init.inner != nullptr)
	{
		const bool inner_variant = object_class(init.member->variable->type)->key == TokenKind::KW_UNION;
		for (uint32_t i = 0; i < init.inner_count; ++i)
			initialized_member_constructed(init.inner[i], inner_variant, location);
		return;
	}
	const sema::DataMember* member = init.member;
	if (member->variable->kind == sema::EntityKind::Variable && member->variable->name != nullptr &&
		needs_destruction(member->variable->type))
		subobject_constructed(Subobject{ nullptr, member, -1 }, location);
}

void FunctionLowering::tables_stored(uint32_t location)
{
	tables_pending_ = false;
	if (vtt_param_.kind == lowir::ValueKind::None)
		this_values_.clear();
	store_vptr(location);
}

void FunctionLowering::construct_base(const sema::SubobjectInit& init, uint32_t index, uint32_t location)
{
	// A base subobject by its mem-initializer, its inherited constructor
	// or its default constructor, through its base-object entry (with the
	// base's part of the VTT when the base has virtual bases).
	const sema::ClassEntity* entity = sema::ClassOf(function_->owner->entity->type);
	const sema::ClassEntity* base = static_cast<const sema::ClassEntity*>(init.base->base);
	if (init.forwards || init.mem_initializer != nullptr || (init.constructor != nullptr && !init.constructor->trivial))
	{
		// A base's construction writes within its non-virtual size (an
		// empty base at offset 0 after another lowers no mark).
		bit_high_ = std::max<uint64_t>(bit_high_, (init.base->offset + base->nvsize) * 8);
	}
	if (init.constructor != nullptr && init.constructor->is_consteval)
	{
		immediate_construction(&init, subobject_address(init.base, nullptr, location), base->nvsize, location);
		if (needs_destruction(base->type))
			subobject_constructed(Subobject{ init.base, nullptr, -1 }, location);
		return;
	}
	if (VirtualBaseCount(base) != 0)
		hidden_base_ = HiddenBase{ true,
			init.base->is_virtual ? lowering_.vtt_virtual_index(entity, base)
								  : lowering_.vtt_base_index(entity, init.base) };
	// An inherited virtual initialization belongs to the most-derived
	// constructor, including evaluation of the inherited arguments.
	if (init.forwards || (init.constructor != nullptr && init.constructor->inherits_virtual))
	{
		forward_parameters(init.constructor, subobject_address(init.base, nullptr, location), location);
		hidden_base_.active = false;
		if (needs_destruction(base->type))
			subobject_constructed(Subobject{ init.base, nullptr, -1 }, location);
		return;
	}
	// An empty base overlaps the members: its value-initialization writes
	// no byte (only a constructor that is not trivial runs).
	const bool value_initialized = init.mem_initializer != nullptr && init.mem_initializer->arguments.empty() &&
		(init.mem_initializer->list == nullptr || init.mem_initializer->list->elements.empty());
	const bool empty_value = base->empty && value_initialized;
	const bool runs = empty_value
		? init.constructor != nullptr && !init.constructor->trivial
		: init.mem_initializer != nullptr || (init.constructor != nullptr && !init.constructor->trivial);
	if (runs)
	{
		// 12.6.2p7: each mem-initializer is a full-expression.
		syntax::Initializer view = syntax::Initializer();
		const syntax::Initializer* written = mem_initializer_view(init.mem_initializer, view);
		const size_t first = cleanups_.size();
		const bool region = begin_initializer(written, init.constructor);
		const bool saved = passing_empty_;
		passing_empty_ = empty_value;
		// Its zeroing or storage copy (a trivial copy or move constructor,
		// or a class prvalue initializing it) writes its data only when its
		// tail is not its own: such a prvalue initializes a temporary whose
		// data is copied (one to destroy initializes the base itself).
		const syntax::MemInitializer* given = init.mem_initializer;
		const syntax::Expr* single = given == nullptr                   ? nullptr
			: given->arguments.size == 1                                ? given->arguments[0]
			: given->list != nullptr && given->list->elements.size == 1 ? given->list->elements[0]
																		: nullptr;
		const sema::ExprFacts* facts = single != nullptr ? WithoutParentheses(single)->facts : nullptr;
		const bool prvalue = facts != nullptr && facts->category == sema::ValueCategory::PRValue &&
			sema::ClassOf(facts->type) == base;
		const bool stored = value_initialized ||
			(init.constructor != nullptr ? copies_storage(init.constructor) : prvalue);
		zero_data_only_ = stored && tail_occupied(index, location);
		const bool temporary = zero_data_only_ && prvalue && !base->empty && !needs_destruction(base->type);
		if (prvalue)
			zero_data_only_ = false;
		if (temporary)
		{
			// The base's address first, then the value made in the
			// temporary, its nvsize bytes copied (the course's order).
			const lowir::Value subobject = subobject_address(init.base, nullptr, location);
			Place slot = Place();
			slot.storage = lowir::Value::slot(
				generated_slot(lowir::SlotKind::Baseobj, lowering_.storage_type(base->type)));
			const lowir::Value made = address_of(slot);
			construct(base->type, made, written, init.constructor, EntryVariant::Complete, location);
			copy_span(made, subobject, base->nvsize, lowering_.alignment_of(base->type, location));
		}
		else
			construct(base->type, subobject_address(init.base, nullptr, location), written, init.constructor,
				EntryVariant::Base, location);
		zero_data_only_ = false;
		passing_empty_ = saved;
		destroy_temporaries(first);
		end_full_expression(region);
	}
	hidden_base_.active = false;
	// 15.2p2: a constructed subobject is destroyed if a later
	// initialization throws.
	if (needs_destruction(base->type))
		subobject_constructed(Subobject{ init.base, nullptr, -1 }, location);
}

const std::vector<const sema::BaseClass*>& FunctionLowering::virtual_base_order(const sema::ClassEntity* entity)
{
	// The class's virtual bases in construction order (see
	// ProgramLowering::virtual_base_order).
	std::vector<const sema::BaseClass*>& order = virtual_order_;
	const sema::BaseClass* const* known = lowering_.virtual_base_order(entity);
	order.assign(known, known + VirtualBaseCount(entity));
	return order;
}

const std::vector<uint32_t>& FunctionLowering::virtual_base_inits(const sema::ClassEntity* entity)
{
	// The first initialization of each virtual base in the plan (a direct
	// one's among the bases, an indirect one's after the members).
	std::vector<uint32_t>& inits = virtual_inits_;
	inits.assign(VirtualBaseCount(entity), static_cast<uint32_t>(PointerMap::kMissing));
	for (uint32_t i = 0; i < function_->init_count; ++i)
	{
		const sema::BaseClass* base = function_->inits[i].base;
		const uint32_t position = base != nullptr && base->is_virtual
			? lowering_.virtual_base_position(entity, base->base)
			: PointerMap::kMissing;
		if (position != PointerMap::kMissing && inits[position] == PointerMap::kMissing)
			inits[position] = i;
	}
	return inits;
}

void FunctionLowering::forward_parameters(
	const sema::FunctionEntity* constructor, lowir::Value object, uint32_t location)
{
	// 12.9p8: the inherited base constructor (its base entry) with this
	// constructor's parameters as its arguments (a class object by value
	// passed as its slot), then the default arguments of the parameters
	// this constructor omits (12.9p1). An entry that skips virtual
	// construction takes only its hidden parameters.
	const size_t base = arguments_.size();
	arguments_.push_back(object);
	const sema::Type* type = function_->type->canonical;
	const sema::Type* inherited = constructor->type->canonical;
	const uint32_t parameters = constructor->inherits_virtual ? 0 : inherited->param_count;
	for (uint32_t i = 0; i < parameters && i < type->param_count && i < parameter_slots_.size(); ++i)
	{
		Place place = Place();
		const lowir::SlotId slot = parameter_slots_[i];
		place.storage = lowir::Value::slot(slot);
		const lowir::Type slot_type = builder_.body().slots[slot].type;
		arguments_.push_back(slot_type.is_object() ? place.storage : load(slot_type, place).value);
	}
	for (uint32_t i = type->param_count; i < parameters; ++i)
	{
		if (constructor->default_arguments == nullptr || constructor->default_arguments[i] == nullptr)
			throw LoweringError(location, "an inherited constructor without an argument for a parameter");
		push_default_argument(constructor, i, inherited->params[i], location);
	}
	if (ProgramLowering::HiddenBaseParameters(constructor, EntryVariant::Base))
		hidden_base_arguments(base, location);
	lowering_.demand(constructor, EntryVariant::Base);
	const lowir::Value callee = lowir::Value::symbol(lowering_.entry_symbol(constructor, EntryVariant::Base));
	emit_call(lowir::Type::scalar(lowir::TypeKind::Void), callee, base, lowir::kNoId, call_may_throw(constructor));
}

const syntax::Initializer* FunctionLowering::mem_initializer_view(
	const syntax::MemInitializer* written, syntax::Initializer& view)
{
	if (written == nullptr)
		return nullptr;
	view.kind = written->braced ? syntax::InitializerKind::Braced : syntax::InitializerKind::Parenthesized;
	view.expression = written->list;
	view.arguments = written->arguments;
	view.location = written->location;
	return &view;
}

bool FunctionLowering::tail_occupied(uint32_t index, uint32_t location)
{
	// A base subobject's bytes past its data (its non-virtual size) are not
	// its own: a class with virtual bases (its sizeof places them, a base
	// subobject's are the complete object's, initialized on their own), a
	// non-virtual base whose tail padding passes what the constructor's
	// subobjects may write (see subobject_bit_limit), or one holding a
	// subobject initialized before it: a primary base is laid out first
	// (Itanium 2.4), a base declared before it after its data.
	const sema::BaseClass* base = function_->inits[index].base;
	const sema::ClassEntity* cls = static_cast<const sema::ClassEntity*>(base->base);
	if (VirtualBaseCount(cls) != 0)
		return true;
	const uint64_t begin = base->offset + cls->nvsize;
	const uint64_t end = base->offset + lowering_.size_of(base->base->type, location);
	if (!base->is_virtual && end * 8 > bit_limit_)
		return true;
	uint64_t from = 0, to = 0;
	for (uint32_t i = 0; i < index; ++i)
	{
		subobject_bytes(function_->inits[i], from, to, location);
		if (from < end && to > begin)
			return true;
	}
	return false;
}

uint64_t FunctionLowering::subobject_bit_limit()
{
	// The bit a constructor's or assignment's writes of its non-virtual
	// subobjects' bytes (a bit-field's whole unit, a base's tail padding)
	// may not pass. An assignment's object, and a base entry's that may be
	// called (a trivial constructor's never is), may be a base subobject
	// whose tail padding holds the derived object's virtual bases or a
	// base declared before its primary base (Itanium 2.4), initialized
	// before it (12.6.2p10, 12.8p15): its non-virtual size. A complete
	// object's virtual bases, initialized first, start at the lowest
	// non-empty one's offset.
	const sema::ClassEntity* entity = sema::ClassOf(function_->owner->entity->type);
	const bool assignment = function_->copy_kind == sema::CopyKind::CopyAssignment ||
		function_->copy_kind == sema::CopyKind::MoveAssignment;
	if (assignment || (base_entry_ && !function_->trivial))
		return entity->nvsize * 8;
	uint64_t limit = UINT64_MAX;
	for (uint32_t i = 0; i < VirtualBaseCount(entity); ++i)
	{
		const sema::BaseClass* base = VirtualBases(entity)[i].base;
		if (!static_cast<const sema::ClassEntity*>(base->base)->empty)
			limit = std::min(limit, base->offset * 8);
	}
	return limit;
}

bool FunctionLowering::initialize_member(const sema::SubobjectInit& init, uint32_t location)
{
	const sema::DataMember* member = init.member;
	if (init.inner != nullptr)
	{
		// An anonymous union's or struct's member object through its
		// members' plan (9.5p5), their bit-fields placed from its start.
		const uint64_t high = bit_high_;
		bit_unit_ = 0;
		bit_high_ = 0;
		bool wrote = false;
		for (uint32_t i = 0; i < init.inner_count; ++i)
		{
			if (init.inner[i].member == nullptr || !init.inner[i].member->bit_field)
				bit_unit_ = 0;
			const OverlapScope overlap(overlapping_empty_, init.inner[i].member);
			if (initialize_member(init.inner[i], location))
			{
				wrote = true;
				bit_high_ = member_end_bits(init.inner[i].member, location);
			}
		}
		bit_unit_ = 0;
		bit_high_ = high;
		return wrote;
	}
	if (member->variable->kind != sema::EntityKind::Variable || member->variable->name == nullptr)
		return false;
	const sema::VariableEntity* variable = static_cast<const sema::VariableEntity*>(member->variable);
	syntax::Initializer view = syntax::Initializer();
	const syntax::Initializer* written = init.mem_initializer != nullptr
		? mem_initializer_view(init.mem_initializer, view)
		: init.default_initializer;
	const sema::Type* type = variable->type;
	if (init.constructor != nullptr && init.constructor->is_consteval)
	{
		immediate_construction(
			&init, subobject_address(nullptr, member, location), lowering_.size_of(type, location), location);
		return true;
	}
	if (object_class(type) != nullptr && !type->is_reference())
	{
		if (written == nullptr && (init.constructor == nullptr || init.constructor->trivial))
			return false;
		if (type->kind == sema::TypeKind::Array)
		{
			const sema::Type* element = type;
			uint64_t count = 1;
			while (element->kind == sema::TypeKind::Array)
			{
				count *= element->bound;
				element = element->element;
			}
			if (written != nullptr && written->kind == syntax::InitializerKind::Parenthesized &&
				written->arguments.empty())
			{
				// 8.5p7: each element value-initialized: zeroed unless its
				// default constructor is user-provided, then constructed.
				if (init.constructor == nullptr || !UserProvided(init.constructor))
					zero_object(type, subobject_address(nullptr, member, location), location);
				if (init.constructor != nullptr && !init.constructor->trivial)
					construct_elements(element, ArrayBase{ Place(), member }, count, init.constructor, location);
				return true;
			}
			if (written != nullptr)
			{
				// 8.5.1: element by element (each addressed from `this`),
				// by the constructors the elements select.
				const syntax::BracedInitList* list = BracedList(*written);
				if (list == nullptr)
					throw LoweringError(location, "an array member initialized from an expression");
				const size_t first = path_steps_.size();
				path_steps_.push_back(PathStep{ PathStep::Kind::Field, this_member_offset(variable, location),
					lowir::Type(), 0, union_member(variable) });
				aggregate_array(type, AddressPath{ AddressPath::Root::This, lowir::Value(), first }, list, location);
				path_steps_.resize(first);
				return true;
			}
			construct_elements(element, ArrayBase{ Place(), member }, count, init.constructor, location);
			return true;
		}
		const syntax::BracedInitList* list = written != nullptr ? BracedList(*written) : nullptr;
		const syntax::BracedInitList* elided = init.constructor == nullptr ? elided_list(written, type) : nullptr;
		if (elided != nullptr ||
			(list != nullptr && init.constructor == nullptr && list->facts != nullptr &&
				(list->facts->flags & sema::kInitializerList) != 0))
		{
			if (elided != nullptr)
				list = elided;
			// A std::initializer_list member: its array persists until the
			// constructor exits (8.5.4p6, 12.2p5).
			initializer_list_object(*list, subobject_address(nullptr, member, location), sema::ClassOf(type),
				aggregate_extension_, false, location);
			return true;
		}
		if (list != nullptr && init.constructor == nullptr)
		{
			// An aggregate member, each store addressing it from `this`.
			const size_t first = path_steps_.size();
			path_steps_.push_back(PathStep{ PathStep::Kind::Field, this_member_offset(variable, location),
				lowir::Type(), 0, union_member(variable) });
			aggregate_object(
				type, AddressPath{ AddressPath::Root::This, lowir::Value(), first }, list, false, location);
			path_steps_.resize(first);
			return true;
		}
		construct(type, subobject_address(nullptr, member, location), written, init.constructor, EntryVariant::Complete,
			location);
		return true;
	}
	if (written == nullptr)
		return false;
	if (member->bit_field)
	{
		const syntax::Expr* single = nullptr;
		if (const syntax::BracedInitList* list = BracedList(*written))
			single = list->elements.empty() ? nullptr : list->elements[0];
		else if (written->kind == syntax::InitializerKind::Parenthesized)
			single = written->arguments.empty() ? nullptr : written->arguments[0];
		else
			single = written->expression;
		// A bit-field of an anonymous member object: its unit from the
		// object's start.
		const uint64_t anonymous = this_holder_offset(variable, location);
		const size_t first = path_steps_.size();
		if (anonymous != 0)
			path_steps_.push_back(PathStep{ PathStep::Kind::Field, anonymous, lowir::Type(), 0 });
		initialize_bit_field(
			member, variable, AddressPath{ AddressPath::Root::This, lowir::Value(), first }, single, true, location);
		path_steps_.resize(first);
		return true;
	}
	initialize_scalar_member(variable, member, *written, location);
	return true;
}

void FunctionLowering::initialize_scalar_member(const sema::VariableEntity* variable, const sema::DataMember* member,
	const syntax::Initializer& written, uint32_t location)
{
	// A non-class member from its initializer: the value (or a reference's
	// referent) first, then the member's address (the assignment order).
	const sema::Type* type = variable->type;
	if (type->kind == sema::TypeKind::Array)
	{
		const syntax::BracedInitList* list = BracedList(written);
		if (list != nullptr)
		{
			// Each element addressed again from `this`.
			const size_t first = path_steps_.size();
			path_steps_.push_back(PathStep{ PathStep::Kind::Field, this_member_offset(variable, location),
				lowir::Type(), 0, union_member(variable) });
			aggregate_array(type, AddressPath{ AddressPath::Root::This, lowir::Value(), first }, list, location);
			path_steps_.resize(first);
			return;
		}
		if (written.kind == syntax::InitializerKind::Parenthesized && written.arguments.empty())
		{
			// 8.5p7: each element value-initialized, as `{}` would.
			const size_t first = path_steps_.size();
			path_steps_.push_back(PathStep{ PathStep::Kind::Field, this_member_offset(variable, location),
				lowir::Type(), 0, union_member(variable) });
			aggregate_array(type, AddressPath{ AddressPath::Root::This, lowir::Value(), first }, nullptr, location);
			path_steps_.resize(first);
			return;
		}
		throw LoweringError(location, "an array member initialized from an expression");
	}
	const lowir::Type storage = type->is_reference() ? program_.pointer_type() : lowering_.storage_type(type);
	RValue value;
	const syntax::Expr* single = nullptr;
	// A reference's list binds its one element, or is the temporary the
	// list initializes (8.5.4p3, see reference_initializer).
	if (const syntax::BracedInitList* list = BracedList(written))
		single = type->is_reference()     ? reference_initializer(list)
			: sema::LaneList(type, *list) ? list
			: list->elements.empty()      ? nullptr
										  : list->elements[0];
	else if (written.kind == syntax::InitializerKind::Parenthesized)
		single = written.arguments.empty() ? nullptr : written.arguments[0];
	else
		single = written.expression;
	if (type->is_reference())
	{
		if (single == nullptr)
			throw LoweringError(location, "a reference member without an initializer");
		value.value = bind_reference(*single, type, ConversionContext::Initialization);
		value.type = storage;
	}
	else if (single == nullptr)
		value = zero_value(type);
	else
		value = fit(operand(*single, ConversionContext::Initialization), type);
	Place place = Place();
	place.storage = subobject_address(nullptr, member, location);
	qualify(place, type);
	store(storage, value, place);
}

} // namespace lower
