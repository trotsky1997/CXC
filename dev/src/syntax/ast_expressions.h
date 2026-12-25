#pragma once

#include <utility>

#include "lex/gnu_builtins.h"
#include "syntax/ast_types.h"

enum class FundamentalType : uint8_t;
struct StringLiteralValue;

// Syntax tree expressions (see syntax/ast.h).
namespace syntax {

enum class ExprKind : uint8_t
{
	Id,
	Literal,
	KeywordLiteral,
	LabelAddress,
	Paren,
	Binary,
	Assign,
	Conditional,
	Unary,
	Postfix,
	Call,
	FunctionalCast,
	Subscript,
	Member,
	Cast,
	Sizeof,
	SizeofPack,
	TypeTrait,
	New,
	Delete,
	Lambda,
	BracedInit,
	PackExpansion,
	Throw,
	// GNU `({ ... })`.
	Statement,
	// A GNU type trait `__is_class ( type-id )` ... (lex/gnu_builtins.h).
	BuiltinTrait,
	// C++17's fold-expression (a hosted-header extension in C++11 mode).
	Fold,
	// C11 generic selection or GNU C selection by an integer constant.
	Selection,
	Requires,
	// A concept-id has IdExpr's written name and a boolean satisfaction fact.
	Concept,
	Coroutine
};

struct Expr
{
	ExprKind kind;
	// A dependent call in a template signature can begin with empty ordinary lookup.
	mutable bool adl_only = false;
	bool quiet_c_extensions = false;
	bool explicit_c_extension = false;
	uint32_t location;
	// Set once by semantic analysis (in semantics mode): what the
	// expression means. The tree is otherwise immutable (but see
	// MemberExpr::base).
	mutable const sema::ExprFacts* facts = nullptr;
};

struct IdExpr : Expr
{
	Name* name;
};

struct LiteralExpr : Expr
{
	// The literal's source; for a concatenated string literal the pieces
	// separated by single spaces.
	TokenSpelling spelling;
	// Dumped with its token kind (`literal TT_LITERAL:0`), as the course
	// reference prints the lone-literal default of an unnamed `int`
	// template parameter.
	bool token_form = false;
	bool imaginary = false;
	bool floating = false;
	bool has_string_value = false;
	bool bit_int = false;

	const StringLiteralValue* string_value() const;
	uint64_t integer_high_bits() const;
};

struct StringLiteralExpr : LiteralExpr
{
	const StringLiteralValue* value;
};

inline const StringLiteralValue* LiteralExpr::string_value() const
{
	return has_string_value ? static_cast<const StringLiteralExpr*>(this)->value : nullptr;
}

struct FloatingLiteralExpr : LiteralExpr
{
	const uint64_t* bits; // two words in target encoding, low word first
	FundamentalType type;
};

struct BitIntLiteralExpr : LiteralExpr
{
	uint64_t low;
	uint8_t width;
	bool is_unsigned;
};

struct WideBitIntLiteralExpr : BitIntLiteralExpr
{
	uint64_t high;
};

inline uint64_t LiteralExpr::integer_high_bits() const
{
	if (bit_int && static_cast<const BitIntLiteralExpr*>(this)->width > 64)
		return static_cast<const WideBitIntLiteralExpr*>(this)->high;
	return 0;
}

struct ImaginaryLiteralExpr : LiteralExpr
{
	FundamentalType component_type;
	// An integer component or the end of the floating value text.
	uint64_t value;
};

// true, false, nullptr, this.
struct KeywordLiteralExpr : Expr
{
	TokenKind keyword;
};

// GNU labels as values; semantic analysis binds the owning function.
struct LabelAddressExpr : Expr
{
	const Identifier* label;
	mutable const sema::FunctionEntity* function = nullptr;
};

struct ParenExpr : Expr
{
	Expr* inner;
};

struct GenericAssociation
{
	TypeId* type; // null for default
	Expr* expression;
};

enum class SelectionKind : uint8_t
{
	Generic,
	Choose
};

struct SelectionExpr : Expr
{
	Expr* control;
	mutable const Expr* selected = nullptr;
	SelectionKind selection;
};

struct GenericExpr : SelectionExpr
{
	Slice<GenericAssociation> associations;
};

struct ChooseExpr : SelectionExpr
{
	Expr* then_expr;
	Expr* else_expr;
};

enum class RequirementKind : uint8_t
{
	Simple,
	Type,
	Compound,
	Nested
};

struct Requirement
{
	RequirementKind kind;
	bool is_noexcept;
	uint32_t location;
	TypeId* type;
	Expr* expression;
	Name* return_constraint;
};

// Requirements retain their parsed operands; checking an instantiation
// substitutes syntax and consumes semantic facts, never source tokens.
struct RequiresExpr : Expr
{
	ParameterClause* parameters;
	Slice<Requirement> requirements;
	const ParameterClause* pattern_parameters = nullptr;
	Slice<const std::pair<const Identifier*, uint32_t>> parameter_packs = {};
};

// Binary operators including `,`, `.*` and `->*`; Assign uses it too.
struct BinaryExpr : Expr
{
	TokenKind op;
	// Spelled as an alternative token (`and` stays `and` in the dump).
	bool alternative;
	Expr* left;
	Expr* right;
};

struct ConditionalExpr : Expr
{
	Expr* condition;
	Expr* then_expr; // null in GNU C when the true value is the evaluated condition
	Expr* else_expr;
};

// Prefix operators; Postfix (`++`, `--`) uses it too.
struct UnaryExpr : Expr
{
	TokenKind op;
	bool alternative;
	Expr* operand;
};

struct CallExpr : Expr
{
	Expr* callee;
	Slice<Expr*> arguments;
};

// A function-style cast whose type the parser knows (5.2.3): simple type
// keywords (one in C++11; the course also accepts sequences such as
// `unsigned long(e)`), a named type or a decltype-specifier. `braced` holds
// T{...}.
struct FunctionalCastExpr : Expr
{
	// C compound literals retain the full declarator and object lifetime.
	enum CompoundStorage : uint8_t
	{
		Static = 1,
		ThreadLocal = 2,
		Register = 4,
		Constexpr = 8
	};
	const TypeId* compound_type = nullptr;
	mutable bool compound_static = false;
	// A GNU C static aggregate copies this literal's checked initializers.
	mutable bool compound_static_copy = false;
	uint8_t compound_storage = 0;
	bool compound_has(CompoundStorage storage) const { return (compound_storage & storage) != 0; }
	Slice<DeclSpecifier> type;
	Slice<Expr*> arguments;
	BracedInitList* braced;
	// Semantics mode: a parenthesized expression-list that
	// aggregate-initializes the class (the course's direct aggregate
	// construction, as C++20's P0960), as the braced list the analysis made
	// of it; and the list the object is initialized from.
	mutable const BracedInitList* aggregate = nullptr;
	const BracedInitList* list() const { return braced != nullptr ? braced : aggregate; }
};

struct SubscriptExpr : Expr
{
	Expr* base;
	// An expression or braced-init-list in the historical single-index
	// representation. C++23 multi-argument/expansion syntax is retained
	// separately; index names its first written argument for legacy
	// syntax visitors. Such a list is rejected before semantic lowering.
	Expr* index;
	Slice<Expr*> multi_arguments = {};
	bool extended_subscript = false;
};

struct MemberExpr : Expr
{
	// OP_DOT or OP_ARROW.
	TokenKind op;
	// For E1->E2 with E1 of class type, semantic analysis replaces E1 by
	// the call E1.operator->() it builds (13.5.6).
	Expr* base;
	Name* member;
};

struct CastExpr : Expr
{
	// KW_STATIC_CAST, KW_DYNAMIC_CAST, KW_REINTERPET_CAST, KW_CONST_CAST, or
	// OP_LPAREN for a C-style cast.
	TokenKind cast;
	TypeId* type;
	Expr* operand;
};

struct SizeofExpr : Expr
{
	TypeId* type;
	Expr* operand;
	// The operand was parenthesized: `sizeof(expr)`.
	bool parenthesized;
};

struct SizeofPackExpr : Expr
{
	const Identifier* pack;
};

// typeid, alignof and the noexcept operator.
struct TypeTraitExpr : Expr
{
	TokenKind keyword;
	bool c_standard_alignof;
	TypeId* type;
	Expr* operand;
};

struct NewExpr : Expr
{
	bool global;
	bool has_placement;
	bool parenthesized_type;
	Slice<Expr*> placement;
	TypeId* type;
	Initializer* initializer;
	// Set by semantic analysis: the constructor that initializes the
	// allocated class object (each element of an array), if any (the
	// facts' entity is the allocation function), and an array's element
	// count, the first bound (null for a single object).
	mutable const sema::FunctionEntity* constructor = nullptr;
	mutable const Expr* count = nullptr;
	// The deallocation function freeing the storage when an element's
	// construction throws (5.3.4p19-p20), for an array of class objects.
	mutable const sema::FunctionEntity* deallocation = nullptr;
	mutable uint32_t implicit_alignment = 0;
};

struct DeleteExpr : Expr
{
	bool global;
	bool array;
	Expr* operand;
};

struct LambdaCapture
{
	// Identifier capture by copy/reference, KW_THIS, or OP_STAR for *this.
	TokenKind kind;
	bool by_reference;
	bool pack;
	const Identifier* name;
	Initializer* initializer;
};

struct LambdaConstraints
{
	Expr* head = nullptr;
	Expr* trailing = nullptr;
};

struct LambdaExpr : Expr
{
	// OP_AMP or OP_ASS when has_default.
	TokenKind capture_default;
	bool has_default : 1;
	bool has_declarator : 1;
	bool is_mutable : 1;
	bool is_constexpr : 1;
	bool is_consteval : 1;
	bool has_noexcept : 1;
	// A dynamic-exception-specification, its type-ids in throw_types.
	bool has_throw : 1;
	// Packed flags leave the explicit source count in the existing flag block.
	uint32_t explicit_template_parameter_count = 0;
	Slice<LambdaCapture> captures;
	ParameterClause* parameters;
	Expr* noexcept_operand;
	Slice<TypeId*> throw_types;
	TypeId* trailing;
	CompoundStmt* body;
	// GNU attributes of the lambda-declarator (noinline, used, pure, const:
	// the call operator's).
	Attribute* attributes = nullptr;
	// The unit token ordinals of the parameter clause's `(` (the body's
	// when there is none) and of the body's `{`: the closure's LowIR name
	// (ProgramLowering::append_closure_label).
	uint32_t clause_token = 0;
	uint32_t body_token = 0;
	// The explicit and invented template parameters of the call operator.
	TemplateParameterList* template_parameters = nullptr;
	// Only constrained lambda declarators allocate this payload.
	LambdaConstraints* constraints = nullptr;
	// Generic lambda parameters keep their written auto specifiers above;
	// this signature replaces each auto with its invented template type.
	ParameterClause* generic_parameters = nullptr;
	// An instantiation's copy whose parameter clause expanded function
	// parameter packs: the clause it copied, and each pack's name and
	// number of elements (see Analyzer::function_pack_scope).
	const ParameterClause* pattern_parameters = nullptr;
	Slice<const std::pair<const Identifier*, uint32_t>> parameter_packs =
		Slice<const std::pair<const Identifier*, uint32_t>>();
};

struct CDesignator
{
	union
	{
		const Identifier* member; // index is null
		Expr* range_end;          // array designator, null for a single index
	};
	Expr* index;
	uint32_t location;
};

struct CDesignatedEntry
{
	Slice<CDesignator> path;
	uint32_t element;
};

struct BracedInitList : Expr
{
	Slice<Expr*> elements;
	bool trailing_comma;
	bool has_c_designators = false;
	// Designated initializers (hosted compilations): each element's
	// designator `.member`, null for one without; null when none has one.
	// The analysis rewrites a class's designated list into the equivalent
	// list in member order (see Analyzer::designated_list), recording a
	// union's designated member.
	const Identifier** designators = nullptr;
	// C designations in source order, with entries only for written paths.
	Slice<CDesignatedEntry> c_designators = {};
	mutable const sema::DataMember* union_member = nullptr;
	// A same-class prvalue selected to initialize this list's result object.
	mutable const Expr* result_source = nullptr;
};

inline const Expr& ArrayCopySource(const Initializer& initializer)
{
	if (initializer.kind == InitializerKind::Parenthesized)
		return *initializer.arguments[0];
	const Expr* source = initializer.expression;
	return source->kind == ExprKind::BracedInit ? *static_cast<const BracedInitList*>(source)->elements[0] : *source;
}

struct PackExpansionExpr : Expr
{
	Expr* pattern;
};

// `( pattern op ... )`, `( ... op pattern )`, `( pattern op ... op init )`
// or `( init op ... op pattern )` (C++17's 5.1.6): an instantiation expands
// it into the operator's applications over the pack's elements (see
// syntax/ast_clone.cpp), so analysis meets it only in a template's
// definition.
struct FoldExpr : Expr
{
	TokenKind op;
	Expr* pattern;
	// The binary fold's other operand, else null.
	Expr* init;
	// The pattern is the left operand (a right fold: E1 op (... op En)).
	bool right;
	// Substitution has proved that a unary fold has no elements and
	// its operator has no empty-pack identity. Distinguish it from a
	// fold not yet expanded, or one which never named a pack.
	bool invalid_empty = false;
};

struct ThrowExpr : Expr
{
	Expr* operand;
};

struct CoroutineExpr : Expr
{
	TokenKind operation;
	Expr* operand;
};

// A GNU type trait or transform: its type-ids (an instantiation's copy has
// its pack expansions expanded). The analysis also makes Declval operands
// of a semantic `type` (no type-ids) when it checks a trait.
struct BuiltinTraitExpr : Expr
{
	GnuTrait trait;
	Slice<TypeId*> types;
	const sema::Type* type;
	// IntegerPack: N.
	Expr* operand;
};

// A GNU statement expression `( compound-statement )` inside a function:
// the block's statements in order; when the last is an expression
// statement, its value (lvalue-to-rvalue, array and function decay; a
// class object copy-initialized) is the expression's prvalue, else it is
// void.
struct StatementExpr : Expr
{
	CompoundStmt* body;
};

} // namespace syntax
