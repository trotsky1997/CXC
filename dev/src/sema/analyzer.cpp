#include "sema/native_module_import.h"
#include "sema/ordinary_module_events.h"
#include "driver/native_module_bmi.h"
#include "native/link/runtime_library.h"
#include "sema/analyzer.h"
#include "sema/pretty_function.h"

#include <algorithm>
#include <cstring>
#include <string>

#include "lex/identifier_table.h"
#include "preprocess/preprocessor.h"
#include "support/stack_budget.h"
#include "support/source_language_is_c.h"

namespace sema {

namespace {

bool IsNamespaceBinding(const Binding* binding)
{
	return binding != nullptr &&
		(binding->kind == BindingKind::Namespace || binding->kind == BindingKind::NamespaceAlias);
}

// A non-type template parameter's name: its declarator-id's.
const Identifier* TemplateParameterName(const syntax::TemplateParameter& parameter)
{
	for (const syntax::Declarator* declarator = parameter.declarator; declarator != nullptr;
		declarator = declarator->nested)
	{
		if (declarator->name != nullptr && !declarator->name->qualified() &&
			declarator->name->last().kind == syntax::NameComponentKind::Identifier)
			return declarator->name->last().identifier;
	}
	return nullptr;
}

} // namespace

SemanticGraph::SemanticGraph(bool plain_char_unsigned, target_model::Target target)
	: types(arena, plain_char_unsigned, target), names(arena), global(nullptr), root_demands(nullptr),
	  last_root_demand(nullptr), local_types(0), scopes(0), bindings(0), entities(0), constant_evaluations(0),
	  constant_steps(0), expressions(0), conversions(0), resolutions(0), candidates(0), specializations(0), demands(0),
	  override_steps(0), virtual_slots(0), instantiated_classes(0), instantiated_functions(0),
	  instantiated_arguments(0), instantiated_variables(0), value_substitutions(0), partial_candidates(0),
	  substitution_failures(0), base_steps(0), nontrivial_destructors(0)
{}

Analyzer::Analyzer(SemanticGraph& graph, IdentifierTable& identifiers, AnalysisMode mode)
	: graph_(graph), mode_(mode), types_(graph.types), names_(graph.names), identifiers_(identifiers),
	  arena_(graph.arena), class_depth_(0), template_depth_(0), anonymous_enums_(0), suppress_implicit_(false),
	  current_access_(TokenKind::KW_PUBLIC), member_scope_(nullptr), expression_scope_(nullptr), naming_class_(nullptr),
	  last_prefix_(NamePrefix{ nullptr, nullptr }), declaration_class_(nullptr), redeclared_(false),
	  lone_class_attributes_(nullptr), access_deferral_(nullptr), base_object_(nullptr), c_source_(false),
	  c_language_(false), linkage_extern_(false), linkage_specified_(false), stack_base_(0),
	  stack_budget_(stack_budget_bytes()), empty_count_(0), max_empty_offset_(0), empty_record_limit_(0),
	  empty_record_tail_(0), layout_budget_(0), conflict_root_(nullptr),
	  conflict_hint_(EmptySubobject{ nullptr, 0, false }), conversions_(graph.types), body_(nullptr),
	  demanding_(nullptr), demand_epoch_(0), root_epoch_(0), current_epoch_(0), unevaluated_(0),
	  potentially_throwing_(0), candidate_epoch_(0), association_epoch_(0), empty_list_epoch_(0), conversion_count_(0)
{
	constructor_key_ = special_key("<constructor>");
	destructor_key_ = special_key("~");
	conversion_key_ = special_key("operator <conversion>");
	nullptr_t_ = special_key("nullptr_t");
	func_ = special_key("__func__");
	function_name_ = special_key("__FUNCTION__");
	pretty_function_ = special_key("__PRETTY_FUNCTION__");
	complex_keys_[0] = special_key("_Complex");
	complex_keys_[1] = special_key("__complex__");
	complex_keys_[2] = special_key("__complex");
	int128_key_ = special_key("__int128");
	assign_key_ = special_key("operator=");
	new_array_key_ = special_key("operatornew[]");
	delete_array_key_ = special_key("operatordelete[]");
	this_key_ = special_key("this");
	decltype_key_ = special_key("decltype(...)");
	value_key_ = special_key("value(...)");
	final_key_ = special_key("final");
	override_key_ = special_key("override");
	std_key_ = special_key("std");
	initializer_list_key_ = special_key("initializer_list");
	bad_alloc_key_ = special_key("bad_alloc");
	type_pack_element_key_ = special_key("__type_pack_element");
	TemplateParameterEntity* placeholder = new_entity<TemplateParameterEntity>(
		EntityKind::TemplateParameter, special_key("auto"), nullptr, nullptr);
	auto_placeholder_ = types_.named(TypeKind::TemplateParameter, placeholder);
	placeholder->type = auto_placeholder_;
	placeholder = new_entity<TemplateParameterEntity>(
		EntityKind::TemplateParameter, special_key("decltype(auto)"), nullptr, nullptr);
	decltype_auto_placeholder_ = types_.named(TypeKind::TemplateParameter, placeholder);
	placeholder->type = decltype_auto_placeholder_;
	pending_prototype_ = PendingPrototype{ nullptr, nullptr };
	completer_.analyzer = this;
	conversions_.set_completer(&completer_);
}

void Analyzer::set_source_language(const PreprocessorOptions& options)
{
	c_source_ = cxc::support::source_is_c(options.language);
	c_before_c99_ = c_source_ && options.c_edition < CEdition::C99;
	c23_ = c_source_ && options.c_edition >= CEdition::C23;
	c_pedantic_ = c_source_ && options.extension_warnings != ExtensionWarnings::Disabled;
	c_ms_anonymous_structs_ = c_source_ && options.ms_anonymous_structs;
	c_freestanding_ = options.c_freestanding;
	short_wchar_ = options.short_wchar;
	c_language_ = c_source_;
	conversions_.set_c_source(c_source_, options.gnu_c(), c_before_c99_, c23_);
	if (c23_)
		conversions_.set_c23_tag_lookup(&names_, &aligned_variables_);
	names_.set_c_source(c_source_);
}

void Analyzer::analyze(const syntax::TranslationUnit& unit,
    const std::vector<NativeModuleImportSpec>* imports,
    std::vector<NativeModuleImportBinding>* imported_bindings,
    std::vector<NativeModuleImportCall>* imported_calls)
{
    begin_analysis(unit, imports, imported_bindings, imported_calls);
    finish_analysis();
}

void Analyzer::begin_prefix(syntax::Slice<syntax::Decl*> list)
{
    syntax::TranslationUnit unit{};
    unit.declarations = list;
    begin_analysis(unit, nullptr, nullptr, nullptr);
}

void Analyzer::finish_suffix(syntax::Slice<syntax::Decl*> list)
{
    char marker;
    stack_base_ = reinterpret_cast<uintptr_t>(&marker);
    declarations(list, graph_.global);
    finish_analysis();
}

void Analyzer::begin_analysis(const syntax::TranslationUnit& unit,
    const std::vector<NativeModuleImportSpec>* imports,
    std::vector<NativeModuleImportBinding>* imported_bindings,
    std::vector<NativeModuleImportCall>* imported_calls)
{
	char marker;
	stack_base_ = reinterpret_cast<uintptr_t>(&marker);
	NamespaceEntity* global = new_entity<NamespaceEntity>(EntityKind::Namespace, nullptr, nullptr, nullptr);
	Scope* scope = new_scope(ScopeKind::Namespace, nullptr, nullptr, global, "<global>");
	global->scope = scope;
	graph_.global = scope;
	// The course grammar's fundamental type name `nullptr_t` (std::nullptr_t
	// in a hosted library) is predeclared, without a line of its own.
	if (!c_source_)
	{
		Entity* predeclared = new_entity<Entity>(
			EntityKind::Typedef, nullptr_t_, scope, types_.fundamental(FundamentalType::NullptrT));
		Binding* binding = new_binding(BindingKind::TypeAlias, nullptr_t_, predeclared, predeclared->type);
		binding->hidden = true;
		declare_in(scope, binding);
	}

	// GCC's 128-bit integer types by their predeclared names: `__int128`
	// (a keyword there, a type name here) and the typedef names __int128_t
	// and __uint128_t; its extended floating types' keywords alike, and
	// Clang's __bf16.
	const struct
	{
		const char* spelling;
		FundamentalType type;
	} wide[] = { { "__int128", FundamentalType::Int128 }, { "__int128_t", FundamentalType::Int128 },
		{ "__uint128_t", FundamentalType::UnsignedInt128 }, { "_Float16", FundamentalType::Float16 },
		{ "_Float32", FundamentalType::Float32 }, { "_Float64", FundamentalType::Float64 },
		{ "_Float128", FundamentalType::Float128 }, { "_Float32x", FundamentalType::Float32x },
		{ "_Float64x", FundamentalType::Float64x }, { "__float128", FundamentalType::GnuFloat128 },
		{ "__bf16", FundamentalType::BFloat16 }, { "__fp16", FundamentalType::StorageHalf } };
	for (const auto& name : wide)
	{
		const Identifier* identifier = special_key(name.spelling);
		Entity* wide_type = new_entity<Entity>(EntityKind::Typedef, identifier, scope, types_.fundamental(name.type));
		Binding* wide_binding = new_binding(BindingKind::TypeAlias, identifier, wide_type, wide_type->type);
		wide_binding->hidden = true;
		declare_in(scope, wide_binding);
	}
	// The builtin functions (`__builtin_abort` ...) are declared when first
	// named (analyzer_builtins.cpp).
	const Type* void_pointer = types_.pointer(types_.fundamental(FundamentalType::Void));
	// 3.7.4p2: void* operator new(std::size_t), void* operator
	// new[](std::size_t), void operator delete(void*) noexcept and void
	// operator delete[](void*) noexcept.
	const Type* size_type = types_.fundamental(FundamentalType::UnsignedLongInt);
	const Type* allocate_type = types_.function(void_pointer, &size_type, 1, false, 0, RefQualifier::None);
	const Type* free_type = types_.function(
		types_.fundamental(FundamentalType::Void), &void_pointer, 1, false, 0, RefQualifier::None);
	predeclare_allocation(TokenKind::KW_NEW, false, allocate_type, AllocationRole::New, scope);
	predeclare_allocation(TokenKind::KW_NEW, true, allocate_type, AllocationRole::NewArray, scope);
	predeclare_allocation(TokenKind::KW_DELETE, false, free_type, AllocationRole::Delete, scope);
	predeclare_allocation(TokenKind::KW_DELETE, true, free_type, AllocationRole::DeleteArray, scope);
	root_epoch_ = ++demand_epoch_;
	current_epoch_ = root_epoch_;
    if(imports) {
        if(!imported_bindings||!imported_calls||c_source_)
            error(0,"invalid native module importer analysis input");
        native_import_calls_=imported_calls;
        imported_calls->clear();imported_bindings->clear();
        predeclare_native_imports(*imports,*imported_bindings,scope);
    }
    if(ordinary_module_) {
        uint32_t index=0;
        for(const auto* d:unit.declarations) {
            ordinary_module_->boundary(index++,graph_);
            declaration(*d,scope);
        }
        ordinary_module_->boundary(index,graph_);
    } else declarations(unit.declarations, scope);
}

void Analyzer::finish_analysis()
{
    char marker;
    stack_base_ = reinterpret_cast<uintptr_t>(&marker);
	if (c_source_)
	{
		finish_c_tentative_definitions();
		finish_c_function_constraints();
	}
	// The rules decided once every class of the unit is complete (PA6's
	// types too: an unused member's noexcept-specification is valid).
	if (!semantic())
		check_pending_exceptions();
	if (semantic())
	{
		check_defaulted_constexprs();
		check_pending_exceptions();
		// 14.7.2p5: an explicit instantiation definition's function has its
		// template's (or its class template's member's) definition in the
		// unit, before or after it (a deleted one has its definition).
		for (const NamedInstantiation& named : named_instantiations_)
		{
			const FunctionEntity* function = named.function;
			const bool deleted = function->deleted || (function->primary != nullptr && function->primary->deleted) ||
				(PatternOf(function) != nullptr && PatternOf(function)->deleted);
			if (!deleted && !InstantiationSuppressed(function) && !instantiate_definition(function))
				error(named.location,
					"an explicit instantiation definition of a function whose definition is not available");
		}
		// 14.6.4.1p8: the end of the unit is a point of instantiation of
		// each odr-used specialization, whose definition is required
		// (14.7.1p3) whether or not the unit emits it; instantiating one
		// may demand more.
		for (size_t i = 0; i < demanded_definitions_.size(); ++i)
		{
			// An implicitly declared or first-declaration-defaulted member
			// is implicitly defined (12.8p13), as the lowering synthesizes
			// it: no template definition to instantiate.
			const FunctionEntity* function = demanded_definitions_[i];
			if (!function->deleted && !function->implicit && !function->defaulted && !InstantiationSuppressed(function))
				instantiate_definition(function);
		}
		check_immediate_names();
	}
}

// Seed the very same canonical TypeTable and namespace NameLookup that
// source declarations use. These are imported undefined C-linkage entities,
// not source text or fabricated bodies; their provenance is retained.
void Analyzer::predeclare_native_imports(const std::vector<NativeModuleImportSpec>& imports,
    std::vector<NativeModuleImportBinding>& bindings,Scope* scope)
{
    if(imports.empty()||imports.size()>4096)error(0,"invalid native module importer binding budget");
    for(const auto& spec:imports) {
        const auto* r=spec.record;
        if(!r||r->name.empty()||r->name!=r->symbol||r->parameters.size()>64||
           r->name=="main"||native::runtime_provides(r->name.c_str()))
            error(spec.location,"invalid native module imported symbol identity");
        auto scalar=[&](uint8_t tag,bool result)->const Type* {
            switch(tag) {
                case 0: if(result)return types_.fundamental(FundamentalType::Void);break;
                case 1:return types_.fundamental(FundamentalType::Int);
                case 2:return types_.fundamental(FundamentalType::UnsignedInt);
                case 3:return types_.fundamental(FundamentalType::Bool);
            }
            error(spec.location,"invalid native module imported scalar type");return nullptr;
        };
        const Identifier* name=special_key(r->name.c_str());
        if(names_.find(scope,name)||native_import_names_.find(name)!=PointerMap::kMissing)
            error(spec.location,"duplicate or conflicting native module imported function name");
        const Type* result=scalar(r->result,true);
        std::vector<const Type*> params;
        params.reserve(r->parameters.size());for(auto tag:r->parameters)params.push_back(scalar(tag,false));
        const Type* exception=r->is_noexcept?types_.value(types_.fundamental(FundamentalType::Bool),1):nullptr;
        const Type* type=types_.function(result,params.data(),static_cast<uint32_t>(params.size()),false,0,
                                        RefQualifier::None,exception);
        FunctionEntity* fn=new_entity<FunctionEntity>(EntityKind::Function,name,scope,type);
        fn->signature=signature_of(type);fn->label=name->spelling;fn->c_linkage=true;
        fn->nothrow=r->is_noexcept;fn->exception_spec=r->is_noexcept;
        Binding* bound=new_binding(BindingKind::Function,name,fn,type);
        declare_in(scope,bound);print_in(scope,bound);
        c_function_index_.set(name,static_cast<uint32_t>(c_functions_.size()));c_functions_.push_back(fn);
        native_import_names_.set(name,spec.location);native_import_entities_.set(fn,spec.location);
        bindings.push_back({r,bound,spec.location});
    }
}

void Analyzer::predeclare_allocation(TokenKind op, bool array, const Type* type, AllocationRole role, Scope* scope)
{
	const std::string spelling = std::string("operator") + TokenKindSpelling(op) + (array ? "[]" : "");
	const Identifier* name = special_key(spelling.c_str());
	FunctionEntity* function = new_entity<FunctionEntity>(EntityKind::Function, name, scope, type);
	const std::string label = std::string("operator ") + TokenKindSpelling(op) + (array ? "[]" : "");
	function->label = copy_label(label.data(), label.size());
	function->signature = signature_of(type);
	function->is_operator = true;
	function->operator_token = op;
	function->operator_array = array;
	function->nothrow = op == TokenKind::KW_DELETE;
	function->exception_spec = true;
	function->allocation = role;
	Binding* binding = new_binding(BindingKind::Function, name, function, type);
	binding->hidden = true;
	declare_in(scope, binding);
}

// ------------------------------------------------------ graph construction

Scope* Analyzer::new_scope(ScopeKind kind, Scope* parent, Scope* print_parent, Entity* entity, const char* label)
{
	Scope* scope = static_cast<Scope*>(arena_.allocate(sizeof(Scope), alignof(Scope)));
	std::memset(static_cast<void*>(scope), 0, sizeof(Scope));
	scope->kind = kind;
	scope->dumped = true;
	scope->lists = kind == ScopeKind::TemplateParameters ? 1 : 0;
	scope->id = graph_.scopes++;
	scope->parent = parent;
	scope->has_parameter_packs = parent != nullptr && parent->has_parameter_packs;
	scope->entity = entity;
	scope->label = label;
	if (kind == ScopeKind::Block && parent != nullptr)
		scope->initialized_at_entry = parent->initialized;
	if (print_parent != nullptr)
		attach_scope(scope, print_parent);
	return scope;
}

void Analyzer::attach_scope(Scope* scope, Scope* print_parent)
{
	if (print_parent->last_child == nullptr)
		print_parent->children = scope;
	else
		print_parent->last_child->next_sibling = scope;
	print_parent->last_child = scope;
}

Binding* Analyzer::new_binding(BindingKind kind, const Identifier* name, Entity* entity, const Type* type)
{
	Binding* binding = static_cast<Binding*>(arena_.allocate(sizeof(Binding), alignof(Binding)));
	std::memset(static_cast<void*>(binding), 0, sizeof(Binding));
	binding->kind = kind;
	binding->name = name;
	binding->entity = entity;
	binding->type = type;
	binding->ordinal = ++graph_.bindings;
	return binding;
}

template<typename T>
T* Analyzer::new_entity(EntityKind kind, const Identifier* name, Scope* owner, const Type* type)
{
	T* entity = static_cast<T*>(arena_.allocate(sizeof(T), alignof(T)));
	std::memset(static_cast<void*>(entity), 0, sizeof(T));
	entity->kind = kind;
	entity->name = name;
	entity->owner = owner;
	entity->type = type;
	++graph_.entities;
	return entity;
}

template NamespaceEntity* Analyzer::new_entity<NamespaceEntity>(EntityKind, const Identifier*, Scope*, const Type*);
template NamespaceAliasEntity* Analyzer::new_entity<NamespaceAliasEntity>(
	EntityKind, const Identifier*, Scope*, const Type*);
template ClassEntity* Analyzer::new_entity<ClassEntity>(EntityKind, const Identifier*, Scope*, const Type*);
template EnumEntity* Analyzer::new_entity<EnumEntity>(EntityKind, const Identifier*, Scope*, const Type*);
template VariableEntity* Analyzer::new_entity<VariableEntity>(EntityKind, const Identifier*, Scope*, const Type*);
template CAnonymousField* Analyzer::new_entity<CAnonymousField>(EntityKind, const Identifier*, Scope*, const Type*);
template TemplateParameterObject* Analyzer::new_entity<TemplateParameterObject>(
	EntityKind, const Identifier*, Scope*, const Type*);
template PredefinedNameEntity* Analyzer::new_entity<PredefinedNameEntity>(
	EntityKind, const Identifier*, Scope*, const Type*);
template BindingEntity* Analyzer::new_entity<BindingEntity>(EntityKind, const Identifier*, Scope*, const Type*);
template FunctionEntity* Analyzer::new_entity<FunctionEntity>(EntityKind, const Identifier*, Scope*, const Type*);
template EnumeratorEntity* Analyzer::new_entity<EnumeratorEntity>(EntityKind, const Identifier*, Scope*, const Type*);
template WideEnumeratorEntity* Analyzer::new_entity<WideEnumeratorEntity>(
	EntityKind, const Identifier*, Scope*, const Type*);
template TemplateParameterEntity* Analyzer::new_entity<TemplateParameterEntity>(
	EntityKind, const Identifier*, Scope*, const Type*);
template Entity* Analyzer::new_entity<Entity>(EntityKind, const Identifier*, Scope*, const Type*);
template AliasTemplateEntity* Analyzer::new_entity<AliasTemplateEntity>(
	EntityKind, const Identifier*, Scope*, const Type*);
template ConceptEntity* Analyzer::new_entity<ConceptEntity>(EntityKind, const Identifier*, Scope*, const Type*);
template ConstraintPredicate* Analyzer::new_entity<ConstraintPredicate>(
	EntityKind, const Identifier*, Scope*, const Type*);

const char* Analyzer::copy_label(const char* text, size_t length)
{
	return arena_.copy_string(text, length);
}

void Analyzer::set_cxx_edition(uint8_t edition, bool diagnose_extensions)
{
	cxx_edition_ = edition;
	cxx14_ = edition >= 14;
	cxx17_ = edition >= 17;
	cxx20_ = edition >= 20;
	strict_cxx11_ = edition == 11 && diagnose_extensions;
	if (cxx20_)
		types_.enable_char8();
}

const Identifier* Analyzer::special_key(const char* spelling)
{
	return identifiers_.intern(spelling, static_cast<uint32_t>(std::strlen(spelling)));
}

void Analyzer::error(uint32_t location, const char* message) const
{
	// One found in types (a substitution's) has no location of its own.
	throw SemanticError(location != 0 ? location : substitution_location_, message);
}

const char Analyzer::kDeferredCall[] = "a deferred call of a reserved builtin";

void Analyzer::defer_reserved_call(uint32_t location)
{
	failure_ = SubstitutionFailure{ kDeferredCall, location, false };
}

bool Analyzer::substitution_error(uint32_t location, const char* message, bool transient)
{
	if (soft_substitution_ == 0)
		error(location, message);
	if (failure_.message == nullptr)
		failure_ = SubstitutionFailure{ message, location, transient };
	failure_.transient = failure_.transient || transient;
	return false;
}

bool Analyzer::stack_half_used() const
{
	char marker;
	return stack_bytes_used(stack_base_, reinterpret_cast<std::uintptr_t>(&marker)) > stack_budget_ / 2;
}

Scope* Analyzer::default_parameter_declaration_scope(Scope* scope)
{
	while (scope->kind == ScopeKind::TemplateParameters || scope->default_parameters)
		scope = scope->default_parameters ? names_.default_parameter_root(scope)->parent : scope->parent;
	return scope;
}

Scope* Analyzer::enclosing_namespace(Scope* scope)
{
	while (scope->kind != ScopeKind::Namespace)
		scope = scope->parent;
	return scope;
}

bool Analyzer::encloses(const Scope* outer, const Scope* inner)
{
	for (; inner != nullptr; inner = inner->parent)
	{
		if (inner == outer)
			return true;
	}
	return false;
}

// ------------------------------------------------------------ declarations

void Analyzer::declarations(const syntax::Slice<syntax::Decl*>& list, Scope* scope)
{
	for (const syntax::Decl* decl : list)
		declaration(*decl, scope);
}

void Analyzer::declaration(const syntax::Decl& decl, Scope* scope)
{
    OrdinaryModuleEvents::Frame frame(ordinary_module_ && scope->kind==ScopeKind::Namespace
                                      ? ordinary_module_ : nullptr,decl);
	check_stack(decl.location);
	switch (decl.kind)
	{
	case syntax::DeclKind::Empty:
		return;
	case syntax::DeclKind::Asm:
		return asm_declaration(static_cast<const syntax::AsmDecl&>(decl), scope);
	case syntax::DeclKind::Access:
		current_access_ = static_cast<const syntax::AccessDecl&>(decl).access;
		return;
	case syntax::DeclKind::Namespace:
		return namespace_definition(static_cast<const syntax::NamespaceDecl&>(decl), scope);
	case syntax::DeclKind::NamespaceAlias:
		return namespace_alias(static_cast<const syntax::NamespaceAliasDecl&>(decl), scope);
	case syntax::DeclKind::UsingDirective:
		return using_directive(static_cast<const syntax::UsingDecl&>(decl), scope);
	case syntax::DeclKind::UsingDeclaration:
		return using_declaration(static_cast<const syntax::UsingDecl&>(decl), scope);
	case syntax::DeclKind::Alias:
		return alias_declaration(static_cast<const syntax::AliasDecl&>(decl), scope);
	case syntax::DeclKind::ExplicitInstantiation:
		return explicit_instantiation(static_cast<const syntax::ExplicitInstantiationDecl&>(decl), scope);
	case syntax::DeclKind::ConstrainedTemplate:
	case syntax::DeclKind::Template:
		return template_declaration(static_cast<const syntax::TemplateDecl&>(decl), scope);
	case syntax::DeclKind::Concept:
		return concept_declaration(static_cast<const syntax::ConceptDecl&>(decl), scope);
	case syntax::DeclKind::Class:
	case syntax::DeclKind::Enum:
	{
		// A lone class or enum specifier is a simple-declaration without
		// declarators.
		syntax::DeclSpecifier specifier = syntax::DeclSpecifier();
		if (decl.kind == syntax::DeclKind::Class)
			specifier = static_cast<const syntax::ClassDecl&>(decl).specifier;
		else
		{
			specifier.kind = syntax::DeclSpecKind::Enum;
			specifier.location = decl.location;
			specifier.enum_specifier = static_cast<const syntax::EnumDecl&>(decl).enum_specifier;
		}
		syntax::SimpleDecl simple = syntax::SimpleDecl();
		simple.kind = syntax::DeclKind::Simple;
		simple.location = decl.location;
		simple.specifiers = syntax::Slice<syntax::DeclSpecifier>{ &specifier, 1 };
		simple.declarators = syntax::Slice<syntax::InitDeclarator>{ nullptr, 0 };
		return simple_declaration(simple, scope);
	}
	case syntax::DeclKind::StaticAssert:
		return static_assertion(static_cast<const syntax::StaticAssertDecl&>(decl), scope);
	case syntax::DeclKind::SpecialMember:
		if (cxx20_ && abbreviated_declaration(decl, scope))
			return;
		return special_member(static_cast<const syntax::SpecialMemberDecl&>(decl), scope);
	case syntax::DeclKind::Function:
		if (cxx20_ && abbreviated_declaration(decl, scope))
			return;
		return function_definition(static_cast<const syntax::FunctionDecl&>(decl), scope);
	case syntax::DeclKind::DeductionGuide:
		return deduction_guide_declaration(static_cast<const syntax::DeductionGuideDecl&>(decl), scope);
	case syntax::DeclKind::Simple:
		if (cxx20_ && abbreviated_declaration(decl, scope))
			return;
		return simple_declaration(static_cast<const syntax::SimpleDecl&>(decl), scope);
	case syntax::DeclKind::Linkage:
	{
		// 7.5: the declarations get the named language linkage; a single
		// declaration is also treated as extern (p7).
		const syntax::LinkageDecl& linkage = static_cast<const syntax::LinkageDecl&>(decl);
		const bool saved_c = c_language_;
		const bool saved_extern = linkage_extern_;
		const bool saved_specified = linkage_specified_;
		c_language_ = linkage.language.length == 1 && linkage.language.text[0] == 'C';
		linkage_extern_ = !linkage.braced;
		linkage_specified_ = true;
		declarations(linkage.declarations, scope);
		c_language_ = saved_c;
		linkage_extern_ = saved_extern;
		linkage_specified_ = saved_specified;
		return;
	}
	case syntax::DeclKind::BitField:
		return simple_declaration(static_cast<const syntax::BitFieldDecl&>(decl), scope);
	}
}

void Analyzer::namespace_definition(const syntax::NamespaceDecl& decl, Scope* scope)
{
	if (scope->kind != ScopeKind::Namespace)
		error(decl.location, "a namespace can only be defined in a namespace");
	NamespaceEntity* parent = static_cast<NamespaceEntity*>(scope->entity);
	const Identifier* key = decl.name != nullptr ? decl.name : special_key("<unnamed namespace>");
	Scope* target = nullptr;
	if (const NameEntry* entry = names_.find(scope, key))
	{
		// An extension of an original namespace-definition of this
		// declarative region (7.3.1p2); an alias names a namespace but is not
		// one (7.3.2), and no other entity may share the name.
		if (entry->type != nullptr && entry->type->kind == BindingKind::Namespace)
		{
			NamespaceEntity* existing = static_cast<NamespaceEntity*>(entry->type->entity);
			if (decl.is_inline && !existing->is_inline)
				error(decl.location, "an extension cannot make a namespace inline");
			target = existing->scope;
		}
		else if (entry->type != nullptr || entry->value != nullptr)
			error(decl.location,
				entry->type != nullptr && entry->type->kind == BindingKind::NamespaceAlias
					? "a namespace alias cannot be extended"
					: "namespace name conflicts with an earlier declaration");
	}
	if (target == nullptr)
	{
		NamespaceEntity* entity = new_entity<NamespaceEntity>(EntityKind::Namespace, decl.name, scope, nullptr);
		entity->depth = parent->depth + 1;
		entity->is_inline = decl.is_inline;
		entity->internal = decl.name == nullptr || parent->internal;
		agree_block_linkage(entity, false, entity->internal, decl.location);
		target = new_scope(
			ScopeKind::Namespace, scope, scope, entity, decl.name != nullptr ? decl.name->spelling : "<unnamed>");
		entity->scope = target;
		Binding* binding = new_binding(BindingKind::Namespace, key, entity, nullptr);
		binding->hidden = true;
		declare_in(scope, binding);
		// Unnamed and inline namespaces are nominated by the enclosing one
		// (7.3.1.1p1, 7.3.1p8); inline ones also join its inline set.
		if (decl.name == nullptr || decl.is_inline)
		{
			NamespaceList* directive = static_cast<NamespaceList*>(
				arena_.allocate(sizeof(NamespaceList), alignof(NamespaceList)));
			*directive = NamespaceList{ target, scope->directives, ++graph_.bindings };
			scope->directives = directive;
		}
		if (decl.is_inline)
		{
			NamespaceList* member = static_cast<NamespaceList*>(
				arena_.allocate(sizeof(NamespaceList), alignof(NamespaceList)));
			*member = NamespaceList{ target, parent->inline_members, graph_.bindings };
			parent->inline_members = member;
		}
	}
	// GNU abi_tag on an inline namespace: not mangled, but its members'
	// names carry the tags for implicit tagging (GCC's documentation);
	// ignored on another namespace (GCC and Clang warn).
	if (static_cast<NamespaceEntity*>(target->entity)->is_inline && decl.attributes != nullptr)
	{
		std::vector<std::string> tags;
		collect_abi_tags(decl.attributes, false, tags, decl.name);
		if (!tags.empty())
			declare_abi_tags(target, tags, false, decl.location);
	}
	declarations(decl.declarations, target);
}

NamespaceEntity* Analyzer::namespace_target(const syntax::Name& name, Scope* scope)
{
	const syntax::NameComponent& last = name.last();
	if (last.kind != syntax::NameComponentKind::Identifier || last.has_arguments)
		error(name.location, "expected a namespace name");
	LookupResult result = lookup_name(name, scope, LookupFilter::Namespace);
	if (result.binding->kind == BindingKind::NamespaceAlias)
		return static_cast<NamespaceAliasEntity*>(result.binding->entity)->target;
	return static_cast<NamespaceEntity*>(result.binding->entity);
}

void Analyzer::namespace_alias(const syntax::NamespaceAliasDecl& decl, Scope* scope)
{
	NamespaceEntity* target = namespace_target(*decl.target, scope);
	if (const NameEntry* entry = names_.find(scope, decl.name))
	{
		// Redefining an alias to denote the same namespace is allowed.
		if (entry->type != nullptr && entry->type->kind == BindingKind::NamespaceAlias &&
			static_cast<NamespaceAliasEntity*>(entry->type->entity)->target == target)
			return;
		if (entry->type != nullptr || entry->value != nullptr)
			error(decl.location, "namespace alias conflicts with an earlier declaration");
	}
	NamespaceAliasEntity* alias = new_entity<NamespaceAliasEntity>(
		EntityKind::NamespaceAlias, decl.name, scope, nullptr);
	alias->target = target;
	if (scope->kind == ScopeKind::Namespace)
		agree_block_linkage(alias, false, false, decl.location);
	Binding* binding = new_binding(BindingKind::NamespaceAlias, decl.name, alias, nullptr);
	binding->hidden = true;
	declare_in(scope, binding);
}

void Analyzer::using_directive(const syntax::UsingDecl& decl, Scope* scope)
{
	if (scope->kind == ScopeKind::Class)
		error(decl.location, "a using-directive cannot appear in a class");
	NamespaceEntity* target = namespace_target(*decl.target, scope);
	NamespaceList* directive = static_cast<NamespaceList*>(
		arena_.allocate(sizeof(NamespaceList), alignof(NamespaceList)));
	*directive = NamespaceList{ target->scope, scope->directives, ++graph_.bindings };
	scope->directives = directive;
}

void Analyzer::using_declaration(const syntax::UsingDecl& decl, Scope* scope)
{
	if (decl.using_enum)
		return using_enum(decl, scope);
	for (const syntax::UsingDecl* part = &decl; part != nullptr; part = part->following)
		using_declarator(*part, scope);
}

void Analyzer::using_declarator(const syntax::UsingDecl& decl, Scope* scope)
{
	if (decl.expanded_pack)
	{
		syntax::UsingDecl element = decl;
		element.expanded_pack = false;
		element.expanded = syntax::Slice<syntax::Name*>{ nullptr, 0 };
		for (syntax::Name* target : decl.expanded)
		{
			element.target = target;
			using_declarator(element, scope);
		}
		return;
	}
	if (decl.pack && template_depth_ == 0)
		error(decl.location, "a using-declaration expansion has no unexpanded parameter pack");
	const syntax::Name& target = *decl.target;
	const syntax::NameComponent& last = target.last();
	if (!target.qualified())
		error(decl.location, "a using-declaration needs a nested-name-specifier");
	if (last.has_arguments)
		error(decl.location, "a using-declaration cannot name a template-id");
	if (last.kind == syntax::NameComponentKind::Destructor || last.kind == syntax::NameComponentKind::Decltype)
		error(decl.location, "a using-declaration cannot name a destructor");
	const NamePrefix prefix = name_prefix(target, scope);
	// 3.4.3.1p2: in a member using-declaration, a name equal to the last
	// nested-name-specifier component's (`using Alias::Alias;`, `using
	// B<T>::B;`) names the constructors (12.9).
	const syntax::NameComponent* owner = target.components.size >= 2 ? &target.components[target.components.size - 2]
																	 : nullptr;
	const bool names_owner = owner != nullptr && owner->kind == syntax::NameComponentKind::Identifier &&
		last.kind == syntax::NameComponentKind::Identifier && owner->identifier == last.identifier &&
		declaration_scope(scope)->kind == ScopeKind::Class;
	// A member of a dependent base (14.6.2): a placeholder until the
	// instantiations, which declare what it names (unless the scope
	// already declares the name); the constructors of one are inherited by
	// the instantiations, the class declaring no member of their name (a
	// later `B<T>` still names the class template).
	if (prefix.dependent != nullptr)
	{
		if (last.kind != syntax::NameComponentKind::Identifier || names_owner)
			return;
		Scope* where = declaration_scope(scope);
		if (names_.find(where, last.identifier) == nullptr)
			declare_in(where, dependent_member_binding(prefix.dependent, last.identifier));
		return;
	}
	// `using B::B;` names B's constructors, which it inherits (12.9): no
	// name is introduced.
	if (prefix.entity != nullptr && prefix.entity->kind == EntityKind::Class &&
		last.kind == syntax::NameComponentKind::Identifier && (last.identifier == prefix.entity->name || names_owner))
	{
		Scope* where = declaration_scope(scope);
		if (where->kind != ScopeKind::Class)
			error(decl.location, "a constructor using-declaration outside a class");
		ClassEntity* derived = static_cast<ClassEntity*>(where->entity);
		ClassEntity* base = static_cast<ClassEntity*>(prefix.entity);
		// 7.3.3p3: inheriting constructors names a direct base, even when
		// ordinary member lookup could reach an indirect or virtual base.
		// A dependent base list is checked when its specialization repeats
		// this declaration, just as ordinary dependent member using-declarations.
		if (!templated_class(where) && base_specifier(derived, base) == nullptr)
		{
			// A local class in a function template can have a dependent
			// direct base omitted from the pattern's concrete base list
			// (base_classes). Its constructor using-declaration is
			// replayed in the instantiated local class; do not record a
			// concrete inherited constructor edge before that replay.
			if (template_depth_ != 0 && derived->dependent_bases &&
				dependent_type(base->type))
				return;
			error(decl.location, "a constructor using-declaration must name a direct base");
		}
		InheritedConstructorBase** link = &derived->inherits_constructors;
		while (*link != nullptr)
		{
			if ((*link)->base == base)
				return;
			link = &(*link)->next;
		}
		*link = arena_.allocate_array<InheritedConstructorBase>(1);
		**link = InheritedConstructorBase{ base, nullptr };
		return;
	}
	LookupResult result = LookupResult();
	if (last.kind == syntax::NameComponentKind::Identifier)
		result = lookup_in(prefix, last.identifier, LookupFilter::Ordinary);
	// A builtin is a global-namespace name, declared when first named:
	// `using ::__builtin_x;` too.
	if (!result.found() && target.global && target.components.size == 1 &&
		last.kind == syntax::NameComponentKind::Identifier)
		result = builtin_lookup(last.identifier, result);
	else if (prefix.scope != nullptr)
	{
		const Identifier* key = declared_name(target, prefix.scope).key;
		implicit_members_for(prefix.scope, key);
		result = names_.qualified(prefix.scope, key, LookupFilter::Ordinary);
	}
	if (!result.found() && decl.if_exists)
		return;
	if (!result.found())
		error(decl.location, "undeclared name in a using-declaration");
	if (result.ambiguous)
		error(decl.location, "ambiguous name in a using-declaration");
	if (IsNamespaceBinding(result.binding))
		error(decl.location, "a using-declaration cannot name a namespace");
	// 7.3.3p7-p8: before C++20, scoped enumerators cannot be imported,
	// and class members require a member-declaration (P1099R5).
	const bool enumerator = result.binding->kind == BindingKind::Enumerator;
	if (!cxx20_ && enumerator && IsScopedEnumeration(result.binding->type))
		error(decl.location, "a using-declaration cannot name a scoped enumerator");
	const Scope* owner_scope = result.binding->entity->owner;
	const bool class_member = (prefix.scope != nullptr && prefix.scope->kind == ScopeKind::Class) ||
		(result.binding->kind == BindingKind::Enumerator && owner_scope != nullptr &&
			owner_scope->kind == ScopeKind::Class);
	if (class_member && (!cxx20_ || !enumerator))
	{
		Scope* receiving = declaration_scope(scope);
		if (receiving->kind != ScopeKind::Class)
			error(decl.location, "a class-member using-declaration outside a class");
		if (cxx20_ && !has_dependent_bases(receiving))
		{
			const auto* base = static_cast<const ClassEntity*>(prefix.scope->entity);
			const auto* derived = static_cast<const ClassEntity*>(receiving->entity);
			if (!conversions_.is_base_of(base, derived))
				error(decl.location, "a member using-declaration must name a base class or an enumerator");
		}
	}
	// 7.3.3p17: each declaration it introduces is accessible where it
	// appears, named in the class its nested-name-specifier names (11.2p5).
	// Within a templated class of a dependent base the classes the point's
	// class derives from are unknown (14.6.2p3): the instantiation, which
	// declares the using-declaration again, checks it.
	const ClassEntity* naming = prefix.scope != nullptr && prefix.scope->kind == ScopeKind::Class
		? static_cast<const ClassEntity*>(prefix.scope->entity)
		: nullptr;
	for (const Scope* s = scope; s != nullptr && naming != nullptr; s = s->parent)
	{
		if (has_dependent_bases(s))
			naming = nullptr;
	}
	if (result.binding->kind != BindingKind::Function)
	{
		check_access(result.binding, naming, nullptr, scope, decl.location);
		introduce(result.binding, scope, decl.location);
		return;
	}
	// Every function of the set, in declaration order; of the conversion
	// functions, those of the named conversion type (12.3.2p1), which is
	// looked up where the using-declaration appears.
	const Type* conversion = nullptr;
	if (last.kind == syntax::NameComponentKind::Conversion)
		conversion = type_id(*last.conversion, scope)->canonical;
	SmallList<Binding*, 8> functions;
	for (FunctionList* function = result.functions; function != nullptr; function = function->next)
	{
		if (!function->binding->invisible &&
			(conversion == nullptr || function->binding->entity->type->canonical->element == conversion))
			functions.push_back(function->binding);
	}
	if (functions.empty())
		error(decl.location, "undeclared name in a using-declaration");
	for (const Binding* function : functions)
		check_access(function, naming, nullptr, scope, decl.location);
	introduce_functions(functions, scope, decl.location);
}

void Analyzer::using_enum(const syntax::UsingDecl& decl, Scope* scope)
{
	// [enum.udecl], CWG 2621. Ordinary lookup permits aliases, including
	// an alias template-id that designates a particular enumeration.
	const LookupResult result = lookup_name(*decl.target, scope, LookupFilter::Ordinary);
	if (!result.found())
		return;
	const Type* type = binding_type(result.binding, decl.target->location);
	if (type->unqualified->kind != TypeKind::Enum || dependent_type(type))
		error(decl.location, "using enum requires a non-dependent enumeration type");
	const auto* enumeration = static_cast<const EnumEntity*>(type->unqualified->entity);
	if (enumeration->definition == nullptr)
		error(decl.location, "using enum requires an enumeration definition");
	const Scope* source = enumeration->scoped ? enumeration->scope : enumeration->owner;
	for (const syntax::Enumerator& member : enumeration->definition->enumerators)
	{
		const NameEntry* entry = names_.find(source, member.name);
		introduce(entry->value, scope, decl.location);
	}
}

const Type* Analyzer::member_template_signature(const FunctionEntity* function)
{
	// A conversion target is part of its name (12.3.2p1).
	return function->conversion ? function->signature : signature_of(function->signature);
}

void Analyzer::introduce_functions(const SmallList<Binding*, 8>& functions, Scope* scope, uint32_t location)
{
	// A derived member hides a base member template with the same parameter
	// list, qualifiers and template-head shape, regardless of return type.
	// Seed the index from existing declarations only on the first import.
	Scope* where = declaration_scope(scope);
	const Identifier* name = functions[0]->name;
	const bool templates = where->kind == ScopeKind::Class &&
		std::any_of(functions.begin(), functions.end(),
			[](const Binding* binding) { return static_cast<const FunctionEntity*>(binding->entity)->templated; });
	const MemberTemplateKey initialized = { where, name, nullptr, 0 };
	if (templates && member_templates_.find(initialized) == nullptr)
	{
		member_templates_.insert(initialized, MemberTemplateSet{});
		if (const NameEntry* entry = names_.find(where, name))
			for (const FunctionList* node = entry->functions; node != nullptr; node = node->next)
				index_member_template(where, node->binding);
	}
	for (size_t i = functions.size(); i-- > 0;)
	{
		const auto* function = static_cast<const FunctionEntity*>(functions[i]->entity);
		if (templates && function->templated && function->owner != where && HeadOf(function) != nullptr)
		{
			const Type* signature = member_template_signature(function);
			const MemberTemplateKey key = { where, name, HeadOf(function)->shape,
				member_template_type_hash(signature) };
			if (const MemberTemplateSet* set = member_templates_.find(key))
			{
				const MemberTemplate* own = set->own;
				while (own != nullptr && !same_ordering_type(own->signature, signature, true))
					own = own->next;
				if (own != nullptr)
					continue;
			}
		}
		introduce(functions[i], scope, location);
	}
}

size_t Analyzer::MemberTemplateHash::operator()(const MemberTemplateKey& key) const
{
	return (reinterpret_cast<uintptr_t>(key.scope) * 0x9e3779b97f4a7c15ull ^ reinterpret_cast<uintptr_t>(key.name)) *
		0x100000001b3ull ^
		reinterpret_cast<uintptr_t>(key.head) ^ key.signature;
}

void Analyzer::index_member_template(const Scope* scope, const Binding* binding)
{
	const auto* function = static_cast<const FunctionEntity*>(binding->entity);
	if (!function->templated || HeadOf(function) == nullptr ||
		member_templates_.find(MemberTemplateKey{ scope, binding->name, nullptr, 0 }) == nullptr)
		return;
	const Type* signature = member_template_signature(function);
	const MemberTemplateKey key = { scope, binding->name, HeadOf(function)->shape,
		member_template_type_hash(signature) };
	MemberTemplateSet* set = member_templates_.find(key);
	if (set == nullptr)
	{
		member_templates_.insert(key, MemberTemplateSet{});
		set = member_templates_.find(key);
	}
	MemberTemplate*& list = function->owner == scope ? set->own : set->imported;
	MemberTemplate* entry = arena_.allocate_array<MemberTemplate>(1);
	*entry = MemberTemplate{ signature, function, list };
	list = entry;
}

void Analyzer::hide_imported_member_templates(
	const Scope* scope, const Identifier* name, const Type* signature, const Type* shape)
{
	if (member_templates_.find(MemberTemplateKey{ scope, name, nullptr, 0 }) == nullptr)
		return;
	const MemberTemplateKey key = { scope, name, shape, member_template_type_hash(signature) };
	MemberTemplateSet* set = member_templates_.find(key);
	if (set == nullptr)
		return;
	MemberTemplate** link = &set->imported;
	while (*link != nullptr)
	{
		const MemberTemplate* candidate = *link;
		if (same_ordering_type(signature, candidate->signature, true))
		{
			names_.remove_function(scope, name, candidate->function);
			*link = candidate->next;
		}
		else
			link = &(*link)->next;
	}
}

void Analyzer::check_template_parameter_name(Scope* scope, const Identifier* name, uint32_t location)
{
	// 14.6.1p6: a template parameter is not redeclared within its scope,
	// nested scopes included, and a template is not named as one of its
	// parameters (checked where the template is defined). The declaration
	// at `scope` is enclosed by the parameter scopes on its lookup chain up
	// to a synthesized one: a qualified declarator's bridge into its class
	// holds the enclosing template declarations' parameters, and the class
	// template's own beyond it do not enclose an out-of-class member
	// definition (14.6.1p7).
	if (template_depth_ == 0 || name == nullptr)
		return;
	for (const Scope* current = scope; current != nullptr && current->kind != ScopeKind::Namespace;
		current = current->parent)
	{
		if (current->kind != ScopeKind::TemplateParameters)
			continue;
		const NameEntry* entry = names_.find(current, name);
		if (entry != nullptr && entry->type != nullptr && entry->type->entity != nullptr &&
			entry->type->entity->kind == EntityKind::TemplateParameter &&
			static_cast<const TemplateParameterEntity*>(entry->type->entity)->qualifier == nullptr)
			error(location, "a template parameter redeclared within its scope");
		if (!current->dumped)
			return;
	}
}

void Analyzer::introduce(Binding* target, Scope* scope, uint32_t location)
{
	// The declaration a using-declaration introduces has the same entity and
	// prints as the declaration it names (7.3.3p1).
	Scope* where = declaration_scope(scope);
    if(ordinary_module_ && where->kind==ScopeKind::Namespace)
        ordinary_module_->introduce(*where,*target,location);
	check_template_parameter_name(scope, target->name, location);
	if (const NameEntry* entry = names_.find(where, target->name))
	{
		const Binding* value = entry->value;
		const bool same_value = value != nullptr && value->entity == target->entity;
		const bool same_type = entry->type != nullptr && entry->type->entity == target->entity;
		// [namespace.udecl]: only a class rejects a repeated import of
		// the same declaration. For overloads, compare every imported entity.
		if (cxx17_ && where->kind == ScopeKind::Class)
		{
			if ((same_value && value->introduced_by_using) || (same_type && entry->type->introduced_by_using))
				error(location, "a using-declaration redeclares a member");
			if (target->kind == BindingKind::Function && names_.imported_function(where, target))
				error(location, "a using-declaration redeclares a member");
		}
		// 14p5: a class template's name is unique in its scope, also among
		// the declarations using-declarations introduce.
		const bool type_target = target->kind == BindingKind::Type || target->kind == BindingKind::TypeAlias;
		if (type_target ? IsClassTemplate(target) && value != nullptr : IsClassTemplate(entry->type))
			error(location, "using-declaration conflicts with a class template of the same name");
		if (target->kind == BindingKind::Function)
		{
			if (value != nullptr && value->kind != BindingKind::Function)
				error(location, "using-declaration conflicts with an earlier declaration");
			// A member of the class hides a base member of the same signature
			// (7.3.3p15); elsewhere a different function of that signature
			// conflicts (7.3.3p14).
			// A member template of the class hides a base member template of
			// the same function type and an equivalent head likewise.
			const FunctionEntity* introduced = static_cast<const FunctionEntity*>(target->entity);
			const FunctionList* same = introduced->templated
				? (HeadOf(introduced) != nullptr
						  ? names_.overload(where, target->name, introduced->signature, HeadOf(introduced)->shape)
						  : nullptr)
				: names_.overload(where, target->name, introduced->signature);
			// Two using-declarations may introduce distinct functions with the
			// same signature. A call that selects both is ambiguous.
			if (same != nullptr && same->binding->entity != introduced && same->binding->entity->owner == where)
			{
				if (where->kind == ScopeKind::Class)
					return;
				error(location, "using-declaration conflicts with a function of the same signature");
			}
		}
		else if (target->kind == BindingKind::Type || target->kind == BindingKind::TypeAlias)
		{
			// 7.1.3p3: outside a class, typedef-names may redeclare the
			// same type even when their declarations are distinct.
			if (!same_type && entry->type != nullptr &&
				(where->kind == ScopeKind::Class || (value != nullptr && !value->invisible) ||
					!NameLookup::designates_one(entry->type, target)))
				error(location, "using-declaration conflicts with an earlier declaration");
		}
		else if (!same_value && value != nullptr)
			error(location, "using-declaration conflicts with an earlier declaration");
	}
	if (where->kind == ScopeKind::Class && target->kind == BindingKind::Function)
		index_member_template(where, target);
	// A member a lookup may find through declarations of different access
	// (see accessible_declarations).
	if (where->kind == ScopeKind::Class && target->name != nullptr)
	{
		where->using_members = true;
		if (target->name->id >= using_names_.size())
			using_names_.resize(std::max<size_t>(target->name->id + 1, using_names_.size() * 2));
		using_names_[target->name->id] = true;
	}
	Binding* binding = new_binding(target->kind, target->name, target->entity, target->type);
	binding->introduced_by_using = true;
	binding->key = target->key;
	binding->scoped = target->scoped;
	binding->label = target->label;
	binding->declaration = target->declaration;
	print_in(scope, binding);
	declare_in(where, binding);
}

void Analyzer::alias_declaration(const syntax::AliasDecl& decl, Scope* scope)
{
	// An unnamed class or enumeration its type-id defines keeps its
	// synthesized name: the course dump names classes only from typedef
	// declarators (7.1.3p9) and objects, not from alias-declarations.
	reject_noreturn(decl.attributes, "noreturn attribute on an alias-declaration");
	if (template_scope_ != nullptr && scope == template_scope_)
		return declare_alias_template(decl, scope);
	Specifiers specifiers;
	this->specifiers(decl.type->specifiers, scope, specifiers, false);
	// A deferred reserved builtin call (see deferrable_statement).
	if (deferred_reserved_call())
		return;
	if (specifiers.type == nullptr)
		error(decl.location, "alias-declaration without a type");
	if (!specifiers.mode_specifiers.empty())
		filter_mode_alias(specifiers);
	const DeclaratorInfo info = declarator(decl.type->declarator, specifiers.type, scope, decl.location,
		specifiers.mode_specifiers.empty() ? nullptr : &specifiers, DeclaratorUse::TypeId);
	const Type* type = info.type;
	if ((specifiers.type == auto_placeholder_ || specifiers.type == decltype_auto_placeholder_) &&
		holds_auto(info.type))
		error(decl.location, "alias-declaration without a type");
	check_type_packs(type, decl.location);
	// 9.2p9, 7.1.2p1: no virt-specifier or function-specifier here.
	if (info.virt_suffix != nullptr || specifiers.is_virtual)
		error(decl.location, "a virt-specifier or virtual in an alias-declaration");
	// 15.4p2: nor an exception-specification.
	if (!cxx17_ && DeclaratorSpecifiesExceptions(decl.type->declarator))
		error(decl.location, "an exception-specification in an alias-declaration");
	if (specifiers.declared != nullptr && specifiers.defines && specifiers.declared->name == nullptr)
		name_unnamed_type(specifiers, nullptr, scope);
	DeclaredName name = DeclaredName{ decl.name, nullptr, syntax::NameComponentKind::Identifier };
	decl.declared = declare_typedef(name, type, scope, decl.location);
	bool packed = false, no_inline = false;
	const uint64_t aligned = decl.attributes != nullptr && template_depth_ == 0
		? attribute_alignment(decl.attributes, scope, packed, no_inline)
		: 0;
	if (aligned != 0 || (specifiers.alias_alignment != 0 && type == specifiers.type))
		record_alias_alignment(specifiers, decl.declared, aligned);
}

void Analyzer::template_declaration(const syntax::TemplateDecl& decl, Scope* scope)
{
	// 14p3: a template-declaration or explicit specialization has at most
	// one declarator.
	if (decl.declaration->kind == syntax::DeclKind::Simple &&
		static_cast<const syntax::SimpleDecl*>(decl.declaration)->declarators.size > 1)
		error(decl.location, "a template declaration must declare a single entity");
	if (cxx20_ && abbreviated_declaration(*decl.declaration, scope, &decl))
		return;
	if (decl.parameters->parameters.empty())
	{
		if (syntax::TemplateConstraint(decl) != nullptr)
			error(decl.location, "an explicit specialization cannot have a requires-clause");
		return explicit_specialization(decl, scope);
	}
	// 14p2: a template-declaration is a namespace-scope or class-scope
	// declaration; 14p4: a template does not have C language linkage (a
	// class member's is ignored, 7.5p4).
	const ScopeKind home = declaration_scope(scope)->kind;
	if (home != ScopeKind::Namespace && home != ScopeKind::Class)
		error(decl.location, "a template declared in a block scope");
	// 14.5.2p2: a local class has no member templates (14.5.4p7: nor friend
	// templates); a templated lambda's closure has its call operator.
	const ClosureFacts* closure = home == ScopeKind::Class
		? graph_.closure_facts(static_cast<const ClassEntity*>(declaration_scope(scope)->entity))
		: nullptr;
	for (const Scope* s = declaration_scope(scope); home == ScopeKind::Class && s != nullptr &&
		s->kind != ScopeKind::Namespace && (closure == nullptr || closure->lambda == nullptr);
		s = s->parent)
	{
		if (s->kind == ScopeKind::Block || s->kind == ScopeKind::Function)
			error(decl.location, "a member template of a local class");
	}
	if (c_language_ && home == ScopeKind::Namespace)
		error(decl.location, "a template with C language linkage");
	// The parameters' scope holds the templated declaration's line and
	// scope; the declared name itself belongs to the enclosing scope. A
	// friend template of a class that is not templated (an instance's
	// included) is a member of its namespace (14.5.4): its parameters are
	// positioned as that namespace's templates' are.
	Scope* parameters = new_scope(ScopeKind::TemplateParameters, scope, scope, nullptr, nullptr);
	std::vector<TemplateParameterEntity*> entities;
	const bool namespace_friend = home == ScopeKind::Class && FriendDeclaration(*decl.declaration) &&
		!templated_class(declaration_scope(scope));
	Scope* saved_home = placeholder_home_;
	const Scope* saved_friend = namespace_friend_class_;
	if (namespace_friend)
		namespace_friend_class_ = declaration_scope(scope);
	placeholder_home_ = member_template_home(decl, scope);
	template_parameters(*decl.parameters, parameters, true, &entities, namespace_friend ? 0 : -1);
	placeholder_home_ = saved_home;
	const syntax::TemplateParameterList* saved_list = template_list_;
	Scope* saved_scope = template_scope_;
	ClassEntity* saved_owner = template_owner_;
	template_entities_.swap(entities);
	template_list_ = decl.parameters;
	template_scope_ = parameters;
	// Keep the declaration head associated with its own scope. An
	// out-of-class member template may have a distinct inner head.
	template_list_index_.set(parameters, static_cast<uint32_t>(template_lists_.size()));
	template_lists_.push_back(decl.parameters);
	if (const syntax::Expr* clause = syntax::TemplateConstraint(decl))
	{
		template_clause_index_.set(parameters, static_cast<uint32_t>(template_clauses_.size()));
		template_clauses_.push_back(clause);
	}
	template_owner_ = qualifying_template(*decl.declaration, parameters);
	// 14.1p9: the template-parameter-list of a class template member's
	// definition outside its class gives no default template argument.
	for (uint32_t i = 0; template_owner_ != nullptr && i < decl.parameters->parameters.size; ++i)
	{
		const syntax::TemplateParameter* parameter = decl.parameters->parameters[i];
		if (parameter->default_type != nullptr || parameter->default_value != nullptr)
			error(parameter->location, "a default template argument on a member defined outside its class template");
	}
	++template_depth_;
	declaration(*decl.declaration, parameters);
	--template_depth_;
	namespace_friend_class_ = saved_friend;
	template_list_ = saved_list;
	template_scope_ = saved_scope;
	template_owner_ = saved_owner;
	template_entities_.swap(entities);
}

bool Analyzer::FriendDeclaration(const syntax::Decl& decl)
{
	// A declaration whose decl-specifiers include `friend`.
	const syntax::Slice<syntax::DeclSpecifier>* specifiers = nullptr;
	if (decl.kind == syntax::DeclKind::Simple)
		specifiers = &static_cast<const syntax::SimpleDecl&>(decl).specifiers;
	else if (decl.kind == syntax::DeclKind::Function)
		specifiers = &static_cast<const syntax::FunctionDecl&>(decl).specifiers;
	else if (decl.kind == syntax::DeclKind::SpecialMember)
		specifiers = &static_cast<const syntax::SpecialMemberDecl&>(decl).specifiers;
	for (uint32_t i = 0; specifiers != nullptr && i < specifiers->size; ++i)
	{
		if ((*specifiers)[i].kind == syntax::DeclSpecKind::Keyword && (*specifiers)[i].keyword == TokenKind::KW_FRIEND)
			return true;
	}
	return false;
}

void Analyzer::template_parameters(const syntax::TemplateParameterList& list, Scope* scope, bool declare,
	std::vector<TemplateParameterEntity*>* out, int32_t base_depth)
{
	// Each parameter has its position (14.5.6.1): the number of enclosing
	// template parameter lists (unless the caller gives it) and its index,
	// unnamed ones included.
	uint32_t depth = 0;
	for (const Scope* enclosing = scope->parent; base_depth < 0 && enclosing != nullptr; enclosing = enclosing->parent)
		depth += enclosing->lists;
	if (base_depth >= 0)
		depth = static_cast<uint32_t>(base_depth);
	uint32_t index = 0;
	for (const syntax::TemplateParameter* parameter : list.parameters)
	{
		const bool template_template = parameter->kind == syntax::TemplateParameterKind::Template;
		const bool non_type = parameter->kind == syntax::TemplateParameterKind::NonType;
		// C++11 14.1p1 requires class; C++17 N4051 also permits typename.
		if (!cxx17_ && template_template && parameter->key == TokenKind::KW_TYPENAME)
			error(parameter->location, "a template template-parameter introduced by typename");
		const TemplateHead* own_head = nullptr;
		if (template_template)
		{
			// Its own parameters are visible only in its parameter list.
			Scope* own = new_scope(ScopeKind::TemplateParameters, scope, nullptr, nullptr, nullptr);
			own->dumped = false;
			std::vector<TemplateParameterEntity*> inner;
			template_parameters(*parameter->parameters, own, false, &inner, base_depth >= 0 ? base_depth + 1 : -1);
			auto* nested = template_head(*parameter->parameters, own, inner);
			if (parameter->key == TokenKind::KW_CONCEPT || parameter->key == TokenKind::KW_AUTO)
			{
				if (cxx_edition_ < 26 || parameter->pack || parameter->default_type ||
					parameter->default_value || !nested->count || HasTypeConstraints(*parameter->parameters))
					error(parameter->location, "unsupported concept or variable template parameter head");
				nested->target = parameter->key == TokenKind::KW_CONCEPT
					? TemplateTarget::Concept : TemplateTarget::Variable;
			}
			own_head = nested;
		}
		const Identifier* name = parameter->name;
		const Type* value_type = nullptr;
		if (non_type)
		{
			// Its type may depend on earlier parameters (a template
			// definition's names, 14.6).
			name = TemplateParameterName(*parameter);
			++template_depth_;
			value_type = non_type_parameter_type(*parameter, scope);
			--template_depth_;
		}
		if (name != nullptr && names_.find(scope, name) != nullptr)
			error(parameter->location, "template parameter redeclared");
		// 14.6.1p6: nor one of an enclosing template's (a member template's
		// parameter named as its class template's).
		if (declare && name != nullptr && scope->parent != nullptr)
			check_template_parameter_name(scope->parent, name, parameter->location);
		if (declare && !template_template && parameter->default_type != nullptr)
			default_template_argument_names(*parameter->default_type, scope);
		// A template template-parameter's default names a template (14.1p9).
		if (declare && template_template && parameter->default_type != nullptr)
		{
			const syntax::TemplateArgument argument = syntax::TemplateArgument{ parameter->default_type, nullptr,
				false };
			const syntax::Name* name = PlainTemplateName(argument);
			if (name == nullptr || template_name_argument(*name, scope, true) == nullptr)
				error(parameter->location, "a template template-parameter's default names no template");
		}
		if (declare && parameter->default_value != nullptr)
		{
			++template_depth_;
			expression_walk(parameter->default_value, scope);
			--template_depth_;
		}
		// 14.1p11: a parameter pack has no default argument.
		const bool pack = TemplateParameterPack(*parameter);
		scope->has_parameter_packs = scope->has_parameter_packs || pack;
		if (pack && (parameter->default_type != nullptr || parameter->default_value != nullptr))
			error(parameter->location, "a template parameter pack with a default argument");
		TemplateParameterEntity* entity = new_entity<TemplateParameterEntity>(
			EntityKind::TemplateParameter, name, scope, nullptr);
		entity->template_template = template_template;
		entity->non_type = non_type;
		entity->pack = pack;
		entity->value_type = value_type;
		entity->depth = static_cast<uint16_t>(depth);
		entity->index = static_cast<uint16_t>(index++);
		entity->template_head = own_head;
		entity->canonical = template_template ? positional_template_parameter(depth, entity->index, pack, own_head)
											  : positional_parameter(depth, entity->index, non_type, pack);
		entity->type = types_.named(
			template_template ? TypeKind::TemplateTemplateParameter : TypeKind::TemplateParameter, entity);
		if (out != nullptr)
			out->push_back(entity);
		if (name == nullptr)
			continue;
		Binding* binding = non_type ? new_binding(BindingKind::TemplateValue, name, entity, value_type)
									: new_binding(BindingKind::Type, name, entity, entity->type);
		binding->hidden = !declare || non_type;
		// Listed in a template template-parameter's own scope too (not
		// dumped): a default there names the earlier ones, bound by a frame
		// (see Analyzer::template_default).
		print_in(scope, binding);
		declare_in(scope, binding);
	}
}

bool Analyzer::TemplateParameterPack(const syntax::TemplateParameter& parameter)
{
	// A template parameter pack: `...` after the decl-specifiers, or (a
	// non-type parameter's `T&... r`) in its declarator.
	return syntax::IsParameterPack(parameter);
}

const Type* Analyzer::non_type_parameter_type(const syntax::TemplateParameter& parameter, Scope* scope)
{
	// 14.1p4-p5: an integral or enumeration type, a pointer to object or
	// function, an lvalue reference to object or function, a pointer to
	// member or std::nullptr_t, or one that depends on an
	// earlier parameter; top-level cv-qualifiers are ignored, and an array
	// or function type is adjusted to a pointer (14.1p8).
	Specifiers specifiers;
	this->specifiers(parameter.specifiers, scope, specifiers, false, cxx20_);
	if (specifiers.type == nullptr)
		error(parameter.location, "non-type template parameter without a type");
	// A pack's `...` in the declarator declares the pack, not an expansion.
	syntax::Declarator bare = parameter.declarator != nullptr ? *parameter.declarator : syntax::Declarator();
	bare.pack = syntax::PackPosition::None;
	const bool saved_auto = auto_declarator_;
	auto_declarator_ = cxx17_ && holds_auto(specifiers.type);
	const DeclaratorInfo info = declarator(parameter.declarator != nullptr ? &bare : nullptr, specifiers.type, scope,
		parameter.location, nullptr, DeclaratorUse::Parameter);
	auto_declarator_ = saved_auto;
	// 8.3.5p2: a trailing return resolves the leading auto before 14.1p8
	// adjusts the declared function type. Unresolved placeholders still
	// do not supply a C++11 non-type parameter type.
	if (!cxx17_ && (specifiers.type == auto_placeholder_ || specifiers.type == decltype_auto_placeholder_) &&
		holds_auto(info.type))
		error(parameter.location, "non-type template parameter without a type");
	const Type* type = info.type->unqualified;
	if (type->kind == TypeKind::Array)
		type = types_.pointer(type->element);
	else if (type->kind == TypeKind::Function)
		type = types_.pointer(type);
	if ((cxx17_ && holds_auto(type)) || dependent_type(type))
		return type;
	if (!IsIntegralType(type) && type->kind != TypeKind::Enum && !AddressParameterType(type))
	{
		if (!cxx20_ || (specifiers.deduction == nullptr && !structural_class_type(type)))
			error(parameter.location, "a non-type template parameter of a type 14.1p4 does not allow");
	}
	return type;
}

const Analyzer::ClassInstantiation* Analyzer::expected_alternative_frame() const {
    if(class_instantiations_.empty())return nullptr;
    const auto& frame=class_instantiations_.back();const auto* cls=frame.entity;const auto* f=cls?cls->templ:nullptr;
    if(!f||f->role!=TemplateRole::Specialization||f->dependent||f->partial||f->explicit_specialization||
       f->explicit_instantiation||f->extern_instantiation||f->argument_count!=1||
       !frame.pattern||!frame.copy||frame.pattern==frame.copy||frame.pattern->members.size!=6||frame.copy->members.size!=6)return nullptr;
    for(uint32_t i=0;i<5;++i)
        if(!frame.pattern->members[i]||!frame.copy->members[i]||frame.pattern->members[i]->kind!=syntax::DeclKind::StaticAssert||
           frame.copy->members[i]->kind!=syntax::DeclKind::StaticAssert||frame.pattern->members[i]==frame.copy->members[i])return nullptr;
    if(!frame.pattern->members[5]||!frame.copy->members[5]||frame.pattern->members[5]->kind!=syntax::DeclKind::Simple||frame.copy->members[5]->kind!=syntax::DeclKind::Simple)return nullptr;
    return &frame;
}

// The concrete Bool read is a pure standard L2R conversion, not a
// reference binding, address, user conversion or arbitrary value fold.
const VariableEntity* Analyzer::expected_bool_read(const syntax::Expr* e,bool expected,bool promotion) {
    if(!e||e->kind!=syntax::ExprKind::Id||!e->facts)return nullptr;
    const auto* f=e->facts;const auto* c=f->conversion;
    const auto* v=f->entity&&f->entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(f->entity):nullptr;
    const auto* t=v?v->type:nullptr;
    if(!v||!t||t->kind!=TypeKind::Fundamental||t->fundamental!=FundamentalType::Bool||t->cv!=kConst||
       !v->templ||v->templ->explicit_definition||!v->templ->pattern||!v->is_static||!v->is_constexpr||
       v->member||v->is_thread_local||v->is_extern||v->constant!=ConstantState::Value||!t->unqualified||
       !v->value.type||v->value.type->canonical!=t->unqualified->canonical||v->value.bits!=uint64_t(expected)||
       !f->type||f->type->canonical!=t->canonical||f->category!=ValueCategory::LValue||!(f->flags&kStaticConstant)||
       (f->flags&(kOperatorCall|kUserConverted))||f->value!=uint64_t(expected)||
       !c||c->form!=ConversionForm::Standard||c->first!=LvalueTransform::LvalueToRvalue||
       c->second!=(promotion?ValueConversion::IntegralPromotion:ValueConversion::None)||c->constructor||c->argument||c->after||
       c->ambiguous||!c->result||c->result->kind!=TypeKind::Fundamental||
       c->result->fundamental!=(promotion?FundamentalType::Int:FundamentalType::Bool))return nullptr;
    const auto* n=static_cast<const syntax::IdExpr*>(e)->name;
    return n&&n->components.size>=2&&n->last().kind==syntax::NameComponentKind::Identifier&&
        !n->last().has_arguments&&n->last().identifier==v->name?v:nullptr;
}

// Actual primary static member's sole initializer names its own direct
// non-type parameter with the exact same Bool type (CP29 identity, not
// arbitrary constexpr storage or a member name whitelist).
bool Analyzer::expected_direct_bool_constant(const VariableEntity* v,bool expected) {
    if(!v||!v->templ||!v->templ->pattern||!v->owner||v->owner->kind!=ScopeKind::Class||
       !v->owner->entity||v->owner->entity->kind!=EntityKind::Class)return false;
    const auto* cls=static_cast<const ClassEntity*>(v->owner->entity);const auto* f=cls->templ;
    const auto* primary=f?f->pattern:nullptr;const auto* pf=primary?primary->templ:nullptr;
    const auto* h=pf?pf->head:nullptr;const auto* mp=v->templ->pattern;
    const auto same=[](const Type* a,const Type* b){return a&&b&&a->canonical&&a->canonical==b->canonical;};
    if(!f||f->role!=TemplateRole::Specialization||f->dependent||f->partial||f->explicit_specialization||
       f->explicit_instantiation||f->extern_instantiation||f->argument_count!=2||!f->arguments||!f->arguments[0]||
       !f->arguments[1]||!pf||pf->role!=TemplateRole::Template||!pf->definition_parameters||!h||h->count!=2||
       !h->parameters||!same(f->arguments[0],v->value.type)||f->arguments[1]->kind!=TypeKind::Value||
       f->arguments[1]->entity||!same(f->arguments[1]->element,v->value.type)||f->arguments[1]->bound!=uint64_t(expected)||
       mp->owner!=primary->scope||mp->name!=v->name||!mp->is_static||!mp->is_constexpr||mp->member||
       !mp->type||!mp->member_initializer||mp->member_initializer->kind!=syntax::InitializerKind::Assign)return false;
    const auto* tp=h->parameters[0];const auto* vp=h->parameters[1];
    if(!tp||!vp||tp->non_type||tp->pack||tp->template_template||!vp->non_type||vp->pack||vp->template_template||
       !same(vp->value_type,tp->type)||!same(mp->type->unqualified,tp->type))return false;
    const auto* init=mp->member_initializer->expression;
    const auto* n=init&&init->kind==syntax::ExprKind::Id?static_cast<const syntax::IdExpr*>(init)->name:nullptr;
    if(!n||n->global||n->dependent_qualifier||n->components.size!=1||n->last().kind!=syntax::NameComponentKind::Identifier||
       n->last().has_arguments||n->last().identifier!=vp->name)return false;
    const auto* e=names_.find(pf->definition_parameters,vp->name);const auto* b=e?e->value:nullptr;
    const auto* me=names_.find(cls->scope,v->name);const auto* mb=me?me->value:nullptr;
    return b&&b->kind==BindingKind::TemplateValue&&b->entity==vp&&b->declared_in==pf->definition_parameters&&
        same(b->type,vp->value_type)&&mb&&mb->entity==v&&mb->declared_in==cls->scope;
}

uint32_t Analyzer::consume_expected_assert_demands(const ClassInstantiation& frame,const syntax::StaticAssertDecl& decl,size_t begin) {
    if(host_objects_||types_.target()!=target_model::Target::Linux||template_depth_||
       frame.copy->members[0]!=&decl||demanded_variables_.size()<=begin||demanded_variables_.size()-begin>2)return 0;
    const auto* pat=static_cast<const syntax::StaticAssertDecl*>(frame.pattern->members[0]);
    const auto* root=decl.condition;const auto* written=pat->condition;
    if(!root||!written||root->kind!=syntax::ExprKind::Binary||written->kind!=syntax::ExprKind::Binary)return 0;
    const auto& op=static_cast<const syntax::BinaryExpr&>(*root);const auto& w=static_cast<const syntax::BinaryExpr&>(*written);
    if(op.op!=TokenKind::OP_LAND||w.op!=TokenKind::OP_LAND||!op.left||op.left->kind!=syntax::ExprKind::Unary||
       !w.left||w.left->kind!=syntax::ExprKind::Unary||!root->facts||(root->facts->flags&kOperatorCall))return 0;
    const auto& l=static_cast<const syntax::UnaryExpr&>(*op.left);const auto& wl=static_cast<const syntax::UnaryExpr&>(*w.left);
    if(l.op!=TokenKind::OP_LNOT||wl.op!=TokenKind::OP_LNOT||!op.left->facts||(op.left->facts->flags&kOperatorCall))return 0;
    const auto* a=expected_bool_read(l.operand,false,false);const auto* b=expected_bool_read(op.right,true,false);
    if(!a||!b||a==b||!expected_direct_bool_constant(a,false)||!expected_direct_bool_constant(b,true))return 0;
    const auto* cf=frame.entity->templ;const auto* pattern=cf?cf->pattern:nullptr;const auto* pf=pattern?pattern->templ:nullptr;
    const auto* arg=cf&&cf->arguments?cf->arguments[0]:nullptr;
    const auto* ns=pattern&&pattern->owner?pattern->owner->parent:nullptr;
    if(!arg||arg->cv||arg->is_reference()||IsVoid(arg)||!pf||!pf->head||pf->head->count!=1||!pf->head->parameters||
       !ns||ns->kind!=ScopeKind::Namespace)return 0;
    // Resolve the actual written predicate primary from its lexical
    // namespace; inspect existing selected concrete specialization and
    // its unique direct public base, not a new specialization request.
    const auto selected=[&](const syntax::Expr* expr,const VariableEntity* member,bool same)->bool {
        if(!expr||expr->kind!=syntax::ExprKind::Id)return false;
        const auto* n=static_cast<const syntax::IdExpr*>(expr)->name;
        if(!n||n->global||n->components.size!=2||n->last().kind!=syntax::NameComponentKind::Identifier||
           n->last().has_arguments||n->last().identifier!=member->name)return false;
        const auto& q=n->components[0];
        if(q.kind!=syntax::NameComponentKind::Identifier||!q.has_arguments||q.arguments.size!=(same?2u:1u))return false;
        const auto& wa=q.arguments[0];
        const syntax::Name* tn=nullptr;
        if(wa.type&&wa.type->specifiers.size==1&&wa.type->specifiers[0].kind==syntax::DeclSpecKind::Name) {
            const auto* d=wa.type->declarator;
            if(d&&(!d->abstract||d->name||d->nested||!d->pointers.empty()||!d->suffixes.empty()||d->attributes||
               d->pack!=syntax::PackPosition::None||d->c_prototype_star||d->c_nested_type_attributes))return false;
            tn=wa.type->specifiers[0].name;
        }
        else if(wa.expression&&wa.expression->kind==syntax::ExprKind::Id)tn=static_cast<const syntax::IdExpr*>(wa.expression)->name;
        if(!tn||tn->global||tn->components.size!=1||tn->last().has_arguments||tn->last().identifier!=pf->head->parameters[0]->name)return false;
        const auto* entry=names_.find(ns,q.identifier);const auto* tag=entry?entry->tag:nullptr;
        const auto* primary=tag&&IsClassTemplate(tag)&&tag->entity&&tag->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(tag->entity):nullptr;
        if(!primary||primary->owner!=ns||tag->declared_in!=ns)return false;
        const auto* inst=same?existing_binary_class_specialization(primary,arg,arg):existing_unary_class_specialization(primary,arg);
        const auto* f=inst?inst->templ:nullptr;const auto* base=inst?inst->bases:nullptr;
        return f&&f->pattern==primary&&inst->complete&&inst->empty&&inst->scope&&inst->base_count==1&&base&&!base->next&&
            !base->is_virtual&&base->access==Access::Public&&base->base==member->owner->entity&&
            !names_.find(inst->scope,member->name);
    };
    if(!selected(wl.operand,a,false)||!selected(w.right,b,true))return 0;
    // Only the exact newly appended suffix, and never a prior demand or
    // member actually read through storage. Validate all rows before pop.
    const auto count=demanded_variables_.size()-begin;
    for(size_t i=begin;i<demanded_variables_.size();++i) {
        const auto* v=demanded_variables_[i];
        if((v!=a&&v!=b)||!v->templ->demanded||v->templ->explicit_definition||read_through_storage(v))return 0;
        for(size_t j=0;j<i;++j)if(demanded_variables_[j]==v)return 0;
    }
    while(demanded_variables_.size()>begin) {
        demanded_variables_.back()->templ->demanded=false;
        demanded_variables_.pop_back();
    }
    return static_cast<uint32_t>(count);
}

void Analyzer::static_assertion(const syntax::StaticAssertDecl& decl, Scope* scope)
{
	if (semantic() && decl.independent_condition && decl.condition_checked)
		return;
	// 7p1: the message is a string-literal, which a user-defined string
	// literal (2.14.8, its token's kind) is not.
	if (decl.has_message && decl.user_defined_message)
		error(decl.location, "a static_assert message that is not a string literal");
	// A dependent condition waits for instantiation, which is outside PA6;
	// its non-dependent names are bound where they appear (14.6p10).
	if (template_depth_ != 0)
	{
		expression_walk(decl.condition, scope);
		if (semantic() && !failed())
			decl.independent_condition = !instantiation_dependent(*decl.condition, scope, true) &&
				fixed_expression(*decl.condition, scope);
		return;
	}
	const size_t expected_demand_begin=demanded_variables_.size();
	// Semantics mode types the condition first (overloaded calls in
	// unevaluated operands, 5.3.3), contextually converted to bool (7p4):
	// the conversion is evaluated with it.
	Constant value;
	if (c_source_ && semantic())
	{
		constant_operand(*decl.condition, scope);
		if (!integer_constant_expression(*decl.condition, scope, value, true))
			return;
	}
	else if (semantic())
	{
		BodyContext* saved = body_;
		BodyContext context = BodyContext();
		if (body_ == nullptr)
			body_ = &context;
		typed_value(*decl.condition, scope);
		// A deferred reserved builtin call (see deferrable_statement).
		if (deferred_reserved_call())
		{
			body_ = saved;
			return;
		}
		if (IsScopedEnumeration(decl.condition->facts->type))
			error(decl.condition->location, "a scoped enumeration value does not convert to bool");
		convert_to_bool(*decl.condition);
		body_ = saved;
		converted_constant(*decl.condition, value, true);
	}
	else
		constant_value(*decl.condition, scope, value, true);
	if (value.type->kind == TypeKind::Enum && static_cast<const EnumEntity*>(value.type->entity)->scoped)
		error(decl.condition->location, "a scoped enumeration value does not convert to bool");
	if (value.bits == 0) {
        // Keep the primary diagnostic unchanged. Only an actual cloned
        // class member static_assert in its owning instantiation gets a
        // separate, bounded class-identity note.
        if(semantic()&&!c_source_&&scope&&scope->kind==ScopeKind::Class&&
           !class_instantiations_.empty()) {
            const auto& frame=class_instantiations_.back();
            const auto* owner=frame.entity;
            const auto* templ=owner?owner->templ:nullptr;
            if(owner&&scope==owner->scope&&scope->entity==owner&&templ&&
               templ->role==TemplateRole::Specialization&&!templ->dependent&&
               frame.pattern&&frame.copy&&frame.pattern!=frame.copy&&
               frame.pattern->members.size==frame.copy->members.size&&frame.copy->members.size<=256) {
                for(uint32_t i=0;i<frame.copy->members.size;++i)
                    if(frame.copy->members[i]==&decl&&frame.pattern->members[i]&&
                       frame.pattern->members[i]!=&decl&&frame.pattern->members[i]->kind==syntax::DeclKind::StaticAssert) {
                        auto name=PrettyClassInstantiation(owner);
                        std::string note="in class template instantiation: ";
                        note+=name.empty()?"qualified arguments unavailable":name;
                        throw SemanticError(decl.location!=0?decl.location:substitution_location_,
                            "static assertion failed",note);
                    }
            }
        }
        // Diagnostic only: the actual selected, currently instantiated
        // static member function template body with one type argument,
        // in a concrete one-type class specialization. Do not force a
        // body/type, query layout, mutate facts or guess template args.
        if(semantic()&&!c_source_&&scope&&body_&&!body_->pattern&&body_->function) {
            const auto* function=body_->function;
            const auto* primary=function->primary;
            const auto* head=primary?HeadOf(primary):nullptr;
            const auto* args=ArgumentsOf(function);
            const Scope* lexical=scope;
            unsigned depth=0;
            while(lexical&&lexical->kind==ScopeKind::Block&&depth++<32)lexical=lexical->parent;
            const auto* owner_scope=function->owner;
            const auto* owner=owner_scope&&owner_scope->kind==ScopeKind::Class&&owner_scope->entity&&
                owner_scope->entity->kind==EntityKind::Class?
                static_cast<const ClassEntity*>(owner_scope->entity):nullptr;
            const auto* cf=owner?owner->templ:nullptr;
            const auto* class_head=cf&&cf->pattern&&cf->pattern->templ?cf->pattern->templ->head:nullptr;
            const auto one_type=[](const TemplateHead* h) {
                return h&&h->count==1&&h->trailing_pack==1&&h->parameters&&h->parameters[0]&&
                    !h->parameters[0]->pack&&!h->parameters[0]->non_type&&!h->parameters[0]->template_template;
            };
            const auto* origin=primary&&primary->body?primary:(primary?PatternOf(primary):nullptr);
            if(function->member&&function->is_static&&function->instantiated&&!function->explicit_specialization&&
               function->instantiation==FactState::InProgress&&function->scope&&lexical==function->scope&&
               lexical->entity==function&&primary&&primary!=function&&primary->owner==owner_scope&&
               primary->name==function->name&&one_type(head)&&args&&args[0]&&function->body&&
               origin&&origin->body&&function->body!=origin->body&&cf&&
               cf->role==TemplateRole::Specialization&&!cf->dependent&&!cf->explicit_specialization&&
               cf->argument_count==1&&cf->arguments&&cf->arguments[0]&&one_type(class_head)) {
                // Bounded existing diagnostic rendering, not the unbounded
                // PRETTY_FUNCTION spelling or a second specialization pass.
                const char* name=function->name?function->name->spelling:nullptr;
                unsigned n=0;
                if(name)while(n<=64&&name[n])++n;
                if(n&&n<=64) {
                    auto owner_name=PrettyClassInstantiation(owner);
                    if(owner_name.empty())owner_name=PrettyConstructionDiagnosticType(owner->type);
                    std::string note="in static member template instantiation: ";
                    note+=owner_name+"::"+std::string(name,n);
                    note+="; ownerArgument[0]="+PrettyConstructionDiagnosticType(cf->arguments[0]);
                    note+="; functionArgument[0]="+PrettyConstructionDiagnosticType(args[0]);
                    throw SemanticError(decl.location!=0?decl.location:substitution_location_,
                        "static assertion failed",note);
                }
            }
        }
		error(decl.location, "static assertion failed");
    }
    if(semantic()&&!c_source_&&!failed()&&scope&&scope->kind==ScopeKind::Namespace&&
       decl.condition&&decl.condition->kind==syntax::ExprKind::BuiltinTrait&&
       static_cast<const syntax::BuiltinTraitExpr*>(decl.condition)->trait==GnuTrait::IsSame&&
       value.type&&value.type->kind==TypeKind::Fundamental&&value.type->fundamental==FundamentalType::Bool&&
       !value.type->cv&&value.bits==1&&demanded_variables_.size()==expected_demand_begin)
        graph_.class_identity_assertion_observations.remember_assertion(decl.condition,&decl,scope,value.type,value.bits);
    if(semantic()&&!c_source_&&!failed()&&value.type&&value.type->kind==TypeKind::Fundamental&&
       value.type->fundamental==FundamentalType::Bool&&!value.type->cv&&value.bits==1) {
            // The selected actual Bool constant has one explicitly
            // written true initializer in both primary and concrete clone.
            // This is a value read only, never an address or reference.
            const auto true_member=[](const syntax::Decl* d,const Entity* selected,bool concrete) {
                if(!d||d->kind!=syntax::DeclKind::Simple)return false;
                const auto& s=static_cast<const syntax::SimpleDecl&>(*d);
                if(s.attributes||s.decomposition||s.declarators.size!=1||s.specifiers.size!=3)return false;
                const TokenKind spec[]={TokenKind::KW_STATIC,TokenKind::KW_CONSTEXPR,TokenKind::KW_BOOL};
                for(uint32_t i=0;i<3;++i)
                    if(s.specifiers[i].kind!=syntax::DeclSpecKind::Keyword||s.specifiers[i].keyword!=spec[i])return false;
                const auto& x=s.declarators[0];const auto* q=x.declarator;const auto* init=x.initializer;
                if(!q||q->abstract||q->nested||q->attributes||!q->pointers.empty()||!q->suffixes.empty()||
                   q->pack!=syntax::PackPosition::None||!q->name||q->name->global||q->name->components.size!=1||
                   q->name->last().has_arguments||q->name->last().identifier!=selected->name||
                   !x.declared||x.declared->entity!=selected||!init||init->kind!=syntax::InitializerKind::Assign||
                   !init->arguments.empty()||!init->expression||init->expression->kind!=syntax::ExprKind::KeywordLiteral||
                   static_cast<const syntax::KeywordLiteralExpr*>(init->expression)->keyword!=TokenKind::KW_TRUE)return false;
                const auto* facts=init->expression->facts;
                return !concrete||(facts&&facts->type&&facts->type->kind==TypeKind::Fundamental&&
                    facts->type->fundamental==FundamentalType::Bool&&!facts->type->cv&&
                    facts->category==ValueCategory::PRValue&&facts->value==1);
            };
        // Observe exact origin first, then consume only the selected
        // newly added pure value demand; unrelated suffix entries remain.
        const auto observe_expected_primary=[&] {
            if(class_instantiations_.empty()||!scope||scope->kind!=ScopeKind::Class)return;
            const auto& fr=class_instantiations_.back();const auto* owner=fr.entity;
            const auto* f=owner?owner->templ:nullptr;const auto* primary=f?f->pattern:nullptr;
            const auto* pf=primary?primary->templ:nullptr;const auto* head=pf?pf->head:nullptr;
            if(!owner||scope!=owner->scope||scope->entity!=owner||!f||f->role!=TemplateRole::Specialization||
               f->dependent||f->partial||f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
               f->argument_count!=2||!f->arguments||!pf||pf->role!=TemplateRole::Template||
               !head||head->count!=2||head->trailing_pack!=2||!head->parameters||!pf->definition_parameters||
               !fr.pattern||!fr.copy||fr.pattern==fr.copy||pf->definition!=fr.pattern||
               fr.pattern->key!=TokenKind::KW_CLASS||fr.copy->key!=TokenKind::KW_CLASS||
               fr.pattern->has_base_clause||fr.copy->has_base_clause||
               fr.pattern->members.size!=fr.copy->members.size||fr.pattern->members.size<5||
               fr.pattern->members.size>32||!primary->owner||primary->owner->kind!=ScopeKind::Namespace||
               !primary->name)return;
            const auto* owner_tag=names_.find(primary->owner,primary->name);
            if(!owner_tag||!owner_tag->tag||!IsClassTemplate(owner_tag->tag)||owner_tag->tag->entity!=primary)return;
            const auto& original=fr.pattern->members;const auto& clone=fr.copy->members;
            uint8_t ordinal=clone[0]==&decl?0:clone[1]==&decl?1:2;
            if(ordinal>1||decl.has_message)return;
            for(uint32_t i=0;i<4;++i) {
                const auto expected=i<2?syntax::DeclKind::StaticAssert:syntax::DeclKind::Simple;
                if(!original[i]||!clone[i]||original[i]==clone[i]||original[i]->kind!=expected||clone[i]->kind!=expected)return;
            }
            if(!original[4]||original[4]!=clone[4]||original[4]->kind!=syntax::DeclKind::Access||
               static_cast<const syntax::AccessDecl*>(original[4])->access!=TokenKind::KW_PUBLIC)return;
            const auto same=[](const Type* a,const Type* b){return a&&b&&a->canonical&&a->canonical==b->canonical;};
            for(uint32_t i=0;i<2;++i) {
                const auto* tp=head->parameters[i];
                if(!tp||tp->non_type||tp->template_template||tp->pack||tp->index!=i||!tp->name||
                   !tp->type||tp->type->kind!=TypeKind::TemplateParameter||tp->type->cv||!tp->canonical||
                   (head->defaults&&head->defaults[i])||(head->default_values&&head->default_values[i])||
                   !f->arguments[i]||!f->arguments[i]->canonical)return;
                const auto* entry=names_.find(pf->definition_parameters,tp->name);const auto* b=entry?entry->type:nullptr;
                if(!b||!b->entity||b->entity->kind!=EntityKind::TemplateParameter||
                   b->declared_in!=pf->definition_parameters||
                   static_cast<const TemplateParameterEntity*>(b->entity)->canonical!=tp->canonical||!same(b->type,tp->type))return;
            }
            const auto plain_argument=[](const syntax::TemplateArgument& arg,const Identifier* id) {
                if(arg.pack)return false;
                const syntax::Name* n=nullptr;
                if(arg.type&&arg.type->specifiers.size==1&&arg.type->specifiers[0].kind==syntax::DeclSpecKind::Name) {
                    const auto* d=arg.type->declarator;
                    if(d&&(!d->abstract||d->name||d->nested||!d->pointers.empty()||!d->suffixes.empty()||d->attributes||
                       d->pack!=syntax::PackPosition::None||d->c_prototype_star||d->c_nested_type_attributes))return false;
                    n=arg.type->specifiers[0].name;
                } else if(arg.expression&&arg.expression->kind==syntax::ExprKind::Id)
                    n=static_cast<const syntax::IdExpr*>(arg.expression)->name;
                return n&&!n->global&&n->components.size==1&&!n->last().has_arguments&&n->last().identifier==id;
            };
            const syntax::Name* names[2]={};
            for(unsigned i=0;i<2;++i) {
                const auto* a=static_cast<const syntax::StaticAssertDecl*>(original[i]);
                if(a->has_message||!a->condition||a->condition->kind!=syntax::ExprKind::Id)return;
                const auto* n=static_cast<const syntax::IdExpr*>(a->condition)->name;
                if(!n||n->global||n->typename_keyword||n->components.size!=5)return;
                for(uint32_t j=0;j<5;++j) {
                    const auto& q=n->components[j];
                    if(q.kind!=syntax::NameComponentKind::Identifier||q.template_keyword||!q.identifier||
                       q.has_arguments!=(j==3))return;
                }
                const auto& q=n->components[3];
                if(q.arguments.size!=1||!plain_argument(q.arguments[0],head->parameters[i]->name))return;
                names[i]=n;
            }
            const auto* n=names[ordinal];
            for(uint32_t j=0;j<5;++j)if(names[0]->components[j].identifier!=names[1]->components[j].identifier)return;
            // The actual expected primary also owns a written two-type
            // storage member and a Bool discriminant before public access.
            // These are syntax identity guards, not runtime storage proof.
            const auto& storage=static_cast<const syntax::SimpleDecl&>(*original[2]);
            const auto& has=static_cast<const syntax::SimpleDecl&>(*original[3]);
            if(storage.attributes||storage.decomposition||storage.declarators.size!=1||storage.specifiers.size!=1||
               storage.specifiers[0].kind!=syntax::DeclSpecKind::Name||storage.declarators[0].initializer||
               has.attributes||has.decomposition||has.declarators.size!=1||has.specifiers.size!=1||
               has.specifiers[0].kind!=syntax::DeclSpecKind::Keyword||has.specifiers[0].keyword!=TokenKind::KW_BOOL||
               has.declarators[0].initializer)return;
            const auto* st=storage.specifiers[0].name;
            if(!st||st->global||st->components.size!=4||st->last().arguments.size!=2||
               !plain_argument(st->last().arguments[0],head->parameters[0]->name)||
               !plain_argument(st->last().arguments[1],head->parameters[1]->name))return;
            const auto* v=expected_bool_read(decl.condition,true,false);
            const auto* alt=v&&v->owner&&v->owner->kind==ScopeKind::Class&&v->owner->entity&&
                v->owner->entity->kind==EntityKind::Class?static_cast<const ClassEntity*>(v->owner->entity):nullptr;
            const auto* af=alt?alt->templ:nullptr;const auto* ap=af?af->pattern:nullptr;
            const auto* apf=ap?ap->templ:nullptr;const auto* arg=f->arguments[ordinal];
            if(!v||!alt||!af||!ap||!apf||af->role!=TemplateRole::Specialization||af->dependent||af->partial||
               af->explicit_specialization||af->explicit_instantiation||af->extern_instantiation||af->argument_count!=1||
               !af->arguments||!same(af->arguments[0],arg)||v->name!=n->last().identifier||
               !v->templ||!v->templ->pattern||v->templ->pattern->owner!=ap->scope||
               !alt->complete||!alt->empty||alt->members||alt->member_count||alt->bases||alt->base_count)return;
            const Scope* ns=graph_.global;
            for(uint32_t i=0;i<3;++i) {
                if(st->components[i].identifier!=n->components[i].identifier||st->components[i].has_arguments)return;
                const auto* entry=names_.find(ns,n->components[i].identifier);const auto* b=entry?entry->type:nullptr;
                if(!b||b->kind!=BindingKind::Namespace||b->declared_in!=ns||!b->entity||
                   b->entity->kind!=EntityKind::Namespace||b->entity->owner!=ns)return;
                const auto* ne=static_cast<const NamespaceEntity*>(b->entity);
                if(!ne->scope||ne->scope->entity!=ne||ne->scope->parent!=ns)return;
                ns=ne->scope;
            }
            const auto* at=names_.find(ns,n->components[3].identifier);const auto* tag=at?at->tag:nullptr;
            const auto* storage_entry=names_.find(ns,st->last().identifier);
            const auto* storage_tag=storage_entry?storage_entry->tag:nullptr;
            const auto* storage_class=storage_tag&&storage_tag->entity&&storage_tag->entity->kind==EntityKind::Class?
                static_cast<const ClassEntity*>(storage_tag->entity):nullptr;
            const auto* sf=storage_class?storage_class->templ:nullptr;
            if(!tag||!IsClassTemplate(tag)||tag->entity!=ap||tag->declared_in!=ns||ap->owner!=ns||
               !storage_tag||!IsClassTemplate(storage_tag)||storage_tag->declared_in!=ns||!storage_class||
               storage_class->owner!=ns||storage_class->key!=TokenKind::KW_UNION||!sf||sf->role!=TemplateRole::Template||
               !sf->head||sf->head->count!=2)return;
            const auto* ac=graph_.expected_alternative_observations.copy(alt);
            if(!ac||ac->pattern!=apf->definition||!ac->concrete||ac->concrete->members.size!=6)return;
            for(uint32_t i=0;i<5;++i) {
                const auto* ob=graph_.expected_alternative_observations.assertion(ac->concrete->members[i]);
                if(!ob||ob->owner!=alt||ob->original!=ac->pattern->members[i]||
                   ob->concrete!=ac->concrete->members[i]||ob->bits!=1)return;
            }
            const auto member=[](const syntax::Decl* d)->const Entity* {
                if(!d||d->kind!=syntax::DeclKind::Simple)return nullptr;
                const auto& s=static_cast<const syntax::SimpleDecl&>(*d);
                if(s.declarators.size!=1||!s.declarators[0].declared)return nullptr;
                return s.declarators[0].declared->entity;
            };
            if(member(ac->pattern->members[5])!=v->templ->pattern||member(ac->concrete->members[5])!=v||
               expected_demand_begin>demanded_variables_.size())return;
            ExpectedPrimaryConstraintObservation ob;
            ob.owner=owner;ob.pattern=fr.pattern;ob.copy=fr.copy;ob.original=original[ordinal];ob.concrete=&decl;
            ob.alternative=alt;ob.selected=v;ob.argument=arg;ob.result=value.type;ob.bits=value.bits;ob.ordinal=ordinal;
            ob.demand_begin=expected_demand_begin;ob.new_demands=demanded_variables_.size()-expected_demand_begin;
            for(size_t i=0;i<expected_demand_begin;++i)if(demanded_variables_[i]==v)++ob.prior_demands;
            ob.prior_storage_read=read_through_storage(v);ob.complete_suffix=ob.new_demands<=4;
            if(ob.complete_suffix)for(size_t i=expected_demand_begin;i<demanded_variables_.size();++i)
                ob.suffix.push_back(demanded_variables_[i]);
            const auto index=ob.selected_index();
            if(!host_objects_&&types_.target()==target_model::Target::Linux&&
               index<ob.suffix.size()&&
               !graph_.expected_primary_constraint_observations.has_site(&decl)&&
               v->templ->demanded&&!v->templ->explicit_definition&&
               demanded_variables_.size()==expected_demand_begin+ob.suffix.size()&&
               demanded_variables_[expected_demand_begin+index]==v&&
               true_member(ac->pattern->members[5],v->templ->pattern,false)&&
               true_member(ac->concrete->members[5],v,true)) {
                // Whole suffix was captured above. The selected pointer
                // is unique in it and absent from the earlier prefix.
                // Erasing at this new index preserves every other actual
                // request, in original order, and all earlier indices.
                demanded_variables_.erase(demanded_variables_.begin()+expected_demand_begin+index);
                v->templ->demanded=false;
                ob.consumed=1;ob.consumed_member=v;
            }
            graph_.expected_primary_constraint_observations.remember(std::move(ob));
        };
        observe_expected_primary();
        // Observe only the genuine cloned one-argument error-owner
        // constraint. The exact newly appended pure Bool value demand
        // can be consumed only after all identities and initializer checks.
        const auto observe_unexpected=[&] {
            if(class_instantiations_.empty()||!scope||scope->kind!=ScopeKind::Class)return;
            const auto& fr=class_instantiations_.back();const auto* owner=fr.entity;
            const auto* f=owner?owner->templ:nullptr;const auto* primary=f?f->pattern:nullptr;
            const auto* pf=primary?primary->templ:nullptr;const auto* h=pf?pf->head:nullptr;
            if(!owner||scope->entity!=owner||!f||f->role!=TemplateRole::Specialization||f->dependent||
               f->partial||f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
               f->argument_count!=1||!f->arguments||!pf||pf->role!=TemplateRole::Template||
               !h||h->count!=1||!h->parameters||!pf->definition_parameters||
               !fr.pattern||!fr.copy||fr.pattern==fr.copy||pf->definition!=fr.pattern||
               fr.pattern->key!=TokenKind::KW_CLASS||fr.copy->key!=TokenKind::KW_CLASS||
               fr.pattern->members.size!=6||fr.copy->members.size!=6||fr.copy->members[0]!=&decl)return;
            const syntax::DeclKind kinds[]={syntax::DeclKind::StaticAssert,syntax::DeclKind::Simple,
                syntax::DeclKind::Access,syntax::DeclKind::SpecialMember,syntax::DeclKind::Function,syntax::DeclKind::Function};
            for(uint32_t i=0;i<6;++i) {
                const auto* original=fr.pattern->members[i];const auto* cloned=fr.copy->members[i];
                if(!original||!cloned||original->kind!=kinds[i]||cloned->kind!=kinds[i])return;
                // SyntaxCloner intentionally shares immutable Access
                // declarations. Only this exact public access node at
                // ordinal 2 is shared; typed member nodes must be cloned.
                if(i==2) {
                    if(original!=cloned||static_cast<const syntax::AccessDecl*>(original)->access!=TokenKind::KW_PUBLIC)return;
                } else if(original==cloned)return;
            }
            const auto* written=static_cast<const syntax::StaticAssertDecl*>(fr.pattern->members[0]);
            const auto* e=written->condition;
            if(written->has_message||decl.has_message||!e||e->kind!=syntax::ExprKind::Id)return;
            const auto* n=static_cast<const syntax::IdExpr*>(e)->name;
            if(!n||n->global||n->typename_keyword||n->components.size!=5)return;
            for(uint32_t i=0;i<5;++i) {
                const auto& q=n->components[i];
                if(q.kind!=syntax::NameComponentKind::Identifier||q.template_keyword||!q.identifier||
                   q.has_arguments!=(i==3))return;
            }
            const auto& q=n->components[3];
            if(q.arguments.size!=1||q.arguments[0].pack)return;
            const auto& a=q.arguments[0];const syntax::Name* tn=nullptr;
            if(a.type&&a.type->specifiers.size==1&&a.type->specifiers[0].kind==syntax::DeclSpecKind::Name) {
                const auto* d=a.type->declarator;
                if(d&&(!d->abstract||d->name||d->nested||!d->pointers.empty()||!d->suffixes.empty()||d->attributes||
                    d->pack!=syntax::PackPosition::None||d->c_prototype_star||d->c_nested_type_attributes))return;
                tn=a.type->specifiers[0].name;
            } else if(a.expression&&a.expression->kind==syntax::ExprKind::Id)
                tn=static_cast<const syntax::IdExpr*>(a.expression)->name;
            if(!tn||tn->global||tn->components.size!=1||tn->last().has_arguments||
               tn->last().identifier!=h->parameters[0]->name)return;
            const auto* v=expected_bool_read(decl.condition,true,false);
            const auto* alt=v&&v->owner&&v->owner->kind==ScopeKind::Class&&v->owner->entity&&
                v->owner->entity->kind==EntityKind::Class?static_cast<const ClassEntity*>(v->owner->entity):nullptr;
            const auto* af=alt?alt->templ:nullptr;const auto* ap=af?af->pattern:nullptr;
            const auto* apf=ap?ap->templ:nullptr;const auto* arg=f->arguments[0];
            if(!v||!alt||!af||!ap||!apf||af->role!=TemplateRole::Specialization||af->dependent||af->partial||
               af->explicit_specialization||af->explicit_instantiation||af->extern_instantiation||af->argument_count!=1||
               !af->arguments||!arg||!arg->canonical||!af->arguments[0]||
               af->arguments[0]->canonical!=arg->canonical||v->name!=n->last().identifier||
               !v->templ||!v->templ->pattern||v->templ->pattern->owner!=ap->scope||
               !alt->complete||!alt->empty||alt->members||alt->member_count||alt->bases||alt->base_count)return;
            const Scope* ns=graph_.global;
            for(uint32_t i=0;i<3;++i) {
                const auto* entry=names_.find(ns,n->components[i].identifier);
                const auto* b=entry?entry->type:nullptr;
                if(!b||b->kind!=BindingKind::Namespace||b->declared_in!=ns||!b->entity||
                   b->entity->kind!=EntityKind::Namespace||b->entity->owner!=ns)return;
                const auto* ne=static_cast<const NamespaceEntity*>(b->entity);
                if(!ne->scope||ne->scope->entity!=ne||ne->scope->parent!=ns)return;
                ns=ne->scope;
            }
            const auto* tag_entry=names_.find(ns,q.identifier);const auto* tag=tag_entry?tag_entry->tag:nullptr;
            if(!tag||!IsClassTemplate(tag)||tag->entity!=ap||tag->declared_in!=ns||ap->owner!=ns)return;
            const auto* ac=graph_.expected_alternative_observations.copy(alt);
            if(!ac||ac->pattern!=apf->definition||!ac->concrete||ac->concrete->members.size!=6)return;
            for(uint32_t i=0;i<5;++i) {
                const auto* ob=graph_.expected_alternative_observations.assertion(ac->concrete->members[i]);
                if(!ob||ob->owner!=alt||ob->original!=ac->pattern->members[i]||
                   ob->concrete!=ac->concrete->members[i]||ob->bits!=1)return;
            }
            const auto member=[](const syntax::Decl* d)->const Entity* {
                if(!d||d->kind!=syntax::DeclKind::Simple)return nullptr;
                const auto& s=static_cast<const syntax::SimpleDecl&>(*d);
                if(s.declarators.size!=1||!s.declarators[0].declared)return nullptr;
                return s.declarators[0].declared->entity;
            };
            if(member(ac->pattern->members[5])!=v->templ->pattern||member(ac->concrete->members[5])!=v||
               expected_demand_begin>demanded_variables_.size())return;
            UnexpectedConstraintObservation ob;
            ob.owner=owner;ob.pattern=fr.pattern;ob.copy=fr.copy;ob.original=written;ob.concrete=&decl;
            ob.alternative=alt;ob.selected=v;ob.argument=arg;ob.result=value.type;ob.bits=value.bits;
            ob.new_demands=demanded_variables_.size()-expected_demand_begin;
            for(size_t i=0;i<expected_demand_begin;++i)if(demanded_variables_[i]==v)++ob.prior_demands;
            ob.prior_storage_read=read_through_storage(v);
            // Correlate the exact earlier observed new selected demand to
            // its still-present actual vector entry at this later site.
            // This is observation only, not permission to consume prior.
            if(ob.prior_demands==1&&!ob.new_demands&&!ob.prior_storage_read) {
                const syntax::Decl* origin=nullptr;bool ambiguous=false;
                for(const auto& prior:graph_.expected_primary_constraint_observations.rows()) {
                    if(!prior.owner||prior.selected!=v||prior.alternative!=alt||!prior.argument||
                       prior.argument->canonical!=arg->canonical||prior.prior_demands||prior.prior_storage_read||prior.consumed||
                       !prior.complete_suffix||prior.new_demands!=1||prior.suffix.size()!=1||prior.suffix[0]!=v||
                       prior.demand_begin>=expected_demand_begin||demanded_variables_[prior.demand_begin]!=v)continue;
                    if(origin)ambiguous=true;else origin=prior.concrete;
                }
                if(!ambiguous)ob.prior_expected_primary=origin;
            }
            ob.complete_suffix=ob.new_demands<=4;
            if(ob.complete_suffix)for(size_t i=expected_demand_begin;i<demanded_variables_.size();++i)
                ob.suffix.push_back(demanded_variables_[i]);
            // Only the wholly new one-entry suffix, after the actual
            // successful constant evaluation. Never disturb earlier
            // demands, other entities or later address/reference demand.
            if(ob.complete_suffix&&ob.new_demands==1&&ob.suffix[0]==v&&!ob.prior_demands&&!ob.prior_storage_read&&
               !graph_.unexpected_constraint_observations.has_site(owner)&&v->templ->demanded&&
               !v->templ->explicit_definition&&demanded_variables_.size()==expected_demand_begin+1&&
               demanded_variables_.back()==v&&
               true_member(ac->pattern->members[5],v->templ->pattern,false)&&
               true_member(ac->concrete->members[5],v,true)) {
                v->templ->demanded=false;
                demanded_variables_.pop_back();
                ob.consumed=1;ob.consumed_member=v;
            }
            graph_.unexpected_constraint_observations.remember(std::move(ob));
        };
        observe_unexpected();
        const auto* frame=expected_alternative_frame();
        if(frame&&scope&&scope->kind==ScopeKind::Class&&scope->entity==frame->entity) {
            for(uint32_t i=0;i<5;++i)if(frame->copy->members[i]==&decl) {
                graph_.expected_alternative_observations.remember_copy(frame->entity,frame->pattern,frame->copy);
                const auto* first=demanded_variables_.size()>expected_demand_begin?demanded_variables_[expected_demand_begin]:nullptr;
                const auto* second=demanded_variables_.size()>expected_demand_begin+1?demanded_variables_[expected_demand_begin+1]:nullptr;
                const uint32_t consumed=i==0?consume_expected_assert_demands(*frame,decl,expected_demand_begin):0;
                graph_.expected_alternative_observations.remember_assert(&decl,frame->entity,
                    frame->pattern->members[i],&decl,value.type,value.bits,
                    demanded_variables_.size()>=expected_demand_begin?demanded_variables_.size()-expected_demand_begin:UINT64_MAX,
                    demanded_variables_.size()>expected_demand_begin?demanded_variables_[expected_demand_begin]:nullptr,
                    demanded_variables_.size()>expected_demand_begin+1?demanded_variables_[expected_demand_begin+1]:nullptr,
                    consumed,consumed?first:nullptr,consumed>1?second:nullptr);
            }
        }
    }
	if (semantic() && decl.independent_condition)
		decl.condition_checked = true;
}

} // namespace sema
