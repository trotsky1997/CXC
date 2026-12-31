#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "sema/constant_frames.h"
#include "sema/constant_storage.h"
#include "sema/constant_values.h"
#include "sema/semantic_graph.h"
#include "support/memory/arena.h"
#include "support/pointer_map.h"
#include "syntax/ast.h"

namespace sema {
struct CInitializer;
struct CInitializerChild;
struct CInitializerFieldSpans;

class Analyzer;
class ConstantMemo;
struct Conversion;

// The constant evaluator of semantics mode (5.19, 7.1.5): it
// interprets typed expressions and constexpr function and constructor
// bodies over their recorded facts (the conversions, selected functions
// and constructor plans the analysis made), computing typed values
// (sema/constant_values.h). One interpreter serves one evaluation (a
// template argument, a static_assert condition, a variable's initializer);
// its objects, frames and scratch values live in its own arena, released
// with it. Beyond C++11 it evaluates the C++14 forms later code expects
// (automatic variables, assignment, loops and branches in constexpr
// bodies). Evaluation that is not a constant expression fails softly with
// a location and reason; the caller decides whether that is an error.
class ConstantInterpreter
{
public:
	explicit ConstantInterpreter(Analyzer& analyzer);
	// Typed call eligibility; evaluating still checks its definition,
	// arguments and body. Builtins have their own evaluator.
	static bool constexpr_candidate(const FunctionEntity* function);
	// Typed reference binding, shared with constructor lifetime checking;
	// this inspects recorded facts without evaluating the expression.
	static bool binds_temporary(const syntax::Expr& expr, const Conversion* conversion);
	// Its steps are added to the graph's constant_steps.
	~ConstantInterpreter();

	// The prvalue of a constant expression (a glvalue read, an array or a
	// function decayed); with `converted`, after the conversion its context
	// recorded (a converted constant expression, 5.19p3, or a contextual
	// conversion to bool).
	bool evaluate(const syntax::Expr& expr, bool converted, ConstValue& out);
	bool evaluate_c_constant(const syntax::Expr& expr, bool converted, ConstValue& out, bool fold_address = false,
		bool fold_const_objects = false);
	const ConstValue* evaluate_c_initializer(const syntax::Expr& expr);
	bool check_c_constexpr_initializer(
		const syntax::Expr& expr, const Type* to, const DataMember* member, const ConstValue*& checked);
	const ConstValue* evaluate_c_compound_initializer(const syntax::BracedInitList& list);
	bool c_static_initializer_operands(const syntax::Expr& expr, bool legacy_initializer = false);
	bool evaluate_designation(const syntax::Expr& expr, ConstValue& out);
	// A C++20 immediate invocation, including object, reference and void results.
	const ConstValue* evaluate_immediate(const syntax::Expr& expr);
	const ConstValue* evaluate_immediate_at(const syntax::Expr& expr, uint32_t site, const FunctionEntity* function);
	bool uses_source_site() const { return source_site_uses_ != 0; }
	const ConstValue* evaluate_immediate_conversion(const syntax::Expr& expr, const Conversion& conversion);
	const ConstValue* evaluate_immediate_construction(
		const Type* type, const syntax::Initializer* initializer, const FunctionEntity* constructor, uint32_t location);
	// A scalar initializer with its recorded conversion by default, published
	// only if all its constant-address roots survive this evaluation.
	const ConstValue* evaluate_initializer(const syntax::Expr& expr, bool converted = true);
	// Its scalar value after the given conversion (a conversion function's
	// result before its second standard conversion, see check_narrowing).
	bool evaluate_after(const syntax::Expr& expr, const Conversion* conversion, ConstValue& out);
	// A variable's initialization as a constant expression: the complete
	// object's value (a reference's referent), published to the semantic
	// arena; with `transient`, a non-reference's integer value that is not a
	// value-initialization's zero stays in the evaluation's storage (valid
	// while the interpreter lives).
	// With static_zero, trivial default-initialization preserves the zero
	// value provided by static storage.
	bool initialize(const VariableEntity* variable, const syntax::Initializer* initializer, const ConstValue*& out,
		bool transient = false, bool static_zero = false);

	uint32_t failure_location() const { return failure_location_; }
	const char* failure() const { return failure_; }
	// Whether the evaluation took a base class subobject's provisional
	// offset in a class still being defined (see base_offset): its result
	// is not that class's layout's until it is complete.
	bool met_incomplete_class() const { return incomplete_class_; }

	using Stacks = ConstantStacks;

private:
	using Object = ConstObject;
	using Local = ConstLocal;
	using Result = ConstResult;
	using Frame = ConstFrame;
	using Argument = ConstArgument;
	using Swap = ConstSwap;
	using Region = ConstRegion;
	enum class Flow : uint8_t
	{
		Next,
		Break,
		Continue,
		Return
	};

	// ------------------------------------------------ failure and budget
	bool fail(uint32_t location, const char* why);
	bool step(uint32_t location);
	bool stack_left(uint32_t location);
	// A walk of an object's subobjects nested past kSubobjectDepth levels
	// (a chain of member classes, as deep as the program declares them)
	// that the stack budget no longer holds.
	static const uint32_t kSubobjectDepth = 256;
	static const uint64_t kValueBudget = uint64_t(1) << 22;
	// Expanding an implicit tail must fail softly before a speculative
	// evaluation allocates a large dense object.
	static const uint64_t kArrayExpansionBytes = uint64_t(1) << 24;
	bool subobjects_too_deep(uint32_t depth) const;

	// -------------------------------------------- objects and places
	ConstValue skeleton(const Type* type, bool owned = false);
	enum class ObjectStorage : uint8_t
	{
		Complete,
		Prefix,
		Tracked,
		Temporary
	};
	bool new_object(
		const Type* type, ConstPlace& place, uint32_t location, ObjectStorage form = ObjectStorage::Complete);
	void register_destruction(const ConstPlace& place, uint32_t location);
	void queue_temporary(const ConstPlace& place, uint32_t location);
	void register_temporary(const ConstPlace& place, uint32_t location)
	{
		if (cxx20_)
			queue_temporary(place, location);
	}
	size_t temporary_mark() const { return cxx20_ && storage_ != nullptr ? storage_->temporaries.size() : 0; }
	bool destroy_temporaries(size_t first);
	bool end_full_expression(size_t first)
	{
		return !cxx20_ || storage_ == nullptr || storage_->temporaries.size() == first || destroy_temporaries(first);
	}
	bool discard_full_expression(const syntax::Expr& expr)
	{
		const size_t first = temporary_mark();
		return discard(expr) && end_full_expression(first);
	}
	bool test_full_expression(const syntax::Expr& expr, bool& selected)
	{
		const size_t first = temporary_mark();
		return truth(expr, selected) && end_full_expression(first);
	}
	void extend_local_temporary(const ConstPlace& place, size_t first, const syntax::Expr& expr,
		const Conversion* conversion, const ConstPlace* owner = nullptr);
	bool initializes_local(const ConstPlace& target) const;
	void extend_with_owner(const ConstPlace& place, size_t first, const ConstPlace& owner);
	void keep_local_temporary(const ConstPlace& place, size_t first);
	void forget_temporary(const ConstPlace& place);
	bool destroy_object(const ConstPlace& place, uint32_t location);
	bool destroy_locals(size_t first);
	static bool scalar_array(const Type* type);
	static ConstValue array_prefix(const Type* type);
	bool zero_array_tail(const Type* type, uint32_t depth);
	ConstValue prefix_skeleton(const Type* type, uint32_t depth);
	ConstValue prefix_value(const Type* type, uint32_t depth, bool zero);
	void detach_elements(ConstValue& value);
	void writable_elements(ConstValue& value)
	{
		if ((value.flags & kSharedElements) != 0)
			detach_elements(value);
	}
	void mutable_root(const ConstPlace& place)
	{
		mutable_owner_ = place.root == RootKind::Object ? place.object : PointerMap::kMissing;
		mutable_generation_ = place.generation;
	}
	void retain_mutable_allocation();
	void release_mutable(const Region& region);
	ConstantStorage& class_storage() const;
	ConstValue* zero_storage(const Type* type);
	static const DataMember* first_zero_member(const ClassEntity* cls);
	bool expand_array(ConstValue& array, const Type* type, uint32_t location);
	bool aggregate_array(const Type* type, const ConstPlace& target, const syntax::BracedInitList& list, uint32_t& next,
		uint32_t location);
	bool locate(const ConstPlace& place, bool write, ConstValue*& out, uint32_t location);
	bool locate_variant(const ConstPlace& place, ConstValue* storage, const Type* type, bool write, ConstValue*& out,
		uint32_t location);
	bool root_storage(const ConstPlace& place, bool write, ConstValue*& storage, const Type*& type, uint32_t location);
	bool root_type(const ConstPlace& place, const Type*& type, uint32_t location);
	bool same_literal(const ConstValue& a, const ConstValue& b);
	bool holds(const Type* type, int64_t offset, const Type* wanted, uint32_t depth);
	const DataMember* member_at(const ClassEntity* cls, int64_t offset, int64_t& start);
	int64_t member_extent(const DataMember* member);
	const SpanTable& span_table(const ClassEntity* cls);
	const DataMember* empty_member_at(
		const ClassEntity* cls, int64_t offset, const Type* wanted, int64_t& start, uint32_t depth);
	bool ordered(const Type* type, int64_t a, int64_t b, uint32_t depth);
	uint64_t leaves(const Type* type, uint32_t depth);
	// A read of an implicit zero tail can project through the typed layout
	// without allocating the enclosing class. Only the located value needs
	// storage. A null value and null zero_type mean no matching subobject.
	struct StorageView
	{
		StorageView(ConstValue* value = nullptr, const Type* zero_type = nullptr) : value(value), zero_type(zero_type)
		{}
		explicit operator bool() const { return value != nullptr || zero_type != nullptr; }
		ConstValue* value;
		const Type* zero_type;
	};
	StorageView descend(
		ConstValue* value, const Type* type, int64_t offset, const Type* wanted, bool write, uint32_t depth);
	StorageView descend_c_array(const ConstValue& array, int64_t offset, const Type* wanted, uint32_t depth);
	StorageView c_array_element(const CArrayConstant& array, const Type* type, uint64_t index, uint32_t location);
	StorageView c_projected_element(
		const CArrayConstant& array, const Type* type, uint64_t index, uint32_t location, bool check_variants = false);
	bool c_projected_row(const CInitializer& plan, const ConstPlace& row, uint64_t index, uint32_t location);
	StorageView select_variant(ConstValue* storage, const Type* type, const DataMember* member, int64_t offset,
		const UnionSelection* outer, bool write, uint32_t location);
	const ConstValue* literal_object(const syntax::LiteralExpr* literal, uint32_t location);
	bool read(const ConstPlace& place, ConstValue& out, uint32_t location);
	bool write(const ConstPlace& place, const ConstValue& value, uint32_t location);
	bool valid_pointer(const ConstValue& value, uint32_t location);
	bool member_place(const ConstPlace& object, const VariableEntity* member, ConstPlace& out, uint32_t location);
	bool base_offset(const ClassEntity* derived, const ClassEntity* base, int64_t& offset, uint32_t location);
	bool base_search(const ClassEntity* derived, const ClassEntity* base, int64_t& offset, uint32_t location);
	bool to_base(ConstPlace& place, const ClassEntity* base, uint32_t location);
	bool to_derived(ConstPlace& place, const ClassEntity* derived, const Type* type, uint32_t location);
	// Pointers to members: a conversion between related classes' (4.11p2,
	// 5.2.9p12 with `to_base`), and the object of `.*` or `->*` as the
	// subobject of the member's class the pointer designates (5.5).
	bool member_adjusted(ConstValue& value, const Type* to, bool to_base, uint32_t location);
	bool through_naming(ConstPlace& object, const ClassEntity* naming, uint32_t location);
	bool member_pointer_object(const syntax::BinaryExpr& expr, ConstValue& pointer, ConstPlace& out);
	bool element_bounds(const ConstPlace& place, int64_t& first, int64_t& count, uint32_t location);
	bool advance(ConstValue& pointer, int64_t count, uint32_t location);
	bool array_of(const ConstPlace& place, int64_t size, int64_t& first, int64_t& bound, uint32_t location);
	uint64_t size_of(const Type* type, uint32_t location);
	void copy_into(ConstValue& target, const ConstValue& source);
	void zero_into(ConstValue& target);
	bool complete(const ConstValue& value) const;
	bool complete_elements(const ConstValue& value) const;
	const ConstValue* publish(const ConstValue& value, uint32_t location);
	bool publishable(const ConstValue& value) const;
	bool static_variable_place(const ConstPlace& place) const;
	const ConstValue* provisional_value(const VariableEntity* variable);
	bool extend_temporary(ConstPlace& place, uint32_t location);
	bool destroy(const ConstPlace& place, uint32_t location);
	bool run_destruction(const ConstPlace& place, uint32_t location);
	bool check_constant_destruction(const ConstPlace& target, const ConstValue& value, uint32_t location);

	// ------------------------------------------------ dynamic storage
	ConstAllocation* allocation_at(const ConstPlace& place, uint32_t location);
	bool finish_allocations(uint32_t location);
	bool allocation_value(const syntax::NewExpr& expr, ConstValue& out);
	bool deallocate_value(const syntax::DeleteExpr& expr);
	bool allocate_storage(const Type* type, ConstAllocationKind kind, ConstPlace& place, uint32_t location);
	const Type* allocator_element(TokenKind operation) const;
	bool allocator_operation(
		const FunctionEntity* function, const Argument* arguments, uint32_t count, Result& result, uint32_t location);
	bool allocator_cast(const ConstValue& value, const Type* target, uint32_t location);
	bool placement_value(const syntax::NewExpr& expr, ConstValue& out);
	bool end_lifetime(const ConstPlace& place, uint32_t location);

	// ---------------------------------------------------- expressions
	bool decay_reference(ConstPlace place, const Type* type, ConstValue& out, uint32_t location);
	bool rvalue(const syntax::Expr& expr, ConstValue& out);
	void immediate_value(const ConstValue& source, ConstValue& out);
	bool operand(const syntax::Expr& expr, ConstValue& out);
	bool converted(const syntax::Expr& expr, const Conversion* conversion, ConstValue& out);
	bool apply_standard(const syntax::Expr& expr, const Conversion* conversion, ConstValue& value);
	bool convert_scalar(ConstValue& value, const Type* to, uint32_t location);
	bool truth(const syntax::Expr& expr, bool& out);
	bool truth_of(const ConstValue& value, bool& out, uint32_t location);
	bool glvalue(const syntax::Expr& expr, ConstPlace& out);
	bool object_place(const syntax::Expr& expr, ConstPlace& out);
	bool discard(const syntax::Expr& expr);
	bool entity_place(const Entity* entity, const Type* type, ConstPlace& out, uint32_t location);
	bool this_place(ConstPlace& out, uint32_t location);
	bool literal(const syntax::LiteralExpr& expr, ConstValue& out);
	bool scalar_literal(const syntax::LiteralExpr& expr, const Type* type, ConstValue& out);
	bool binary(const syntax::BinaryExpr& expr, ConstValue& out);
	bool arithmetic(const syntax::BinaryExpr& expr, const ConstValue& left, ConstValue& out);
	bool pointer_arithmetic(const syntax::BinaryExpr& expr, const ConstValue* left, ConstValue& out);
	bool comparison(const syntax::BinaryExpr& expr, const ConstValue& left, ConstValue& out);
	bool scalar_comparison(TokenKind op, ConstValue left, ConstValue right, ConstValue& out, uint32_t location);
	bool materialize_comparison(const syntax::BinaryExpr& expr, const ConstPlace& target);
	bool logical(const syntax::BinaryExpr& expr, ConstValue& out);
	bool assignment(const syntax::BinaryExpr& expr, ConstPlace& out);
	bool compound_assignment(const syntax::BinaryExpr& expr, ConstPlace& out);
	bool unary(const syntax::UnaryExpr& expr, ConstValue& out);
	bool increment(const syntax::UnaryExpr& expr, bool postfix, ConstPlace& place, ConstValue& old);
	bool conditional_value(const syntax::ConditionalExpr& expr, ConstValue& out);
	// A builtin the analysis expanded, of constant operands.
	bool intrinsic_value(const syntax::CallExpr& call_expr, ConstValue& out);
	// GCC's __builtin_bswap16/32/64 and clz/ctz/popcount[l|ll] of a
	// constant operand.
	bool bit_builtin(const syntax::CallExpr& expr, ConstValue& out);
	bool elementwise_minmax(const syntax::CallExpr& expr, ConstValue& out);
	// GCC's __builtin_add/sub/mul_overflow of constant operands, the
	// result stored through the third.
	bool overflow_builtin(const syntax::CallExpr& expr, ConstValue& out);
	// GCC's folded library builtins: strcmp and strncmp of constant
	// strings, copysign, fmax and fmin of constants; false for another
	// function (true with a failure for a call of one that is no constant).
	bool library_comparison(
		const FunctionEntity* function, const Argument* arguments, uint32_t count, Result& result, uint32_t location);
	bool library_fma(const Type* target, const Argument* arguments, uint32_t count, Result& result, uint32_t location);
	bool library_sine(const Type* target, const Argument* arguments, uint32_t count, Result& result, uint32_t location);
	bool hosted_sine(const FunctionEntity* function) const;
	bool hosted_strlen(const FunctionEntity* function) const;
	bool library_strlen(
		const Type* result_type, const Argument* arguments, uint32_t count, Result& result, uint32_t location);
	bool library_floating(
		const FunctionEntity* function, const Argument* arguments, uint32_t count, Result& result, uint32_t location);
	// GCC's __builtin_FILE, __builtin_LINE and __builtin_FUNCTION, Clang's
	// __builtin_COLUMN (see Intrinsic::SourceFile).
	bool source_location(const syntax::CallExpr& expr, ConstValue& out);
	bool cast(const syntax::Expr& expr, const syntax::Expr& operand, ConstValue& out);
	bool subscript(const syntax::SubscriptExpr& expr, ConstPlace& out);
	bool member(const syntax::MemberExpr& expr, ConstPlace& out);
	bool member_object(const syntax::MemberExpr& expr);
	bool member_base(const syntax::MemberExpr& expr, ConstPlace* out);
	bool reference_cast(const syntax::Expr& expr, const syntax::Expr& operand, ConstPlace& out);
	bool bind(const syntax::Expr& expr, const Conversion* conversion, const Type* reference, ConstPlace& out);
	bool floating_operation(
		TokenKind op, const Type* type, long double left, long double right, long double& out, uint32_t location);
	// GNU complex values (sema/constant_complex.cpp): an Array value of the
	// complex type holding its parts in the evaluation's storage; one of a
	// list of the parts, converted, true, combined, compared, negated or
	// conjugated, stepped; a part of a prvalue or glvalue.
	bool complex_value(const Type* type, const ConstValue& real, const ConstValue& imaginary, ConstValue& out);
	bool part_list(const syntax::Slice<syntax::Expr*>& parts, const Type* type, ConstValue& out, uint32_t location);
	// GNU vector values (LaneVector): an Array value of the lanes, made of
	// given lanes and a fill; one of a lane list (each lane a constant); one
	// reinterpreted as another vector type of its size.
	bool vector_value(
		const Type* type, const ConstValue* lanes, uint32_t count, const ConstValue& fill, ConstValue& out);
	bool bit_cast(const syntax::BuiltinTraitExpr& expr, ConstValue& out);
	bool object_representation(const Type* type, ConstValue& value, uint8_t* bytes, uint8_t* known, uint64_t capacity,
		bool encode, uint32_t location, uint32_t depth);
	bool bit_field_representation(const DataMember& field, ConstValue& value, uint8_t* bytes, uint8_t* known,
		uint64_t capacity, bool encode, uint32_t location);
	bool vector_reinterpretation(ConstValue& value, const Type* to, uint32_t location);
	bool vector_lane(const syntax::SubscriptExpr& expr, ConstPlace* place, ConstValue* value);
	bool lane_list(const syntax::Slice<syntax::Expr*>& lanes, const Type* type, ConstValue& out, uint32_t location);
	bool complex_convert(ConstValue& value, const Type* to, uint32_t location);
	bool complex_truth(const ConstValue& value, bool& out, uint32_t location);
	bool part_operation(TokenKind op, const Type* part, ConstValue a, ConstValue b, ConstValue& out, uint32_t location);
	bool part_negation(const Type* part, ConstValue value, ConstValue& out, uint32_t location);
	bool complex_operation(TokenKind op, const Type* type, const ConstValue& left, const ConstValue& right,
		ConstValue& out, uint32_t location);
	bool complex_equal(bool equal, const ConstValue& left, const ConstValue& right, bool& out, uint32_t location);
	bool complex_unary(TokenKind op, const Type* type, const ConstValue& value, ConstValue& out, uint32_t location);
	bool complex_step(const Type* type, const ConstValue& old, bool decrement, ConstValue& out, uint32_t location);
	bool complex_part(const syntax::BuiltinTraitExpr& trait, ConstValue& out);
	bool complex_part_place(const syntax::BuiltinTraitExpr& trait, ConstPlace& out);

	// --------------------------------------------------- construction
	bool materialize(const syntax::Expr& expr, const ConstPlace& target);
	bool closure_object(const syntax::LambdaExpr& expr, const ConstPlace& target);
	bool closure_capture(const Capture& capture, const ConstPlace& target, uint32_t location);
	bool copy_initialized_value(const Type* type, const FunctionEntity* constructor, const ConstPlace& target,
		const ConstPlace& source, uint32_t location, const syntax::Expr* array_element = nullptr);
	bool bind_closure_captures(const FunctionEntity* function, const ConstPlace& object, uint32_t location);
	bool temporary(const syntax::Expr& expr, ConstPlace& out);
	bool initialize_from(const syntax::Expr& expr, const Conversion* conversion, const ConstPlace& target);
	bool construct(const Type* type, const ConstPlace& target, const syntax::Initializer* init,
		const FunctionEntity* constructor, uint32_t location);
	bool value_initialize(
		const Type* type, const ConstPlace& target, const FunctionEntity* constructor, uint32_t location);
	static const syntax::Expr* reference_initializer(const syntax::Initializer* init);
	bool initialize_object(
		const Type* type, const ConstPlace& target, const syntax::Initializer& init, uint32_t location);
	bool c_initialize(const CInitializer& plan, const ConstPlace& target, uint32_t location, bool inherited = false);
	enum class CArrayInitialization : uint8_t
	{
		InPlace,
		Stored,
		Failed
	};
	CArrayInitialization prepare_c_array(
		const CInitializer& plan, const ConstPlace& target, uint32_t location, bool inherited);
	bool check_c_array_variants(const CArrayConstant& array, uint32_t location);
	bool expand_c_array(ConstValue& array, uint32_t location);
	bool patch_c_array(
		ConstValue& array, const Type* type, syntax::Slice<const CInitializerChild> children, uint32_t location);
	const ConstValue* evaluate_c_array_patch(
		const CArrayConstant& source, const CInitializerChild& child, const Type* type, uint32_t location);
	bool c_initialize_field_spans(const CInitializer& plan, const ConstPlace& target, uint32_t location);
	bool c_select_variant(
		const CInitializerFieldSpans& lane, const ConstPlace& target, uint64_t stride, uint32_t location);
	bool c_select_variant_at(const CInitializerFieldSpans& lane, ConstPlace place, uint32_t location);
	bool c_initialize_rectangles(const CInitializer& plan, const ConstPlace& target, uint32_t location);
	bool c_initialize_shared(const CInitializer& initializer, const ConstPlace& target, uint32_t location,
		uint32_t& entry, PointerMap& saved, std::vector<ConstValue>& values);
	bool initialize_scalar(
		const Type* type, const ConstPlace& target, const syntax::Expr* single, uint32_t location, bool extend = false);
	bool aggregate(const Type* type, const ConstPlace& target, const syntax::BracedInitList& list, uint32_t location);
	bool list_object(
		const ClassEntity* entity, const ConstPlace& target, const syntax::BracedInitList& list, uint32_t location);
	bool aggregate_members(const ClassEntity* entity, const ConstPlace& target, const syntax::BracedInitList& list,
		uint32_t& next, uint32_t location);
	bool aggregate_element(const Type* type, const ConstPlace& target, const syntax::BracedInitList& list,
		uint32_t& next, uint32_t location);
	bool string_array(const Type* type, const ConstPlace& target, const syntax::Expr& literal, uint32_t location);
	bool constructor_call(const FunctionEntity* constructor, const ConstPlace& target,
		const syntax::Slice<syntax::Expr*>& written, uint32_t location);
	bool run_constructor(const FunctionEntity* constructor, const ConstPlace& target, const Argument* arguments,
		uint32_t count, uint32_t location);
	bool argument_place(const Argument& argument, const Type* parameter, ConstPlace& out, uint32_t location);
	bool copy_subobjects(
		const FunctionEntity* function, const ConstPlace& target, const ConstPlace& source, uint32_t location);
	bool subobjects(const FunctionEntity* constructor, const ConstPlace& self, uint32_t location);
	bool member_initialization(const SubobjectInit& init, const ConstPlace& self, uint32_t location);
	bool member_slot(const ConstPlace& object, const VariableEntity* member, ConstPlace& out, uint32_t location);
	void variant_step(ConstPlace& place, const VariableEntity* member);

	// ------------------------------------------------ calls and bodies
	bool call(const syntax::CallExpr& expr, Result& result);
	bool operator_call(const syntax::Expr& expr, Result& result);
	bool operator_object(
		const FunctionEntity* function, const syntax::Expr& expr, ConstPlace& object, uint32_t location);
	bool user_literal(const syntax::LiteralExpr& expr, Result& result);
	bool conversion_call(
		const syntax::Expr& expr, const ExprFacts* facts, const FunctionEntity* function, Result& result);
	bool call_value(const syntax::Expr& expr, ConstValue& out);
	bool call_place(const syntax::Expr& expr, ConstPlace& out);
	bool invoke(const FunctionEntity* function, const ConstPlace* object, const Argument* arguments, uint32_t count,
		Result& result, uint32_t location, const syntax::Expr* assignment_lhs = nullptr);
	bool builtin(
		const FunctionEntity* function, const Argument* arguments, uint32_t count, Result& result, uint32_t location);
	bool bind_parameters(const FunctionEntity* function, const Argument* arguments, uint32_t count, uint32_t location,
		const syntax::Expr* assignment_lhs = nullptr, ConstPlace* receiver = nullptr);
	bool evaluable(const FunctionEntity* function, uint32_t location);
	bool body(const FunctionEntity* function, Result& result, uint32_t location);
	bool invoke_body(const FunctionEntity* function, const ConstPlace* object, size_t first_local, Result& result,
		uint32_t location);
	bool reuse_call(uint64_t steps, size_t depth, uint32_t location);
	size_t suspend_swaps();
	void resume_swaps(size_t active);
	void end_parameters(const FunctionEntity* function, size_t first);
	bool execute(const syntax::Stmt& stmt, Flow& flow);
	bool execute_substatement(const syntax::Stmt& stmt, Flow& flow);
	bool compound(const syntax::CompoundStmt& block, Flow& flow);
	bool declaration(const syntax::Decl& decl);
	bool local_variable(const VariableEntity* variable, const syntax::Initializer* initializer, uint32_t location);
	bool condition(const syntax::Condition& condition, bool& out, uint32_t location);
	bool loop_body(const syntax::Stmt& owner, const syntax::Stmt& body, Flow& flow, bool& leave);
	bool range_for(const syntax::RangeForStmt& stmt, Flow& flow);
	bool switch_statement(const syntax::ConditionalLoopStmt& stmt, Flow& flow);
	bool returned(const syntax::ValueStmt& stmt);
	bool local(const Entity* entity, ConstPlace& out) const;
	Region region() const;
	bool release(const Region& region);

	Analyzer& analyzer_;
	// The evaluation's values (Analyzer::constant_scratch_ from `mark_`,
	// rewound as regions end and when the evaluation ends; results are
	// published).
	Arena& arena_;
	Arena::Mark mark_;
	// The analyzer's stacks (Analyzer::constant_stacks_) from where this
	// evaluation began: an object's slot is its index.
	Stacks& stacks_;
	std::vector<Object>& objects_;
	std::vector<Local>& locals_;
	std::vector<Frame>& frames_;
	const size_t first_object_;
	const size_t first_local_;
	const size_t first_frame_;
	// The swaps an enclosing evaluation had applied (resumed at the end).
	const size_t enclosing_swaps_;
	const uint64_t step_limit_;
	uint64_t steps_;
	std::unique_ptr<ConstantMemo> memo_;
	uint32_t failure_location_;
	const char* failure_;
	// The variable whose initialization is being evaluated, and the value
	// its object is given (it designates itself while being initialized).
	const VariableEntity* constructing_;
	ConstValue* constructing_value_;
	// Switch statements seeking their label: the label to resume at.
	const syntax::Stmt* seeking_;
	const syntax::Stmt* jump_target_ = nullptr;
	// The outermost default argument (or constructor's member
	// initializer) being evaluated: the location the source location
	// builtins report (kNoSourceSite: their own).
	static const uint32_t kNoSourceSite = 0xffffffffu;
	uint32_t source_site_;
	uint32_t source_site_uses_ = 0;
	const FunctionEntity* source_site_function_ = nullptr;
	const FunctionEntity* source_function() const;
	const ConstValue* immediate_result(const syntax::Expr& expr);
	// Preserve the outermost default-use site while evaluating arguments.
	// Entering the called function restores that body's lexical positions.
	struct SourceSite
	{
		SourceSite(uint32_t& current, uint32_t site, bool entering_body = false) : current_(current), saved_(current)
		{
			if (entering_body || current == kNoSourceSite)
				current = site;
		}
		~SourceSite() { current_ = saved_; }
		uint32_t& current_;
		const uint32_t saved_;
	};
	bool incomplete_class_;
	const bool cxx20_;
	// The hypothetical destruction of a constexpr variable considers its
	// non-mutable subobjects to begin their lifetimes in this evaluation.
	bool checking_destruction_ = false;
	// C 6.6p3 permits comma operators only on an unevaluated path.
	bool c_constant_expression_ = false;
	bool c_fold_address_constants_ = false;
	bool c_fold_const_objects_ = false;
	bool c_constexpr_initializer_ = false;
	bool c_static_initializer_ = false;
	// GNU constant_p conditionals permit foldable reference casts in the
	// selected expression. A called function starts its own strict context.
	bool folding_ = false;
	struct Folding
	{
		Folding(bool& current, bool enabled) : current_(current), saved_(current) { current_ = enabled; }
		~Folding() { current_ = saved_; }
		bool& current_;
		const bool saved_;
	};
	// base_search's classes found not to lead to the base sought (per
	// query).
	PointerMap base_misses_;
	// Proven zero aggregate defaults, per evaluation. Cache successes only:
	// a provisional incomplete/default-constructor failure is not a fact.
	PointerMap zero_array_classes_;
	// Lazy shared/owned storage is separate from scratch regions. Scalar
	// evaluations keep the existing arena path without constructing caches.
	mutable std::unique_ptr<ConstantStorage> storage_;
	uint32_t mutable_owner_ = PointerMap::kMissing;
	uint32_t mutable_generation_ = 0;
};

} // namespace sema
