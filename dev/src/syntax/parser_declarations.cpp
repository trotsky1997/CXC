#include "syntax/parser.h"
#include "syntax/generic_parameters.h"
#include "syntax/module_probe.h"

#include <string>
#include <vector>

#include "lex/identifier_table.h"

namespace syntax {

namespace {

bool IsMemberFunctionSpecifier(TokenKind kind)
{
	return kind == TokenKind::KW_INLINE || kind == TokenKind::KW_VIRTUAL || kind == TokenKind::KW_EXPLICIT ||
		kind == TokenKind::KW_CONSTEXPR || kind == TokenKind::KW_CONSTEVAL || kind == TokenKind::KW_FRIEND ||
		kind == TokenKind::KW_STATIC;
}

bool IsAccessSpecifier(TokenKind kind)
{
	return kind == TokenKind::KW_PUBLIC || kind == TokenKind::KW_PROTECTED || kind == TokenKind::KW_PRIVATE;
}

} // namespace

Decl* Parser::parse_declaration(DeclContext context, Attribute* leading)
{
	NestingGuard nesting(*this);
	if (!c_source_ && cxx20_ && context == DeclContext::Namespace)
	{
		const auto first = tok();
		// Contextual spellings can still be ordinary declared type names.
		if (native_module_introducer(first))
		{
			const auto category = first.is_identifier() ? scopes_.lookup(first.identifier, false).category : NameCategory::None;
			if (category != NameCategory::Type && category != NameCategory::TypeTemplate)
				reject_native_module_declaration(tokens_);
		}
	}
	if (at_c_extension())
	{
		consume_c_extensions();
		const CExtensionScope extension(in_c_extension_);
		return parse_declaration(context, leading);
	}
	const uint32_t start = location();
	// The declaration's leading attributes, which every reading of it
	// starts from (a nested declaration has its own).
	struct LeadingAttributes
	{
		Attribute*& slot;
		Attribute* saved;
		LeadingAttributes(Attribute*& s, Attribute* first) : slot(s), saved(s) { slot = first; }
		~LeadingAttributes() { slot = saved; }
	} restore(leading_attributes_, leading);
	if (at_attribute())
	{
		bool standard = false;
		if (!collect_attributes(leading_attributes_, &standard, CAlignment::Declaration))
			return nullptr;
		if (accept(TokenKind::OP_SEMICOLON))
		{
			if (standard && context == DeclContext::Class)
			{
				fail();
				return nullptr;
			}
			return make<Decl>(DeclKind::Empty, start);
		}
	}
	const ParseToken token = tok();
	if (token.kind == ParseTokenKind::Simple)
	{
		switch (token.simple)
		{
		case TokenKind::KW_ASM:
			if (context == DeclContext::Class)
			{
				fail();
				return nullptr;
			}
			return parse_asm_declaration();
		case TokenKind::OP_SEMICOLON:
			next();
			return make<Decl>(DeclKind::Empty, start);
		case TokenKind::KW_NAMESPACE:
			return parse_namespace();
		case TokenKind::KW_INLINE:
			if (at(TokenKind::KW_NAMESPACE, 1))
				return parse_namespace();
			break;
		case TokenKind::KW_USING:
			return parse_using();
		case TokenKind::KW_CONCEPT:
			return parse_concept_definition();
		case TokenKind::KW_TEMPLATE:
			if (at(TokenKind::OP_LT, 1))
				return parse_template_declaration(context);
			return parse_explicit_instantiation(context);
		case TokenKind::KW_EXTERN:
			if (tok(1).is_literal() && (tok(1).flags & kStringLiteral) != 0)
				return parse_linkage_specification(context);
			if (at(TokenKind::KW_TEMPLATE, 1))
				return parse_explicit_instantiation(context);
			break;
		case TokenKind::KW_STATIC_ASSERT:
			return parse_static_assert();
		default:
			if (context == DeclContext::Class && IsAccessSpecifier(token.simple) && at(TokenKind::OP_COLON, 1))
			{
				AccessDecl* access = make<AccessDecl>(DeclKind::Access, start);
				access->access = token.simple;
				next();
				next();
				return access;
			}
			break;
		}
	}
	if (!c_source_ && context != DeclContext::Block)
	{
		if (at_deduction_guide())
			return parse_deduction_guide(start);
		Decl* special = nullptr;
		if (try_special_member(context, special))
			return special;
	}
	return parse_simple_or_function(context);
}

bool Parser::at_structured_binding()
{
	// C++17's structured binding declaration: after the decl-specifiers, a
	// ref-qualifier? then `[` (no attribute's `[[`).
	const uint32_t ahead = at(TokenKind::OP_AMP) || at(TokenKind::OP_LAND) ? 1 : 0;
	return at(TokenKind::OP_LSQUARE, ahead) && !at(TokenKind::OP_LSQUARE, ahead + 1);
}

Declarator* Parser::binding_declarator(const Identifier* name, TokenKind ref, uint32_t location)
{
	// `ref name`: the object e's (its ref-qualifier, or none: OP_COMMA) or
	// a binding's name.
	Declarator* declarator = make<Declarator>();
	*declarator = Declarator();
	declarator->location = location;
	if (ref != TokenKind::OP_COMMA)
	{
		PtrOperator* pointer = make<PtrOperator>();
		*pointer = PtrOperator();
		pointer->kind = ref;
		declarator->pointers = Slice<PtrOperator>{ pointer, 1 };
	}
	declarator->name = make_simple_name(name, location);
	return declarator;
}

bool Parser::parse_binding_names(TokenKind& ref, const Identifier*& hidden, std::vector<Declarator*>& names)
{
	// ref-qualifier? [ identifier-list ]: the names, and the name of the
	// object e they bind to (C++17's 11.5p1: unique, so unspellable): the
	// list as Itanium 5.1.4 shows the declaration, `[a, b]` (no other
	// declaration of one scope has it while the names are unique).
	ref = TokenKind::OP_COMMA;
	if (at(TokenKind::OP_AMP) || at(TokenKind::OP_LAND))
	{
		ref = tok().simple;
		next();
	}
	next();
	std::string spelling = "[";
	do
	{
		if (!at_identifier())
			return fail();
		const Identifier* name = tok().identifier;
		names.push_back(binding_declarator(name, TokenKind::OP_COMMA, location()));
		if (spelling.size() > 1)
			spelling += ", ";
		spelling.append(name->spelling, name->length);
		next();
	} while (accept(TokenKind::OP_COMMA));
	if (!expect(TokenKind::OP_RSQUARE))
		return false;
	spelling += ']';
	hidden = identifiers_.intern(spelling.data(), static_cast<uint32_t>(spelling.size()));
	return true;
}

Slice<InitDeclarator> Parser::binding_declarators(
	const std::vector<Declarator*>& names, const SpecifierInfo& info, const InitDeclarator& object)
{
	// The object e first, then each name alone: the analysis binds it to
	// its element of e (sema/analyzer_bindings.cpp).
	const uint32_t count = static_cast<uint32_t>(names.size() + 1);
	InitDeclarator* declarators = arena_.allocate_array<InitDeclarator>(count);
	declarators[0] = object;
	for (uint32_t i = 1; i < count; ++i)
	{
		declare_declarator(names[i - 1], info);
		declarators[i] = InitDeclarator();
		declarators[i].declarator = names[i - 1];
		declarators[i].initializer = nullptr;
	}
	return Slice<InitDeclarator>{ declarators, count };
}

Decl* Parser::parse_structured_binding(Slice<DeclSpecifier> specifiers, const SpecifierInfo& info, uint32_t start)
{
	// `specifiers ref? [ names ] initializer ;` (C++17's 11.5, an extension
	// here): one simple-declaration of the object e, `specifiers ref e
	// initializer`, and the names.
	TokenKind ref;
	const Identifier* hidden = nullptr;
	std::vector<Declarator*> names;
	if (!parse_binding_names(ref, hidden, names))
		return nullptr;
	if (!at(TokenKind::OP_ASS) && !at(TokenKind::OP_LBRACE) && !at(TokenKind::OP_LPAREN))
	{
		fail();
		return nullptr;
	}
	InitDeclarator object = InitDeclarator();
	object.declarator = binding_declarator(hidden, ref, start);
	object.initializer = parse_initializer(true);
	if (object.initializer == nullptr || !expect(TokenKind::OP_SEMICOLON))
		return nullptr;
	if (!cxx17_)
		require_cxx_extension(start, 17, "structured bindings are a C++17 extension");
	SimpleDecl* decl = make<SimpleDecl>(DeclKind::Simple, start);
	decl->specifiers = specifiers;
	decl->attributes = pending_attributes_;
	pending_attributes_ = nullptr;
	decl->declarators = binding_declarators(names, info, object);
	decl->decomposition = true;
	return decl;
}

bool Parser::at_deduction_guide()
{
	// Deduction-guide: explicit-specifier? template-name ( parameter-
	// declaration-clause ) -> simple-template-id ;. A conditional
	// explicit-specifier has its own balanced parentheses before the name.
	uint32_t ahead = at(TokenKind::KW_EXPLICIT) ? 1 : 0;
	if (ahead != 0 && at(TokenKind::OP_LPAREN, ahead))
	{
		uint32_t depth = 0;
		for (;; ++ahead)
		{
			const ParseToken token = tok(ahead);
			if (token.is_end())
				return false;
			if (token.is(TokenKind::OP_LPAREN))
				++depth;
			else if (token.is(TokenKind::OP_RPAREN) && --depth == 0)
			{
				++ahead;
				break;
			}
		}
	}
	if (!at_identifier(ahead) || !at(TokenKind::OP_LPAREN, ahead + 1) ||
		scopes_.lookup(tok(ahead).identifier, false).category != NameCategory::TypeTemplate)
		return false;
	uint32_t depth = 0;
	for (uint32_t i = ahead + 1;; ++i)
	{
		const ParseToken token = tok(i);
		if (token.is_end())
			return false;
		if (token.is(TokenKind::OP_LPAREN))
			++depth;
		else if (token.is(TokenKind::OP_RPAREN) && --depth == 0)
			return at(TokenKind::OP_ARROW, i + 1);
	}
}

Decl* Parser::parse_deduction_guide(uint32_t start)
{
	DeductionGuideDecl* guide = make<DeductionGuideDecl>(DeclKind::DeductionGuide, start);
	guide->is_explicit = accept(TokenKind::KW_EXPLICIT);
	if (guide->is_explicit && at(TokenKind::OP_LPAREN))
	{
		if (!cxx20_)
			require_cxx_extension(start, 20, "conditional explicit is a C++20 extension");
		guide->explicit_condition = parse_decltype_operand();
		if (guide->explicit_condition == nullptr)
			return nullptr;
	}
	guide->name = tok().identifier;
	next();
	guide->parameters = parse_parameter_clause(nullptr, true);
	if (guide->parameters == nullptr || !expect(TokenKind::OP_ARROW))
		return nullptr;
	Scope* outer = scopes_.enter(parameter_scope_);
	guide->result = parse_type_id();
	if (outer != nullptr)
		scopes_.set_current(outer);
	if (guide->result == nullptr || !expect(TokenKind::OP_SEMICOLON))
		return nullptr;
	return guide;
}

Decl* Parser::parse_namespace()
{
	const uint32_t start = location();
	const bool is_inline = accept(TokenKind::KW_INLINE);
	if (!expect(TokenKind::KW_NAMESPACE))
		return nullptr;
	if (at_identifier() && at(TokenKind::OP_ASS, 1))
	{
		if(is_inline) { fail(); return nullptr; }
		NamespaceAliasDecl* alias = make<NamespaceAliasDecl>(DeclKind::NamespaceAlias, start);
		alias->name = tok().identifier;
		next();
		next();
		NameInfo info;
		alias->target = parse_name(NameMode::Namespace, info);
		if (alias->target == nullptr || !expect(TokenKind::OP_SEMICOLON))
			return nullptr;
		scopes_.declare(scopes_.current(), alias->name, NameBinding{ NameCategory::Namespace, false, info.scope });
		return alias;
	}
	// Attributes before or (GNU ones) after the name: abi_tag is kept.
	Attribute* attributes = nullptr;
	if (!collect_attributes(attributes))
		return nullptr;
	NamespaceDecl* ns = make<NamespaceDecl>(DeclKind::Namespace, start);
	ns->is_inline = is_inline;
	ns->name = nullptr;
	if (at_identifier())
	{
		ns->name = tok().identifier;
		next();
	}
	if (!collect_attributes(attributes))
		return nullptr;
	ns->attributes = attributes;
	Scope* enclosing = scopes_.current();
	NamespaceDecl* innermost = ns;
	enter_namespace(*innermost);
	// C++17's nested namespace definition is the corresponding sequence
	// of namespace definitions. Keep those declarations and scopes so all
	// later consumers use the same typed namespace facts as a braced form.
	while (accept(TokenKind::OP_COLON2))
	{
		const bool nested_inline = accept(TokenKind::KW_INLINE);
		if (ns->name == nullptr || is_inline || !at_identifier())
		{
			fail();
			scopes_.set_current(enclosing);
			return nullptr;
		}
		if (!cxx17_ && innermost == ns)
			require_cxx_extension(start, 17, "nested namespace definitions are a C++17 extension");
		NamespaceDecl* nested = make<NamespaceDecl>(DeclKind::Namespace, location());
		nested->name = tok().identifier;
		if(nested_inline && !cxx20_)
			require_cxx_extension(start,20,"inline nested namespace requires C++20");
		nested->is_inline = nested_inline;
		next();
		Decl* child = nested;
		innermost->declarations = Slice<Decl*>{ arena_.copy_array(&child, 1), 1 };
		innermost = nested;
		enter_namespace(*innermost);
	}
	ListFrame<Decl*> declarations(decls_);
	const bool parsed = expect(TokenKind::OP_LBRACE) &&
		parse_declaration_seq(declarations, true, DeclContext::Namespace) && expect(TokenKind::OP_RBRACE);
	scopes_.set_current(enclosing);
	if (!parsed)
		return nullptr;
	innermost->declarations = declarations.take(arena_);
	return ns;
}

void Parser::enter_namespace(const NamespaceDecl& ns)
{
	// A reopened namespace continues its scope; an unnamed or inline one is
	// nominated by its enclosing namespace (7.3.1.1, 7.3.1p8).
	Scope* enclosing = scopes_.current();
	const Identifier* key = ns.name != nullptr ? ns.name : unnamed_namespace_;
	const NameBinding existing = scopes_.own(enclosing, key);
	Scope* scope = existing.category == NameCategory::Namespace ? existing.scope : nullptr;
	if (scope == nullptr)
	{
		scope = scopes_.push(ScopeKind::Namespace, ns.name);
		scopes_.set_current(enclosing);
		scopes_.declare(enclosing, key, NameBinding{ NameCategory::Namespace, false, scope });
	}
	if (ns.name == nullptr || ns.is_inline)
		scopes_.add_edge(enclosing, scope);
	scopes_.enter(scope);
}

Decl* Parser::parse_using()
{
	const uint32_t start = location();
	const bool is_template = pending_template_;
	pending_template_ = false;
	if (!expect(TokenKind::KW_USING))
		return nullptr;
	if (accept(TokenKind::KW_NAMESPACE))
	{
		UsingDecl* directive = make<UsingDecl>(DeclKind::UsingDirective, start);
		directive->typename_keyword = false;
		directive->if_exists = false;
		NameInfo info;
		directive->target = parse_name(NameMode::Namespace, info);
		if (directive->target == nullptr || !expect(TokenKind::OP_SEMICOLON))
			return nullptr;
		if (info.category == NameCategory::Namespace && info.scope != nullptr)
			scopes_.add_using_directive(scopes_.current(), info.scope);
		return directive;
	}
	if (accept(TokenKind::KW_ENUM))
	{
		if (!cxx20_ || is_template)
		{
			fail();
			return nullptr;
		}
		UsingDecl* declaration = make<UsingDecl>(DeclKind::UsingDeclaration, start);
		declaration->using_enum = true;
		declaration->typename_keyword = false;
		declaration->if_exists = false;
		NameInfo info;
		declaration->target = parse_name(NameMode::Type, info);
		if (declaration->target == nullptr || declaration->target->last().kind != NameComponentKind::Identifier ||
			!expect(TokenKind::OP_SEMICOLON))
			return nullptr;
		if (info.scope != nullptr && info.scope->kind == ScopeKind::Enum)
		{
			const auto* enumeration = static_cast<const EnumScope*>(info.scope);
			if (enumeration->definition == nullptr)
			{
				// An alias can still name the opaque declaration's scope after
				// a later definition replaces its original binding.
				const NameBinding updated = scopes_.own(enumeration->parent, enumeration->name);
				if (updated.scope != nullptr && updated.scope->kind == ScopeKind::Enum)
					enumeration = static_cast<const EnumScope*>(updated.scope);
			}
			if (enumeration->definition != nullptr)
				for (const Enumerator& member : enumeration->definition->enumerators)
					scopes_.declare(scopes_.current(), member.name, NameBinding{ NameCategory::Value, false, nullptr });
		}
		return declaration;
	}
	if (at_identifier() && (at(TokenKind::OP_ASS, 1) || at_attribute(1)))
	{
		AliasDecl* alias = make<AliasDecl>(DeclKind::Alias, start);
		alias->name = tok().identifier;
		alias->name_location = location();
		next();
		Attribute* attributes = nullptr;
		if (!collect_attributes(attributes) || !expect(TokenKind::OP_ASS))
			return nullptr;
		alias->attributes = attributes;
		SpecifierInfo type_info = SpecifierInfo();
		alias->type = parse_type_id(DeclaratorMode::Abstract, true, &type_info);
		if (alias->type == nullptr || !expect(TokenKind::OP_SEMICOLON))
			return nullptr;
		// A vector attribute of the alias makes its type a vector (GCC and
		// Clang), as among a typedef's specifiers.
		if (attributes != nullptr)
		{
			ListFrame<DeclSpecifier> specifiers(specs_);
			for (const DeclSpecifier& specifier : alias->type->specifiers)
				specifiers.push(specifier);
			const size_t written = specifiers.size();
			type_attributes(attributes, specifiers);
			if (specifiers.size() != written)
			{
				alias->type->specifiers = specifiers.take(arena_);
				for (uint32_t i = static_cast<uint32_t>(written); i < alias->type->specifiers.size; ++i)
					if (alias->type->specifiers[i].kind == DeclSpecKind::Mode)
						alias->type->specifiers[i].keyword = TokenKind::KW_USING;
			}
		}
		// An alias template of a member a template-id reaches (`typename
		// traits<T>::type`) has no known class: a specialization, declared
		// before or after it, may make the member another class for its
		// arguments. One of a class or template-id names its type's members
		// (`template<class T> using A = B<T>;`), as another alias does.
		NameBinding binding{ is_template ? NameCategory::TypeTemplate : NameCategory::Type, false,
			is_template && type_info.type_template_member ? nullptr : type_id_scope_ };
		note_type_name(type_info, binding, is_template);
		if (!is_template)
			binding.alternatives = type_id_record_;
		scopes_.declare(declaration_scope(), alias->name, binding);
		return alias;
	}
	UsingDecl* first = parse_using_declarator(start);
	if (first == nullptr)
		return nullptr;
	UsingDecl* last = first;
	while (at(TokenKind::OP_COMMA))
	{
		if (!cxx17_)
			require_cxx_extension(location(), 17, "a list of using-declarators requires C++17");
		next();
		last->following = parse_using_declarator(location());
		if (last->following == nullptr)
			return nullptr;
		last = last->following;
	}
	return expect(TokenKind::OP_SEMICOLON) ? first : nullptr;
}

UsingDecl* Parser::parse_using_declarator(uint32_t start)
{
	UsingDecl* declaration = make<UsingDecl>(DeclKind::UsingDeclaration, start);
	declaration->typename_keyword = accept(TokenKind::KW_TYPENAME);
	declaration->if_exists = false;
	NameInfo info;
	declaration->target = parse_name(NameMode::Declarator, info);
	declaration->pack = accept(TokenKind::OP_DOTS);
	// GNU attributes after the name (Clang's using_if_exists).
	Attribute* attributes = nullptr;
	if (declaration->target == nullptr || !collect_attributes(attributes))
		return nullptr;
	for (const Attribute* attribute = attributes; attribute != nullptr; attribute = attribute->next)
		declaration->if_exists = declaration->if_exists || attribute->kind == AttributeKind::UsingIfExists;
	const NameComponent& last = declaration->target->last();
	if (last.kind == NameComponentKind::Identifier)
	{
		NameBinding binding{ info.category, false, info.scope };
		if (info.specialization && binding.scope != nullptr)
			binding.flags |= NameBinding::kSpecialization;
		if (declaration->typename_keyword && binding.category == NameCategory::None)
			binding.category = NameCategory::Type;
		if (binding.category != NameCategory::None)
			scopes_.declare(scopes_.current(), last.identifier, binding);
	}
	return declaration;
}

Decl* Parser::parse_static_assert()
{
	const ParseToken keyword = tok();
	if (c_source_)
		require_c_extension(keyword, CEdition::C11, "_Static_assert is a C11 extension");
	StaticAssertDecl* assertion = make<StaticAssertDecl>(DeclKind::StaticAssert, keyword.location);
	assertion->has_message = false;
	assertion->user_defined_message = false;
	if (!expect(TokenKind::KW_STATIC_ASSERT) || !expect(TokenKind::OP_LPAREN))
		return nullptr;
	assertion->condition = parse_assignment_expression();
	if (assertion->condition == nullptr)
		return nullptr;
	if (accept(TokenKind::OP_COMMA))
	{
		if (!tok().is_literal() || (tok().flags & kStringLiteral) == 0)
		{
			fail();
			return nullptr;
		}
		assertion->has_message = true;
		assertion->user_defined_message = tok().kind == ParseTokenKind::UserDefinedLiteral;
		assertion->message = tok().spelling;
		next();
	}
	if (!expect(TokenKind::OP_RPAREN) || !expect(TokenKind::OP_SEMICOLON))
		return nullptr;
	if (!assertion->has_message)
	{
		if (c_source_)
			require_c_extension(keyword, CEdition::C23, "_Static_assert without a message is a C23 extension");
		else if (!cxx17_)
			require_cxx_extension(assertion->location, 17, "static_assert without a message is a C++17 extension");
	}
	return assertion;
}

Decl* Parser::parse_linkage_specification(DeclContext context)
{
	if (c_source_)
	{
		fail();
		return nullptr;
	}
	LinkageDecl* linkage = make<LinkageDecl>(DeclKind::Linkage, location());
	next();
	if (tok().kind == ParseTokenKind::UserDefinedLiteral)
	{
		fail();
		return nullptr;
	}
	// The string-literal's contents, without its quotes.
	const TokenSpelling literal = tok().spelling;
	linkage->language = TokenSpelling{ literal.text + 1, literal.length >= 2 ? literal.length - 2 : 0 };
	next();
	ListFrame<Decl*> declarations(decls_);
	linkage->braced = accept(TokenKind::OP_LBRACE);
	if (linkage->braced)
	{
		if (!parse_declaration_seq(declarations, true, context) || !expect(TokenKind::OP_RBRACE))
			return nullptr;
	}
	else
	{
		Decl* decl = parse_declaration(context);
		if (decl == nullptr)
			return nullptr;
		declarations.push(decl);
	}
	linkage->declarations = declarations.take(arena_);
	return linkage;
}

Decl* Parser::parse_template_declaration(DeclContext context)
{
	const uint32_t start = location();
	if (!expect(TokenKind::KW_TEMPLATE))
		return nullptr;
	Scope* enclosing = scopes_.current();
	scopes_.push(ScopeKind::Template, nullptr);
	TemplateParameterList* parameters = parse_template_parameter_clause();
	if (parameters == nullptr)
		return nullptr;
	TemplateDecl* decl;
	if (accept(TokenKind::KW_REQUIRES))
	{
		ConstrainedTemplateDecl* constrained = make<ConstrainedTemplateDecl>(DeclKind::ConstrainedTemplate, start);
		constrained->constraint = parse_constraint_expression();
		if (constrained->constraint == nullptr)
			return nullptr;
		decl = constrained;
	}
	else
		decl = make<TemplateDecl>(DeclKind::Template, start);
	decl->parameters = parameters;
	pending_template_ = !parameters->parameters.empty();
	const TemplateParameterList* const enclosing_head = template_head_;
	template_head_ = parameters;
	decl->declaration = parse_declaration(context);
	template_head_ = enclosing_head;
	pending_template_ = false;
	scopes_.set_current(enclosing);
	if (decl->declaration == nullptr)
		return nullptr;
	return decl;
}

Decl* Parser::parse_explicit_instantiation(DeclContext context)
{
	ExplicitInstantiationDecl* decl = make<ExplicitInstantiationDecl>(DeclKind::ExplicitInstantiation, location());
	decl->is_extern = accept(TokenKind::KW_EXTERN);
	if (!expect(TokenKind::KW_TEMPLATE))
		return nullptr;
	decl->declaration = parse_declaration(context);
	if (decl->declaration == nullptr)
		return nullptr;
	return decl;
}

TemplateParameterList* Parser::parse_template_parameter_clause()
{
	TemplateParameterList* list = make<TemplateParameterList>();
	list->location = location();
	if (!expect(TokenKind::OP_LT))
		return nullptr;
	const bool saved_angle = angle_;
	angle_ = true;
	ListFrame<TemplateParameter*> parameters(template_params_);
	bool parsed = true;
	if (!at_close_angle())
	{
		do
		{
			TemplateParameter* parameter = parse_template_parameter();
			if (parameter == nullptr)
			{
				parsed = false;
				break;
			}
			parameters.push(parameter);
		} while (accept(TokenKind::OP_COMMA));
	}
	angle_ = saved_angle;
	if (!parsed || !at_close_angle())
	{
		fail();
		return nullptr;
	}
	next();
	list->parameters = parameters.take(arena_);
	return list;
}

TemplateParameter* Parser::parse_template_parameter()
{
	TemplateParameter* parameter = make<TemplateParameter>();
	*parameter = TemplateParameter();
	parameter->location = location();
	if (at(TokenKind::KW_TEMPLATE))
	{
		// A template template-parameter; its own parameters are scoped.
		parameter->kind = TemplateParameterKind::Template;
		next();
		Scope* enclosing = scopes_.current();
		scopes_.push(ScopeKind::Template, nullptr);
		parameter->parameters = parse_template_parameter_clause();
		scopes_.set_current(enclosing);
		if (parameter->parameters == nullptr)
			return nullptr;
		const bool predicate = at(TokenKind::KW_CONCEPT);
		const bool variable = at(TokenKind::KW_AUTO);
		if (!at(TokenKind::KW_CLASS) && !at(TokenKind::KW_TYPENAME) &&
			!(cxx26_ && (predicate || variable)))
		{
			fail();
			return nullptr;
		}
		parameter->key = tok().simple;
		next();
		parameter->pack = accept(TokenKind::OP_DOTS);
		if (at_identifier())
		{
			parameter->name = tok().identifier;
			next();
		}
		if (accept(TokenKind::OP_ASS))
		{
			parameter->default_type = parse_type_id();
			if (parameter->default_type == nullptr)
				return nullptr;
		}
		if (parameter->name != nullptr)
			scopes_.declare(scopes_.current(), parameter->name,
				NameBinding{ predicate ? NameCategory::Concept :
					variable ? NameCategory::FunctionTemplate : NameCategory::TypeTemplate,
					parameter->pack, nullptr, true });
		return parameter;
	}
	const bool type_key = at(TokenKind::KW_CLASS) || at(TokenKind::KW_TYPENAME);
	Name* constraint = type_key ? nullptr : parse_type_constraint();
	const bool constrained_value = constraint != nullptr && at_constrained_placeholder();
	const bool type_parameter = (constraint != nullptr && !constrained_value) ||
		(type_key &&
			(at(TokenKind::OP_DOTS, 1) || at(TokenKind::OP_COMMA, 1) || at(TokenKind::OP_GT, 1) ||
				at(TokenKind::OP_ASS, 1) ||
				(at_identifier(1) &&
					(at(TokenKind::OP_COMMA, 2) || at(TokenKind::OP_GT, 2) || at(TokenKind::OP_ASS, 2)))));
	if (type_parameter)
	{
		parameter->kind = constraint == nullptr ? TemplateParameterKind::Type : TemplateParameterKind::ConstrainedType;
		parameter->key = constraint == nullptr ? tok().simple : TokenKind::KW_TYPENAME;
		if (constraint == nullptr)
			next();
		else
		{
			DeclSpecifier specifier = {};
			specifier.kind = DeclSpecKind::Name;
			specifier.name = constraint;
			specifier.location = constraint->location;
			parameter->specifiers = { arena_.copy_array(&specifier, 1), 1 };
		}
		parameter->pack = accept(TokenKind::OP_DOTS);
		if (at_identifier())
		{
			parameter->name = tok().identifier;
			next();
		}
		if (accept(TokenKind::OP_ASS))
		{
			parameter->default_type = parse_type_id();
			if (parameter->default_type == nullptr)
				return nullptr;
		}
		// A parameter's kind replaces what its name meant before.
		if (parameter->name != nullptr)
			scopes_.declare(
				scopes_.current(), parameter->name, NameBinding{ NameCategory::Type, parameter->pack, nullptr, true });
		return parameter;
	}
	parameter->kind = TemplateParameterKind::NonType;
	SpecifierInfo info;
	{
		ListFrame<DeclSpecifier> specifiers(specs_);
		if (constrained_value)
		{
			DeclSpecifier specifier = {};
			specifier.location = constraint->location;
			constrained_placeholder(specifier, constraint);
			specifiers.push(specifier);
			info = SpecifierInfo();
			info.has_type = true;
			const uint8_t saved_definite = definite_type_;
			definite_type_ = kTypeOnly;
			const bool parsed = parse_decl_specifiers(specifiers, info);
			definite_type_ = saved_definite;
			if (!parsed)
				return nullptr;
		}
		else if (!parse_decl_specifier_seq(specifiers, info, false, true))
			return nullptr;
		if (specifiers.size() == 0)
		{
			fail();
			return nullptr;
		}
		parameter->specifiers = specifiers.take(arena_);
	}
	parameter->pack = accept(TokenKind::OP_DOTS);
	Declarator* declarator = parse_declarator(DeclaratorMode::Parameter);
	if (declarator == nullptr)
		return nullptr;
	if (!declarator_is_empty(declarator))
		parameter->declarator = declarator;
	if (accept(TokenKind::OP_ASS))
	{
		parameter->default_value = parse_assignment_expression();
		if (parameter->default_value == nullptr)
			return nullptr;
		// The course reference dumps the lone-literal default of an unnamed
		// `int` parameter with its token kind.
		const Name* name = declarator_name(parameter->declarator);
		if (name == nullptr && info.only_int && parameter->default_value->kind == ExprKind::Literal)
			static_cast<LiteralExpr*>(parameter->default_value)->token_form = true;
	}
	const Name* name = declarator_name(parameter->declarator);
	if (name != nullptr && !name->qualified() && name->last().kind == NameComponentKind::Identifier)
		scopes_.declare(scopes_.current(), name->last().identifier,
			NameBinding{ NameCategory::Value, IsParameterPack(*parameter), nullptr, true });
	return parameter;
}

// ------------------------------------------------------------ special members

bool Parser::special_member_ahead(DeclContext context, Name*& name, bool parenthesized)
{
	// A constructor, destructor or conversion function declared without a
	// type: `C(`, `~C(`, `operator T(` in a class; `X::X(`, `X::~X(`,
	// `X::operator T(` anywhere.
	name = nullptr;
	const auto follows_name = [&](uint32_t ahead) {
		return at(TokenKind::OP_LPAREN, ahead) || (parenthesized && at(TokenKind::OP_RPAREN, ahead));
	};
	if (context == DeclContext::Class)
	{
		const Identifier* class_name = class_names_.empty() ? nullptr : class_names_.back();
		if (at_identifier() && class_name != nullptr && tok().identifier == class_name && follows_name(1))
		{
			name = make_simple_name(class_name, location());
			next();
			return true;
		}
		if ((at(TokenKind::OP_COMPL) && at_identifier(1)) || at(TokenKind::KW_OPERATOR))
		{
			NameInfo info;
			name = parse_name(NameMode::Declarator, info);
			if (name == nullptr || !follows_name(0))
				return false;
			const NameComponentKind kind = name->last().kind;
			return kind == NameComponentKind::Destructor || kind == NameComponentKind::Conversion;
		}
	}
	if (!at_identifier() && !at(TokenKind::OP_COLON2))
		return false;
	NameInfo info;
	name = parse_name(NameMode::Declarator, info);
	if (name == nullptr || !name->qualified() || name->components.size < 2 || !follows_name(0))
		return false;
	const NameComponent& last = name->last();
	if (last.kind == NameComponentKind::Destructor || last.kind == NameComponentKind::Conversion)
		return true;
	const NameComponent& owner = name->components[name->components.size - 2];
	return last.kind == NameComponentKind::Identifier && !last.has_arguments &&
		owner.kind == NameComponentKind::Identifier && owner.identifier == last.identifier;
}

bool Parser::try_special_member(DeclContext context, Decl*& decl)
{
	decl = nullptr;
	Tentative tentative(*this);
	const uint32_t start = location();
	ListFrame<DeclSpecifier> specifiers(specs_);
	uint32_t conditional_explicit = 0;
	// Keep tentative attributes separate from the retained prefix: rollback
	// releases their nodes. Join the chains only after committing.
	pending_attributes_ = nullptr;
	for (;;)
	{
		if (!collect_attributes(pending_attributes_))
			return false;
		if (tok().kind != ParseTokenKind::Simple || !IsMemberFunctionSpecifier(tok().simple))
			break;
		DeclSpecifier specifier = DeclSpecifier();
		specifier.kind = DeclSpecKind::Keyword;
		specifier.keyword = tok().simple;
		specifier.location = location();
		next();
		if (specifier.keyword == TokenKind::KW_EXPLICIT && at(TokenKind::OP_LPAREN))
		{
			// C++20 explicit(constant-expression), which the course accepts.
			specifier.operand = parse_decltype_operand();
			if (specifier.operand == nullptr)
				return false;
			conditional_explicit = specifier.location;
		}
		specifiers.push(specifier);
	}
	Name* name = nullptr;
	Declarator* declarator = nullptr;
	if (at(TokenKind::OP_LPAREN))
	{
		Scope* member_of = nullptr;
		Attribute* attributes = pending_attributes_;
		pending_attributes_ = nullptr;
		declarator = parse_parenthesized_special_member(context, name, member_of);
		pending_attributes_ = attributes;
		if (declarator == nullptr)
			return false;
	}
	else if (!special_member_ahead(context, name))
	{
		return false;
	}
	decl = parse_special_member(context, specifiers.take(arena_), name, declarator, start, tentative);
	if (decl == nullptr)
		return tentative.committed();
	tentative.commit();
	if (!cxx20_ && conditional_explicit != 0)
		require_cxx_extension(conditional_explicit, 20, "conditional explicit is a C++20 extension");
	if (leading_attributes_ != nullptr)
	{
		Attribute* tail = leading_attributes_;
		while (tail->next != nullptr)
			tail = tail->next;
		SpecialMemberDecl* member = static_cast<SpecialMemberDecl*>(decl);
		tail->next = member->attributes;
		member->attributes = leading_attributes_;
	}
	return true;
}

Declarator* Parser::parse_parenthesized_special_member(DeclContext context, Name*& name, Scope*& member_of)
{
	NestingGuard nesting(*this);
	const uint32_t start = location();
	next();
	Declarator* nested = nullptr;
	if (at(TokenKind::OP_LPAREN))
		nested = parse_parenthesized_special_member(context, name, member_of);
	else if (special_member_ahead(context, name, true))
		nested = parse_special_member_declarator(name, member_of);
	if (nested == nullptr || !expect(TokenKind::OP_RPAREN))
		return nullptr;
	Declarator* declarator = make<Declarator>();
	*declarator = Declarator();
	declarator->location = start;
	declarator->nested = nested;
	special_member_clause_ = true;
	const bool parsed = parse_declarator_suffixes(DeclaratorMode::Named, declarator, true, member_of);
	special_member_clause_ = false;
	return parsed ? declarator : nullptr;
}

Declarator* Parser::parse_special_member_declarator(Name* name, Scope*& member_of)
{
	pending_template_ = false;
	Declarator* declarator = make<Declarator>();
	*declarator = Declarator();
	declarator->name = name;
	declarator->location = name->location;
	member_of = nullptr;
	if (name->qualified())
	{
		// The class the member belongs to, for lookups in its body.
		Name prefix = *name;
		prefix.components.size -= 1;
		NameInfo info = NameInfo{ NameCategory::None, PrefixState::Unqualified, false, false, false, false, false,
			false, false, false, 0, nullptr, nullptr, nullptr };
		if (prefix.global)
		{
			info.prefix = PrefixState::Known;
			info.prefix_scope = scopes_.global();
		}
		for (const NameComponent& component : prefix.components)
			advance_prefix(component, info, true, true);
		if (info.prefix == PrefixState::Known)
			member_of = info.prefix_scope;
	}
	function_scope_ = nullptr;
	special_member_clause_ = true;
	const bool suffixes = parse_declarator_suffixes(DeclaratorMode::Named, declarator, true, member_of);
	special_member_clause_ = false;
	return suffixes ? declarator : nullptr;
}

Decl* Parser::parse_special_member(DeclContext context, Slice<DeclSpecifier> specifiers, Name* name,
	Declarator* declarator, uint32_t start, Tentative& tentative)
{
	SpecialMemberDecl* decl = make<SpecialMemberDecl>(DeclKind::SpecialMember, start);
	decl->definition = false;
	decl->specifiers = specifiers;
	decl->attributes = pending_attributes_;
	pending_attributes_ = nullptr;
	decl->name = name;
	decl->initializer = nullptr;
	decl->body = FunctionBody();
	if (declarator == nullptr)
	{
		Scope* member_of = nullptr;
		declarator = parse_special_member_declarator(name, member_of);
	}
	if (declarator == nullptr)
		return nullptr;
	if (!is_function_declarator(declarator))
	{
		fail();
		return nullptr;
	}
	decl->declarator = declarator;
	Scope* scope = function_scope_;
	if (at(TokenKind::OP_ASS))
	{
		decl->initializer = parse_initializer(false, true);
		if (decl->initializer == nullptr || !expect(TokenKind::OP_SEMICOLON))
			return nullptr;
		return decl;
	}
	if (accept(TokenKind::OP_SEMICOLON))
		return decl;
	if (!at_function_body_start(true))
	{
		fail();
		return nullptr;
	}
	decl->definition = true;
	// With a body ahead no other reading of the declaration remains, so the
	// checkpoint closes before the body: its scope stays the declarator.
	tentative.commit();
	if (context == DeclContext::Class)
	{
		if (!defer_function_body(decl->body, true, scope))
			return nullptr;
		return decl;
	}
	Scope* saved = scopes_.enter(scope);
	const bool parsed = parse_function_body(decl->body, true);
	scopes_.set_current(saved);
	return parsed ? decl : nullptr;
}

// --------------------------------------------------------- simple declarations

Decl* Parser::parse_simple_or_function(DeclContext context)
{
	const uint32_t start = location();
	const uint64_t first_token = tokens_.absolute_position();
	const bool is_template = pending_template_;
	SpecifierInfo info;
	ListFrame<DeclSpecifier> list(specs_);
	pending_attributes_ = leading_attributes_;
	leading_type_attributes(leading_attributes_, list);
	const bool type_only = context == DeclContext::Namespace || context == DeclContext::Class;
	if (!parse_decl_specifier_seq(list, info, false, type_only))
		return nullptr;
	const bool omitted_specifiers = list.size() == 0;
	if (omitted_specifiers && !(c_before_c99_ && context == DeclContext::Namespace))
	{
		fail();
		return nullptr;
	}
	if (c_before_c99_ && !info.has_type)
		add_default_c_int(list, info, start);
	Slice<DeclSpecifier> specifiers = list.take(arena_);
	pending_template_ = is_template && !info.defines_type;
	Decl* decl = finish_simple_declaration(context, specifiers, info, start, omitted_specifiers);
	if (decl != nullptr && context == DeclContext::Namespace)
		decl->pragma_visibility = tokens_.visibility_at(first_token);
	pending_template_ = false;
	return decl;
}

void Parser::declare_declarator(const Declarator* declarator, const SpecifierInfo& info)
{
	const Name* name = declarator_name(declarator);
	if (name == nullptr || name->qualified() || name->last().kind != NameComponentKind::Identifier ||
		name->last().has_arguments)
		return;
	NameBinding binding{ NameCategory::Value, false, nullptr };
	if (info.has_typedef)
	{
		binding.category = NameCategory::Type;
		if (declarator->pointers.empty() && declarator->suffixes.empty() && declarator->nested == nullptr)
		{
			binding.scope = info.type_scope;
			note_type_name(info, binding, false);
			if (info.type_scope != nullptr && info.type_scope->parameter_bases)
				binding.alternatives = typedef_record(
					info.type_name, info.type_name_info.scope, info.type_name_info.category, info.type_mentions);
		}
	}
	else if (pending_template_ ||
		(cxx20_ && OwnFunctionSuffix(declarator) != nullptr &&
			HasInventedFunctionParameters(OwnFunctionSuffix(declarator)->parameters)))
	{
		// A function template or a variable template: its template-id is a
		// value.
		binding.category = NameCategory::FunctionTemplate;
	}
	scopes_.declare(declaration_scope(), name->last().identifier, binding);
}

Decl* Parser::finish_simple_declaration(DeclContext context, Slice<DeclSpecifier> specifiers, const SpecifierInfo& info,
	uint32_t start, bool omitted_specifiers)
{
	if (omitted_specifiers && at(TokenKind::OP_SEMICOLON))
	{
		fail();
		return nullptr;
	}
	if (info.c_auto_type &&
		(info.has_typedef || (context != DeclContext::Namespace && context != DeclContext::Block) ||
			at(TokenKind::OP_SEMICOLON)))
		throw ParseError(start, "an inferred C type requires an initialized object declaration");
	if (accept(TokenKind::OP_SEMICOLON))
	{
		// A lone class or enumeration specifier declares just the type (the
		// course dump keeps a member enumeration's simple-declaration).
		if (specifiers.size == 1 && specifiers[0].kind == DeclSpecKind::Class &&
			specifiers[0].class_specifier->name == nullptr && info.type_scope != nullptr)
			// Anonymous record members participate in the enclosing scope's
			// type/value disambiguation, including deferred inline bodies.
			scopes_.add_new_edge(declaration_scope(), info.type_scope);
		if (!c_source_ && pending_attributes_ != nullptr && specifiers.size == 1 &&
			specifiers[0].kind == DeclSpecKind::Enum)
		{
			// No declarator: keep leading alignas on the enum for applicability
			// checking. With a declarator it instead appertains to its variable.
			Attribute** link = &pending_attributes_;
			while (*link != nullptr)
			{
				Attribute* attribute = *link;
				if (attribute->kind == AttributeKind::Alignas && !attribute->gnu)
				{
					*link = attribute->next;
					attribute->next = specifiers[0].enum_specifier->attributes;
					specifiers[0].enum_specifier->attributes = attribute;
				}
				else
					link = &attribute->next;
			}
		}
		const bool member_enum = context == DeclContext::Class && specifiers[0].kind == DeclSpecKind::Enum;
		// Keep attributes that require checking or apply to an anonymous member.
		bool keep_attributes = false;
		for (const Attribute* attribute = pending_attributes_; attribute != nullptr && !keep_attributes;
			attribute = attribute->next)
			keep_attributes = attribute->on_class ||
				(c_source_ && attribute->kind == AttributeKind::Alignas && !attribute->gnu);
		if (specifiers.size == 1 && specifiers[0].kind != DeclSpecKind::Keyword &&
			specifiers[0].kind != DeclSpecKind::Name && specifiers[0].kind != DeclSpecKind::Decltype && !member_enum &&
			!keep_attributes)
		{
			if (specifiers[0].kind == DeclSpecKind::Enum)
			{
				EnumDecl* decl = make<EnumDecl>(DeclKind::Enum, start);
				decl->enum_specifier = specifiers[0].enum_specifier;
				return decl;
			}
			ClassDecl* decl = make<ClassDecl>(DeclKind::Class, start);
			decl->specifier = specifiers[0];
			return decl;
		}
		SimpleDecl* decl = make<SimpleDecl>(DeclKind::Simple, start);
		decl->specifiers = specifiers;
		decl->declarators = Slice<InitDeclarator>{ nullptr, 0 };
		decl->attributes = pending_attributes_;
		pending_attributes_ = nullptr;
		return decl;
	}
	if (context != DeclContext::Class && at_structured_binding())
		return parse_structured_binding(specifiers, info, start);
	function_scope_ = nullptr;
	Attribute* attributes = pending_attributes_;
	pending_attributes_ = nullptr;
	InitDeclarator current = InitDeclarator();
	current.first_token = static_cast<uint32_t>(tokens_.unit_position());
	if (context == DeclContext::Class && at(TokenKind::OP_COLON))
	{
		ListFrame<InitDeclarator> declarators(init_declarators_);
		return parse_bit_field_rest(DeclarationList{ specifiers, info, attributes, start }, declarators, current);
	}
	const bool saved_friend = friend_declarator_;
	friend_declarator_ = info.has_friend;
	const auto mode = context == DeclContext::CParameter ? DeclaratorMode::Parameter : DeclaratorMode::Named;
	Declarator* declarator = parse_declarator(mode);
	friend_declarator_ = saved_friend;
	if (declarator == nullptr)
		return nullptr;
	if (info.c_auto_type)
		for (const Declarator* part = declarator; part != nullptr; part = part->nested)
			if (!part->pointers.empty() || !part->suffixes.empty())
				throw ParseError(declarator->location, "an inferred C type requires an identifier declarator");
	// In a block's tentative parenthesized declaration, `int(f()->member)`
	// is an expression: a trailing-return declarator requires leading auto.
	// Reject that reading so the existing statement checkpoint can select it.
	if (context == DeclContext::Block && declarator->nested != nullptr)
	{
		bool leading_auto = false;
		for (const DeclSpecifier& specifier : specifiers)
			leading_auto = leading_auto ||
				(specifier.kind == DeclSpecKind::Keyword && specifier.keyword == TokenKind::KW_AUTO);
		for (const Declarator* part = declarator; !leading_auto && part != nullptr; part = part->nested)
			for (const DeclaratorSuffix& suffix : part->suffixes)
				for (const FunctionQualifier& qualifier : suffix.qualifiers)
					if (qualifier.kind == FunctionQualifierKind::TrailingReturn)
					{
						fail();
						return nullptr;
					}
	}
	if (c_source_ && is_function_declarator(declarator) && !parse_c_parameter_declarations(declarator))
		return nullptr;
	if (is_function_declarator(declarator) && at_function_body_start(false))
	{
		if (c_source_ && context == DeclContext::Class)
		{
			fail();
			return nullptr;
		}
		FunctionDecl* function = make<FunctionDecl>(DeclKind::Function, start);
		function->specifiers = specifiers;
		function->attributes = attributes;
		function->declarator = declarator;
		function->body = FunctionBody();
		Scope* scope = function_scope_;
		declare_declarator(declarator, info);
		pending_template_ = false;
		if (context == DeclContext::Class)
		{
			if (!defer_function_body(function->body, false, scope))
				return nullptr;
			return function;
		}
		Scope* saved = scopes_.enter(scope);
		const bool parsed = parse_function_body(function->body, false);
		scopes_.set_current(saved);
		return parsed ? function : nullptr;
	}
	if (omitted_specifiers)
		require_gnu_c_extension(start, "a declaration without specifiers requires a function definition in ISO C90");
	current.declarator = declarator;
	ListFrame<InitDeclarator> declarators(init_declarators_);
	for (;;)
	{
		if (context == DeclContext::Class && at(TokenKind::OP_COLON))
			return parse_bit_field_rest(DeclarationList{ specifiers, info, attributes, start }, declarators, current);
		if (!info.c_auto_type || info.c_auto_storage)
			declare_declarator(current.declarator, info);
		if ((at(TokenKind::OP_ASS) || at(TokenKind::OP_LBRACE) || at(TokenKind::OP_LPAREN)) &&
			!parse_declarator_initializer(current, context))
			return nullptr;
		current.end_token = static_cast<uint32_t>(tokens_.unit_position());
		if (info.c_auto_type)
		{
			if (current.initializer == nullptr || current.initializer->kind != InitializerKind::Assign ||
				current.initializer->expression->kind == ExprKind::BracedInit)
				throw ParseError(current.declarator->location, "an inferred C type requires an expression initializer");
			if (at(TokenKind::OP_COMMA))
				throw ParseError(location(), "an inferred C type requires a single declarator");
			if (!info.c_auto_storage)
				declare_declarator(current.declarator, info);
		}
		declarators.push(current);
		if (!accept(TokenKind::OP_COMMA))
			break;
		current = InitDeclarator();
		current.first_token = static_cast<uint32_t>(tokens_.unit_position());
		if (context == DeclContext::Class && at(TokenKind::OP_COLON))
			return parse_bit_field_rest(DeclarationList{ specifiers, info, attributes, start }, declarators, current);
		friend_declarator_ = info.has_friend;
		current.declarator = parse_declarator(mode);
		friend_declarator_ = saved_friend;
		if (current.declarator == nullptr)
			return nullptr;
	}
	if (!expect(TokenKind::OP_SEMICOLON))
		return nullptr;
	SimpleDecl* decl = make<SimpleDecl>(DeclKind::Simple, start);
	decl->specifiers = specifiers;
	decl->attributes = attributes;
	decl->declarators = declarators.take(arena_);
	return decl;
}

bool Parser::parse_declarator_initializer(InitDeclarator& init, DeclContext context)
{
	if (c_source_ && context == DeclContext::Class)
	{
		fail();
		return false;
	}
	const bool saved_template = pending_template_;
	pending_template_ = false;
	// A static data member's initializer uses its class scope (9.4.2p2).
	// A namespace member's uses its namespace (3.4.3p3).
	Scope* outer = declarator_member_of_ != nullptr ? scopes_.enter(member_lookup_scope(declarator_member_of_))
													: nullptr;
	init.initializer = parse_initializer(true, is_function_declarator(init.declarator));
	if (outer != nullptr)
		scopes_.set_current(outer);
	pending_template_ = saved_template;
	return init.initializer != nullptr;
}

Decl* Parser::parse_bit_field_rest(
	const DeclarationList& list, ListFrame<InitDeclarator>& declarators, InitDeclarator current)
{
	ListFrame<BitFieldWidth> widths(bit_fields_);
	const bool saved_friend = friend_declarator_;
	for (;;)
	{
		if (accept(TokenKind::OP_COLON))
		{
			Expr* width = parse_bit_field_width(current);
			if (width == nullptr)
				return nullptr;
			widths.push(BitFieldWidth{ declarators.size(), width });
		}
		else
		{
			declare_declarator(current.declarator, list.info);
			if ((at(TokenKind::OP_ASS) || at(TokenKind::OP_LBRACE) || at(TokenKind::OP_LPAREN)) &&
				!parse_declarator_initializer(current, DeclContext::Class))
				return nullptr;
		}
		current.end_token = static_cast<uint32_t>(tokens_.unit_position());
		declarators.push(current);
		if (!accept(TokenKind::OP_COMMA))
			break;
		current = InitDeclarator();
		current.first_token = static_cast<uint32_t>(tokens_.unit_position());
		if (!at(TokenKind::OP_COLON))
		{
			friend_declarator_ = list.info.has_friend;
			current.declarator = parse_declarator(DeclaratorMode::Named);
			friend_declarator_ = saved_friend;
			if (current.declarator == nullptr)
				return nullptr;
		}
	}
	if (!expect(TokenKind::OP_SEMICOLON))
		return nullptr;
	BitFieldDecl* decl = make<BitFieldDecl>(DeclKind::BitField, list.location);
	decl->specifiers = list.specifiers;
	decl->attributes = list.attributes;
	decl->declarators = declarators.take(arena_);
	decl->widths = widths.take(arena_);
	return decl;
}

Expr* Parser::parse_bit_field_width(InitDeclarator& member)
{
	Declarator* declarator = member.declarator;
	if (declarator != nullptr)
	{
		for (const Declarator* part = declarator; part != nullptr; part = part->nested)
			for (const Attribute* attribute = part->attributes; attribute != nullptr; attribute = attribute->next)
				if (!attribute->standard &&
					(attribute->kind == AttributeKind::Packed ||
						(attribute->kind == AttributeKind::Alignas && attribute->gnu)))
					throw ParseError(attribute->location, "a GNU bit-field attribute before the width");
		const Name* name = declarator_name(declarator);
		if (name != nullptr && !name->qualified() && name->last().kind == NameComponentKind::Identifier)
			scopes_.declare(
				scopes_.current(), name->last().identifier, NameBinding{ NameCategory::Value, false, nullptr });
	}
	// [class.bit]: the longest conditional-expression forms the width.
	Expr* width = parse_conditional_expression();
	if (width == nullptr)
		return nullptr;
	if (tok().is_identifier() && gnu_names_.kind(tok().identifier) == GnuNames::kAttribute)
	{
		Attribute* unnamed_attributes = nullptr;
		Attribute*& attributes = declarator != nullptr ? declarator->attributes : unnamed_attributes;
		if (!collect_attributes(attributes))
			return nullptr;
		if (declarator == nullptr && attributes != nullptr)
		{
			member.declarator = make<Declarator>();
			*member.declarator = Declarator();
			member.declarator->abstract = true;
			member.declarator->location = attributes->location;
			member.declarator->attributes = attributes;
		}
	}
	if (!c_source_ && declarator != nullptr && (at(TokenKind::OP_ASS) || at(TokenKind::OP_LBRACE)))
	{
		if (!cxx20_)
			require_cxx_extension(location(), 20, "a bit-field default member initializer requires C++20");
		member.initializer = parse_initializer(false);
		if (member.initializer == nullptr)
			return nullptr;
	}
	return width;
}

Initializer* Parser::parse_initializer(bool allow_parenthesized, bool function_declaration)
{
	Initializer* initializer = make<Initializer>();
	*initializer = Initializer();
	initializer->explicit_c_extension = in_c_extension_;
	initializer->location = location();
	const bool saved_angle = angle_;
	angle_ = false;
	Initializer* result = initializer;
	if (accept(TokenKind::OP_ASS))
	{
		if (function_declaration && !c_source_ && at(TokenKind::KW_DELETE) && at(TokenKind::OP_LPAREN, 1))
		{
			const uint32_t start = location();
			if (!cxx26_)
				throw ParseError(start, "a deleted function reason requires C++26");
			next(); next();
			const ParseToken token = tok();
			// P2573: unevaluated ordinary string, not a user-defined,
			// encoded or numeric-escape expression. The token stream
			// has already concatenated adjacent string literals.
			if (token.kind != ParseTokenKind::Literal || (token.flags & kStringLiteral) == 0 ||
				(token.flags & (kPrefixedStringLiteral | kNumericStringEscape)) != 0)
				throw ParseError(start, "deleted function reason requires an unevaluated ordinary string");
			initializer->kind = InitializerKind::Delete;
			initializer->expression = parse_primary_expression();
			if (initializer->expression == nullptr || !expect(TokenKind::OP_RPAREN))
				result = nullptr;
			else if (!at(TokenKind::OP_SEMICOLON))
				throw ParseError(location(), "a deleted function reason must end its declaration");
		}
		else if ((at(TokenKind::KW_DEFAULT) || at(TokenKind::KW_DELETE)) &&
			(at(TokenKind::OP_SEMICOLON, 1) || at(TokenKind::OP_COMMA, 1)))
		{
			initializer->kind = at(TokenKind::KW_DEFAULT) ? InitializerKind::Default : InitializerKind::Delete;
			next();
		}
		else
		{
			initializer->kind = InitializerKind::Assign;
			initializer->expression = parse_initializer_clause();
			if (initializer->expression == nullptr)
				result = nullptr;
		}
	}
	else if (at(TokenKind::OP_LBRACE))
	{
		initializer->kind = InitializerKind::Braced;
		initializer->expression = parse_braced_init_list();
		if (initializer->expression == nullptr)
			result = nullptr;
	}
	else if (allow_parenthesized && !c_source_ && accept(TokenKind::OP_LPAREN))
	{
		initializer->kind = InitializerKind::Parenthesized;
		ListFrame<Expr*> arguments(exprs_);
		if (parse_expression_list(arguments, TokenKind::OP_RPAREN))
			initializer->arguments = arguments.take(arena_);
		else
			result = nullptr;
	}
	else
	{
		fail();
		result = nullptr;
	}
	angle_ = saved_angle;
	return result;
}

} // namespace syntax
