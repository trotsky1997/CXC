#include "syntax/parser.h"
#include "support/mark_once.h"

#include <cstring>

#include "lex/identifier_table.h"
#include "syntax/generic_parameters.h"

namespace syntax {

namespace {

bool IsNullability(const char* spelling)
{
	return std::strcmp(spelling, "_Nonnull") == 0 || std::strcmp(spelling, "_Nullable") == 0 ||
		std::strcmp(spelling, "_Null_unspecified") == 0 || std::strcmp(spelling, "_Nullable_result") == 0;
}

} // namespace

bool Parser::declarator_is_empty(const Declarator* declarator)
{
	return declarator->pointers.empty() && declarator->pack == PackPosition::None && declarator->name == nullptr &&
		declarator->nested == nullptr && declarator->suffixes.empty();
}

const Name* Parser::declarator_name(const Declarator* declarator)
{
	for (const Declarator* d = declarator; d != nullptr; d = d->nested)
	{
		if (d->name != nullptr)
			return d->name;
	}
	return nullptr;
}

namespace {

// The first derivation applied to a declarator's name (8.3p1): 1 for a
// function suffix, 0 for another derivation, -1 when this level adds none.
int FirstDerivation(const Declarator* declarator)
{
	if (declarator->nested != nullptr)
	{
		const int nested = FirstDerivation(declarator->nested);
		if (nested != -1)
			return nested;
	}
	if (!declarator->suffixes.empty())
		return declarator->suffixes[0].kind == DeclaratorSuffixKind::Function ? 1 : 0;
	if (!declarator->pointers.empty())
		return 0;
	return -1;
}

// A declarator whose name is written directly or only in parentheses.
bool NamesDirectly(const Declarator* declarator)
{
	if (declarator->name != nullptr)
		return true;
	const Declarator* nested = declarator->nested;
	return nested != nullptr && nested->pointers.empty() && nested->suffixes.empty() && NamesDirectly(nested);
}

} // namespace

bool Parser::is_function_declarator(const Declarator* declarator)
{
	return declarator_name(declarator) != nullptr && FirstDerivation(declarator) == 1;
}

bool Parser::member_pointer_ahead(uint32_t ahead)
{
	// nested-name-specifier `*`: `::`? (identifier template-args? `::`)+ `*`.
	uint32_t i = ahead;
	if (at(TokenKind::OP_COLON2, i))
		++i;
	bool any = false;
	for (;;)
	{
		if (at(TokenKind::KW_TEMPLATE, i))
			++i;
		if (!at_identifier(i))
			return false;
		++i;
		if (at(TokenKind::OP_LT, i))
		{
			// Bracketed expressions isolate relational and shift operators
			// from the surrounding template argument list's angle brackets.
			int depth = 0;
			closers_.clear();
			for (;; ++i)
			{
				const ParseToken token = tok(i);
				if (token.is_end() || token.is(TokenKind::OP_SEMICOLON))
					return false;
				if (token.is(TokenKind::OP_LPAREN))
					closers_.push_back(TokenKind::OP_RPAREN);
				else if (token.is(TokenKind::OP_LSQUARE))
					closers_.push_back(TokenKind::OP_RSQUARE);
				else if (token.is(TokenKind::OP_LBRACE))
					closers_.push_back(TokenKind::OP_RBRACE);
				else if (token.is(TokenKind::OP_RPAREN) || token.is(TokenKind::OP_RSQUARE) ||
					token.is(TokenKind::OP_RBRACE))
				{
					if (closers_.empty() || !token.is(closers_.back()))
						return false;
					closers_.pop_back();
				}
				else if (closers_.empty())
				{
					if (token.is(TokenKind::OP_LT))
						++depth;
					else if (token.is(TokenKind::OP_GT))
						--depth;
					if (depth == 0)
					{
						++i;
						break;
					}
				}
			}
		}
		if (!at(TokenKind::OP_COLON2, i))
			return false;
		++i;
		any = true;
		if (at(TokenKind::OP_STAR, i))
			return any;
	}
}

bool Parser::ptr_operator_ahead(uint32_t ahead)
{
	if (at(TokenKind::OP_STAR, ahead) || at(TokenKind::OP_AMP, ahead) || at(TokenKind::OP_LAND, ahead) ||
		(hosted_ && at(TokenKind::OP_XOR, ahead)))
		return true;
	if (at_identifier(ahead) || at(TokenKind::OP_COLON2, ahead))
		return member_pointer_ahead(ahead);
	return false;
}

bool Parser::parse_ptr_operator(ListFrame<PtrOperator>& pointers, Attribute** declaration_attributes)
{
	if (c_source_ && (at(TokenKind::OP_AMP) || at(TokenKind::OP_LAND) || member_pointer_ahead(0)))
		return fail();
	PtrOperator pointer = PtrOperator();
	// `^` is Clang's block pointer (hosted compilations).
	if (at(TokenKind::OP_STAR) || at(TokenKind::OP_AMP) || at(TokenKind::OP_LAND) || at(TokenKind::OP_XOR))
	{
		pointer.kind = tok().simple;
		pointer.alternative = IsAlternativeSpelling(tok().spelling.text, tok().spelling.length);
		next();
	}
	else
	{
		NameInfo info;
		pointer.kind = TokenKind::OP_COLON2;
		pointer.class_name = parse_name(NameMode::Type, info);
		if (pointer.class_name == nullptr || !expect(TokenKind::OP_COLON2) || !expect(TokenKind::OP_STAR))
			return false;
	}
	// GNU declaration attributes can follow a C pointer's star.
	const auto parse_attributes = [&]() {
		if (declaration_attributes == nullptr)
			return skip_attributes();
		Attribute* attributes = nullptr;
		if (!collect_attributes(attributes))
			return false;
		while (attributes != nullptr)
		{
			Attribute* current = attributes;
			attributes = current->next;
			if (current->kind == AttributeKind::AlwaysInline || current->kind == AttributeKind::NoInline ||
				current->kind == AttributeKind::GnuInline || current->kind == AttributeKind::Weak ||
				current->kind == AttributeKind::Section)
			{
				current->next = *declaration_attributes;
				*declaration_attributes = current;
			}
		}
		return true;
	};
	if (pointer.kind == TokenKind::OP_STAR || pointer.kind == TokenKind::OP_COLON2 || pointer.kind == TokenKind::OP_XOR)
	{
		ListFrame<TokenKind> cv(cvs_);
		uint8_t legacy_cv = 0;
		for (;;)
		{
			if (!parse_attributes())
				return false;
			if (c_source_ && tok().is_identifier() &&
				gnu_names_.kind(tok().identifier) == static_cast<uint8_t>(GnuTrait::AddAtomic) + 1)
			{
				require_c_extension(tok(), CEdition::C11, "the _Atomic qualifier is a C11 extension");
				pointer.atomic = true;
				next();
				continue;
			}
			// Clang's nullability qualifiers (_Nonnull, _Nullable,
			// _Null_unspecified, _Nullable_result) promise nothing here.
			if (at_identifier() && tok().identifier->length >= 8 && tok().identifier->spelling[0] == '_' &&
				tok().identifier->spelling[1] == 'N' && IsNullability(tok().identifier->spelling))
			{
				next();
				continue;
			}
			const ParseToken token = tok();
			if (token.kind != ParseTokenKind::Simple ||
				(token.simple != TokenKind::KW_CONST && token.simple != TokenKind::KW_VOLATILE &&
					token.simple != TokenKind::KW_RESTRICT))
				break;
			if (c_before_c99_)
			{
				const uint8_t bit = token.simple == TokenKind::KW_CONST ? 1
					: token.simple == TokenKind::KW_VOLATILE            ? 2
																		: 4;
				if ((legacy_cv & bit) != 0)
					require_c_extension(token, CEdition::C99, "a repeated pointer qualifier requires C99");
				legacy_cv |= bit;
			}
			cv.push(token.simple);
			next();
		}
		pointer.cv = cv.take(arena_);
	}
	else if (!parse_attributes())
	{
		return false;
	}
	pointers.push(pointer);
	return true;
}

bool Parser::nested_declarator_ahead(DeclaratorMode mode, uint32_t ahead)
{
	// At `(` where a declarator-id could be: a nested declarator, or (when
	// the declarator may be abstract) a parameter clause.
	if (mode == DeclaratorMode::Named)
		return true;
	// A parameter clause cannot start with `(`, `[` or a ptr-operator.
	if (at(TokenKind::OP_STAR, ahead) || at(TokenKind::OP_AMP, ahead) || at(TokenKind::OP_LAND, ahead) ||
		member_pointer_ahead(ahead) || (hosted_ && at(TokenKind::OP_XOR, ahead)) ||
		(at(TokenKind::OP_LSQUARE, ahead) && !at(TokenKind::OP_LSQUARE, ahead + 1)) || at(TokenKind::OP_LPAREN, ahead))
		return true;
	if (mode == DeclaratorMode::Abstract)
		return false;
	// A parameter's declarator-id is unqualified (8.3p1): a parenthesized
	// qualified name (not a member pointer's class, above) is a type name
	// starting a parameter clause (8.2p7: `void f(int (n::B));` takes a
	// pointer to function).
	if (mode == DeclaratorMode::Parameter && at_identifier(ahead) && at(TokenKind::OP_COLON2, ahead + 1))
		return false;
	if (at_identifier(ahead))
	{
		// A parenthesized name that is not a type is a declarator-id (8.2p7
		// makes a type name start a parameter clause instead).
		const NameBinding binding = scopes_.lookup(tok(ahead).identifier, false);
		if (binding.category == NameCategory::None)
		{
			// Hosted source has declared its type names. An unclassified
			// parameter identifier is a name being introduced, even when
			// its spelling resembles the lexical type-name fallback.
			if (hosted_ && mode == DeclaratorMode::Parameter)
				return true;
			return !names_type_hint(tok(ahead).identifier);
		}
		return binding.category != NameCategory::Type && binding.category != NameCategory::TypeTemplate;
	}
	return false;
}

Declarator* Parser::parse_declarator(DeclaratorMode mode, bool type_only, const ParameterDeclaration* parameter)
{
	Declarator* declarator = make<Declarator>();
	*declarator = Declarator();
	declarator->abstract = mode != DeclaratorMode::Named && mode != DeclaratorMode::Parameter;
	declarator->location = location();
	if (!parse_declarator_into(mode, declarator, type_only, parameter))
		return nullptr;
	return declarator;
}

bool Parser::parse_declarator_into(
	DeclaratorMode mode, Declarator* declarator, bool type_only, const ParameterDeclaration* parameter)
{
	NestingGuard nesting(*this);
	if (c_source_ && mode == DeclaratorMode::Named && tok().is_identifier() &&
		gnu_names_.kind(tok().identifier) == GnuNames::kAttribute && !collect_attributes(declarator->attributes))
		return false;
	{
		ListFrame<PtrOperator> pointers(pointers_);
		while (ptr_operator_ahead(0))
		{
			if (!parse_ptr_operator(
					pointers, c_source_ && mode == DeclaratorMode::Named ? &declarator->attributes : nullptr))
				return false;
		}
		declarator->pointers = pointers.take(arena_);
	}
	if (mode == DeclaratorMode::Conversion)
		return true;
	if (mode == DeclaratorMode::New)
		return parse_declarator_suffixes(mode, declarator, false, nullptr, type_only);
	// At the end of a parameter-declaration-clause, `...` expands this
	// parameter if its type names an unexpanded template parameter pack,
	// including a pack invented by a placeholder (N4861 [dcl.fct]).
	if (at(TokenKind::OP_DOTS) &&
		(mode != DeclaratorMode::Parameter || !at(TokenKind::OP_RPAREN, 1) || pack_mentions_ > parameter_mentions_ ||
			(cxx14_ && parameter != nullptr && HasInventedFunctionParameter(*parameter))))
	{
		declarator->pack = PackPosition::BeforeName;
		next();
	}
	Scope* member_of = nullptr;
	if (at(TokenKind::OP_LPAREN))
	{
		const CParameterPrefix* consumed = nullptr;
		CParameterPrefix prefix;
		if (c_source_)
		{
			const ParseToken first = tok(1);
			if (first.is_identifier() && gnu_names_.kind(first.identifier) == GnuNames::kAttribute)
			{
				// The first parameter and a nested declarator can start with
				// the same GNU attributes. Parse the prefix before choosing.
				prefix = { location(), first.location, nullptr };
				next();
				if (!collect_attributes(prefix.attributes))
					return false;
				consumed = &prefix;
			}
		}
		if (nested_declarator_ahead(mode, consumed != nullptr ? 0 : 1))
		{
			if (consumed == nullptr)
				next();
			Declarator* nested = make<Declarator>();
			*nested = Declarator();
			nested->abstract = declarator->abstract;
			nested->location = location();
			bool has_type_prefix = false;
			if (consumed != nullptr)
			{
				nested->attributes = consumed->attributes;
				for (Attribute* attribute = nested->attributes; attribute != nullptr; attribute = attribute->next)
				{
					const AttributeKind kind = attribute->kind;
					if (kind == AttributeKind::VectorSize || kind == AttributeKind::ExtVectorType ||
						kind == AttributeKind::Mode)
					{
						attribute->c_declarator_prefix = true;
						has_type_prefix = true;
					}
				}
			}
			if (!parse_declarator_into(mode, nested, type_only, parameter) || !expect(TokenKind::OP_RPAREN))
				return false;
			declarator->nested = nested;
			declarator->c_prototype_star = nested->c_prototype_star;
			declarator->c_nested_type_attributes = has_type_prefix || nested->c_nested_type_attributes;
			// The suffixes after `)` follow the nested declarator-id too.
			member_of = declarator_member_of_;
		}
		else if (consumed != nullptr)
		{
			declarator->abstract = true;
			const bool parsed = parse_declarator_suffixes(mode, declarator, false, nullptr, type_only, consumed);
			declarator_member_of_ = nullptr;
			return parsed;
		}
		else if (mode == DeclaratorMode::Parameter && (at(TokenKind::OP_RPAREN, 1) || at(TokenKind::OP_DOTS, 1)))
		{
			// `()` and `(...)` make the parameter's declarator abstract.
			declarator->abstract = true;
		}
	}
	else if (mode != DeclaratorMode::Abstract &&
		(at_identifier() || at(TokenKind::OP_COLON2) || at(TokenKind::KW_OPERATOR) || at(TokenKind::OP_COMPL)))
	{
		NameInfo info;
		declarator->name = parse_name(NameMode::Declarator, info);
		if (declarator->name == nullptr)
			return false;
		if (declarator->name->qualified() && info.prefix == PrefixState::Known &&
			!(friend_declarator_ && mode == DeclaratorMode::Named && info.prefix_scope->kind == ScopeKind::Namespace))
			member_of = info.prefix_scope;
		if (!collect_attributes(declarator->attributes))
			return false;
		// A pack's `...` precedes the declarator-id (8p4); one after it is
		// the clause's ellipsis (8.3.5p4: `, ...` and `...` are synonymous).
	}
	else if (mode == DeclaratorMode::Named)
	{
		return fail();
	}
	const bool parsed = parse_declarator_suffixes(mode, declarator, NamesDirectly(declarator), member_of, type_only);
	declarator_member_of_ = member_of;
	return parsed;
}

Scope* Parser::member_lookup_scope(Scope* member_of)
{
	Scope* outer = scopes_.current();
	Scope* scope = scopes_.push(ScopeKind::Block, nullptr);
	scope->member_of = member_of;
	scope->uncertain_bases = scope->uncertain_bases || (member_of != nullptr && member_of->uncertain_bases);
	scopes_.set_current(outer);
	return scope;
}

bool Parser::parse_declarator_suffixes(DeclaratorMode mode, Declarator* declarator, bool named, Scope* member_of,
	bool type_only, const CParameterPrefix* c_prefix)
{
	ListFrame<DeclaratorSuffix> suffixes(suffixes_);
	// Array bounds after a qualified declarator-id see its class's or
	// namespace's names (3.4.3p3).
	Scope* bound_scope = nullptr;
	for (;;)
	{
		if (c_prefix == nullptr && at(TokenKind::OP_LSQUARE) && !at(TokenKind::OP_LSQUARE, 1))
		{
			DeclaratorSuffix suffix = DeclaratorSuffix();
			suffix.kind = DeclaratorSuffixKind::Array;
			if (c_before_c99_)
				suffix.quiet_c_extensions = quiet_c_extensions(tok());
			next();
			if (c_source_ && mode == DeclaratorMode::Parameter && suffixes.size() == 0)
			{
				const ParseToken modifier = tok();
				suffix.array_static = accept(TokenKind::KW_STATIC);
				for (;;)
				{
					if (at(TokenKind::KW_CONST))
						suffix.array_cv |= DeclaratorSuffix::kArrayConst;
					else if (at(TokenKind::KW_VOLATILE))
						suffix.array_cv |= DeclaratorSuffix::kArrayVolatile;
					else if (at(TokenKind::KW_RESTRICT))
						suffix.array_cv |= DeclaratorSuffix::kArrayRestrict;
					else if (tok().is_identifier() &&
						gnu_names_.kind(tok().identifier) == static_cast<uint8_t>(GnuTrait::AddAtomic) + 1)
					{
						require_c_extension(tok(), CEdition::C11, "the _Atomic qualifier is a C11 extension");
						suffix.array_cv |= DeclaratorSuffix::kArrayAtomic;
					}
					else
						break;
					next();
				}
				if (!suffix.array_static)
					suffix.array_static = accept(TokenKind::KW_STATIC);
				if (c_before_c99_ && (suffix.array_static || suffix.array_cv != 0))
					require_c_extension(modifier, CEdition::C99, "array parameter declarator modifiers require C99");
			}
			if (suffix.array_static && at(TokenKind::OP_RSQUARE))
				return fail();
			if (c_source_ && at(TokenKind::OP_STAR) && at(TokenKind::OP_RSQUARE, 1))
			{
				if (c_before_c99_)
					require_c_extension(tok(), CEdition::C99, "[*] in an array declarator requires C99");
				if ((mode != DeclaratorMode::Parameter && mode != DeclaratorMode::Abstract) || suffix.array_static)
					throw ParseError(
						location(), "[*] requires a C prototype declarator without a static minimum bound");
				suffix.array_star = true;
				declarator->c_prototype_star = true;
				next();
			}
			else if (!at(TokenKind::OP_RSQUARE))
			{
				const bool saved_angle = angle_;
				angle_ = false;
				Scope* outer = nullptr;
				if (member_of != nullptr)
				{
					if (bound_scope == nullptr)
						bound_scope = member_lookup_scope(member_of);
					outer = scopes_.enter(bound_scope);
				}
				suffix.bound = c_source_ ? parse_assignment_expression() : parse_expression();
				if (outer != nullptr)
					scopes_.set_current(outer);
				angle_ = saved_angle;
				if (suffix.bound == nullptr)
					return false;
			}
			// Attributes after `]` appertain to the array type (8.3.4p1);
			// GCC applies GNU ones to the declared entity.
			Attribute** added = &declarator->attributes;
			while (*added != nullptr)
				added = &(*added)->next;
			if (!expect(TokenKind::OP_RSQUARE) || !collect_attributes(declarator->attributes))
				return false;
			for (Attribute* attribute = *added; attribute != nullptr; attribute = attribute->next)
				attribute->on_type = true;
			suffixes.push(suffix);
			continue;
		}
		if (c_prefix == nullptr &&
			(!at(TokenKind::OP_LPAREN) || mode == DeclaratorMode::New || mode == DeclaratorMode::Conversion))
			break;
		DeclaratorSuffix suffix = DeclaratorSuffix();
		suffix.kind = DeclaratorSuffixKind::Function;
		{
			// A parenthesized list after a declarator is a parameter clause if
			// it can be one (8.2p1); otherwise it is left for an initializer.
			// Only a named declarator's clause competes with an initializer;
			// an operator or special member name decides for the clause.
			const bool class_member = mode == DeclaratorMode::Named && declaration_scope()->kind == ScopeKind::Class;
			// A function type in a template argument still competes with
			// a functional cast. Its first parameter must establish that
			// reading rather than assuming an unknown dependent name is a type.
			const bool definite = (mode != DeclaratorMode::Named && !angle_) || special_member_clause_ ||
				class_member ||
				(declarator->name != nullptr && declarator->name->last().kind != NameComponentKind::Identifier);
			// A parameter clause can be unambiguous once chosen even when
			// it is still competing with a functional cast. Only contexts
			// specified in [temp.res] imply typename for dependent names.
			const bool parameter_type_only = type_only || class_member ||
				(declarator->name != nullptr && declarator->name->qualified());
			Tentative tentative(*this);
			suffix.parameters = parse_parameter_clause(
				suffixes.size() == 0 ? member_of : nullptr, definite, parameter_type_only, c_prefix);
			if (suffix.parameters == nullptr && (abandoning_lists_ || c_prefix != nullptr))
				return false;
			if (suffix.parameters == nullptr)
				break;
			c_prefix = nullptr;
			tentative.commit();
		}
		if (named && suffixes.size() == 0)
			function_scope_ = parameter_scope_;
		ListFrame<FunctionQualifier> qualifiers(qualifiers_);
		// 3.3.3: parameter names remain in scope in exception specifications
		// and trailing returns. Qualified declarations also retain the
		// parameter scope's member lookup context (3.4.3p3).
		Scope* outer = scopes_.enter(parameter_scope_);
		const bool qualified = parse_function_qualifiers(
			qualifiers, mode == DeclaratorMode::Named ? &declarator->attributes : nullptr);
		if (outer != nullptr)
			scopes_.set_current(outer);
		if (!qualified)
			return false;
		suffix.qualifiers = qualifiers.take(arena_);
		suffixes.push(suffix);
	}
	declarator->suffixes = suffixes.take(arena_);
	// A GNU asm label names the declared entity's symbol (an attribute of
	// its own kind: declarators carry no field for it); GNU attributes may
	// follow it.
	if (mode == DeclaratorMode::Named && at(TokenKind::KW_ASM))
	{
		const uint32_t start = location();
		next();
		if (!expect(TokenKind::OP_LPAREN))
			return false;
		if (!tok().is_literal() || (tok().flags & kStringLiteral) == 0)
			return fail();
		Attribute* label = make<Attribute>();
		*label = Attribute();
		label->kind = AttributeKind::AsmLabel;
		label->location = start;
		label->expression = parse_primary_expression();
		Attribute** tail = &declarator->attributes;
		while (*tail != nullptr)
			tail = &(*tail)->next;
		*tail = label;
		if (!expect(TokenKind::OP_RPAREN) || !collect_attributes(declarator->attributes))
			return false;
	}
	return true;
}

ParameterClause* Parser::parse_parameter_clause(
	Scope* member_of, bool definite, bool type_only, const CParameterPrefix* c_prefix)
{
	NestingGuard nesting(*this);
	ParameterClause* clause = make<ParameterClause>();
	*clause = ParameterClause();
	clause->location = c_prefix != nullptr ? c_prefix->opening : location();
	if (c_prefix == nullptr && !expect(TokenKind::OP_LPAREN))
		return nullptr;
	Scope* outer = scopes_.current();
	Scope* scope = scopes_.push(ScopeKind::Function, nullptr);
	scope->member_of = member_of;
	scope->uncertain_bases = scope->uncertain_bases || (member_of != nullptr && member_of->uncertain_bases);
	const bool saved_angle = angle_;
	const bool saved_template = pending_template_;
	angle_ = false;
	pending_template_ = false;
	ListFrame<ParameterDeclaration*> parameters(params_);
	if (c_source_ && c_prefix == nullptr && at_identifier() &&
		(at(TokenKind::OP_COMMA, 1) || at(TokenKind::OP_RPAREN, 1)))
	{
		const NameBinding first_name = scopes_.lookup(tok().identifier, false);
		clause->c_identifier_list = first_name.category != NameCategory::Type &&
			first_name.category != NameCategory::TypeTemplate;
	}
	bool parsed = true;
	while (!at(TokenKind::OP_RPAREN))
	{
		if (at(TokenKind::OP_DOTS))
		{
			if (c_source_ && parameters.size() == 0)
				require_c_extension(tok(), CEdition::C23, "a parameter list with only an ellipsis requires C23");
			next();
			clause->ellipsis = true;
			break;
		}
		// After one parameter-declaration the list is a parameter clause, so
		// an undeclared name in a later one is a type.
		ParameterDeclaration* parameter = clause->c_identifier_list
			? parse_c_identifier_parameter()
			: parse_parameter_declaration(definite, type_only, c_prefix);
		c_prefix = nullptr;
		if (parameter == nullptr)
		{
			parsed = false;
			break;
		}
		if (parameter->explicit_object && (parameters.size() != 0 ||
			parameter->default_argument != nullptr ||
			(parameter->declarator != nullptr && parameter->declarator->pack != PackPosition::None)))
		{
			parsed = false;
			break;
		}
		definite = true;
		if (parameter->default_argument != nullptr)
			clause->has_defaults = true;
		if (c_source_ && parameter->declarator != nullptr && parameter->declarator->c_prototype_star)
			clause->c_prototype_star = true;
		parameters.push(parameter);
		if (accept(TokenKind::OP_COMMA))
			continue;
		if (accept(TokenKind::OP_DOTS))
		{
			clause->ellipsis = true;
			clause->ellipsis_without_comma = true;
		}
		break;
	}
	angle_ = saved_angle;
	pending_template_ = saved_template;
	scopes_.set_current(outer);
	if (!parsed || !expect(TokenKind::OP_RPAREN))
		return nullptr;
	clause->parameters = parameters.take(arena_);
	parameter_scope_ = scope;
	return clause;
}

ParameterDeclaration* Parser::parse_parameter_declaration(
	bool definite, bool type_only, const CParameterPrefix* c_prefix)
{
	ParameterDeclaration* parameter = make<ParameterDeclaration>();
	*parameter = ParameterDeclaration();
	parameter->location = c_prefix != nullptr ? c_prefix->first_parameter : location();
	// Its leading attributes are dropped but for a vector's.
	Attribute* leading = c_prefix != nullptr ? c_prefix->attributes : nullptr;
	if (c_prefix == nullptr && !collect_attributes(leading))
		return nullptr;
	if (!c_source_ && accept(TokenKind::KW_THIS))
	{
		if (!cxx23_)
			require_cxx_extension(parameter->location, 23, "explicit object parameters are a C++23 extension");
		parameter->explicit_object = true;
	}
	const uint32_t enclosing_mentions = parameter_mentions_;
	parameter_mentions_ = pack_mentions_;
	{
		ListFrame<DeclSpecifier> specifiers(specs_);
		SpecifierInfo info;
		leading_type_attributes(leading, specifiers);
		if (!parse_decl_specifier_seq(specifiers, info, definite, type_only, CAlignment::Forbidden))
			return nullptr;
		if (specifiers.size() == 0)
		{
			fail();
			return nullptr;
		}
		if (c_before_c99_ && !info.has_type)
			add_default_c_int(specifiers, info, parameter->location);
		parameter->specifiers = specifiers.take(arena_);
	}
	Declarator* declarator = nullptr;
	{
		Tentative tentative(*this);
		declarator = parse_declarator(DeclaratorMode::Parameter, type_only, parameter);
		if (declarator != nullptr)
			tentative.commit();
	}
	if (declarator == nullptr)
	{
		if (abandoning_lists_)
			return nullptr;
		declarator = parse_declarator(DeclaratorMode::Abstract, type_only);
		if (declarator == nullptr)
			return nullptr;
	}
	if (!declarator_is_empty(declarator))
		parameter->declarator = declarator;
	if (declarator->pack != PackPosition::None)
		pack_mentions_ = parameter_mentions_;
	parameter_mentions_ = enclosing_mentions;
	if (!skip_attributes())
		return nullptr;
	if (accept(TokenKind::OP_ASS))
	{
		if (c_source_)
		{
			fail();
			return nullptr;
		}
		Initializer* initializer = make<Initializer>();
		*initializer = Initializer();
		initializer->kind = InitializerKind::Assign;
		initializer->location = location();
		initializer->expression = parse_initializer_clause();
		if (initializer->expression == nullptr)
			return nullptr;
		parameter->default_argument = initializer;
	}
	const Name* name = declarator_name(parameter->declarator);
	if (name != nullptr && !name->qualified() && name->last().kind == NameComponentKind::Identifier)
		scopes_.declare(scopes_.current(), name->last().identifier, NameBinding{ NameCategory::Value, false, nullptr });
	return parameter;
}

bool Parser::parse_throw_types(Slice<TypeId*>& out)
{
	// ( type-id-list? ) of a dynamic-exception-specification (15.4p1),
	// after `throw`.
	if (!expect(TokenKind::OP_LPAREN))
		return false;
	ListFrame<TypeId*> types(type_ids_);
	if (!at(TokenKind::OP_RPAREN))
	{
		do
		{
			// A pack expansion `T...` is the type-id's pack declarator.
			const uint32_t mentions = pack_mentions_;
			TypeId* type = parse_type_id();
			if (type == nullptr)
				return false;
			if (type->declarator != nullptr && type->declarator->pack != PackPosition::None)
				pack_mentions_ = mentions;
			types.push(type);
		} while (accept(TokenKind::OP_COMMA));
	}
	if (!expect(TokenKind::OP_RPAREN))
		return false;
	out = types.take(arena_);
	return true;
}

bool Parser::parse_function_qualifiers(ListFrame<FunctionQualifier>& qualifiers, Attribute** attributes)
{
	// [dcl.fct]: cv, ref, exception specification, trailing result.
	unsigned cv_seen = 0;
	enum class Position { Cv, Ref, Exception, Trailing, Virt, Contract };
	Position position = Position::Cv;
	bool final_seen = false, override_seen = false;
	for (;;)
	{
		// A named declarator's GNU attributes among them appertain to the
		// declared entity (GCC); an attribute-specifier there to the
		// function type (8.3.5p1), marked so.
		if (attributes != nullptr)
		{
			Attribute** added = attributes;
			while (*added != nullptr)
				added = &(*added)->next;
			if (!collect_attributes(*attributes))
				return false;
			for (Attribute* attribute = *added; attribute != nullptr; attribute = attribute->next)
				attribute->on_type = attribute->on_type || attribute->standard;
		}
		else if (!skip_attributes())
			return false;
		FunctionQualifier qualifier = FunctionQualifier();
		qualifier.location = location();
		if (at(TokenKind::KW_CONST) || at(TokenKind::KW_VOLATILE))
		{
			const unsigned bit = at(TokenKind::KW_CONST) ? 1u : 2u;
			if (position != Position::Cv || (cv_seen & bit) != 0)
				return fail();
			cv_seen |= bit;
			qualifier.kind = FunctionQualifierKind::Cv;
			qualifier.token = tok().simple;
			next();
		}
		else if (at(TokenKind::OP_AMP) || at(TokenKind::OP_LAND))
		{
			if (position != Position::Cv)
				return fail();
			position = Position::Ref;
			qualifier.kind = FunctionQualifierKind::Ref;
			qualifier.token = tok().simple;
			next();
		}
		else if (accept(TokenKind::KW_NOEXCEPT))
		{
			if (position >= Position::Exception)
				return fail();
			position = Position::Exception;
			qualifier.kind = FunctionQualifierKind::Noexcept;
			if (at(TokenKind::OP_LPAREN))
			{
				next();
				qualifier.has_operand = true;
				const bool saved_angle = angle_;
				angle_ = false;
				qualifier.noexcept_operand = parse_expression();
				angle_ = saved_angle;
				if (qualifier.noexcept_operand == nullptr || !expect(TokenKind::OP_RPAREN))
					return false;
			}
		}
		else if (accept(TokenKind::KW_THROW))
		{
			if (position >= Position::Exception)
				return fail();
			position = Position::Exception;
			qualifier.kind = FunctionQualifierKind::Throw;
			if (!parse_throw_types(qualifier.throw_types))
				return false;
		}
		else if (accept(TokenKind::OP_ARROW))
		{
			if (position >= Position::Trailing)
				return fail();
			position = Position::Trailing;
			qualifier.kind = FunctionQualifierKind::TrailingReturn;
			qualifier.trailing = parse_type_id(DeclaratorMode::Abstract, true, nullptr, TypeIdContext::TrailingReturn);
			if (qualifier.trailing == nullptr)
				return false;
		}
		else if (cxx20_ && accept(TokenKind::KW_REQUIRES))
		{
			if (position >= Position::Virt)
				return fail();
			qualifier.kind = FunctionQualifierKind::Requires;
			qualifier.noexcept_operand = parse_constraint_expression();
			if (qualifier.noexcept_operand == nullptr)
				return false;
			qualifiers.push(qualifier);
			return true;
		}
		else if (cxx26_ && !c_source_ && at_identifier() && at(TokenKind::OP_LPAREN, 1) &&
			(at_identifier(identifiers_.intern("pre", 3)) || at_identifier(identifiers_.intern("post", 4))))
		{
			position = Position::Contract;
			qualifier.kind = at_identifier(identifiers_.intern("pre", 3)) ? FunctionQualifierKind::Precondition
																		 : FunctionQualifierKind::Postcondition;
			next();
			next();
			if (qualifier.kind == FunctionQualifierKind::Postcondition && at_identifier() && at(TokenKind::OP_COLON, 1))
			{
				qualifier.virt = tok().identifier;
				next();
				next();
			}
			const bool saved_angle = angle_;
			angle_ = false;
			qualifier.noexcept_operand = parse_expression();
			angle_ = saved_angle;
			if (!qualifier.noexcept_operand || !expect(TokenKind::OP_RPAREN))
				return false;
		}
		else if (at_identifier(final_) || at_identifier(override_))
		{
			if (position == Position::Contract)
				return fail();
			bool& seen = at_identifier(final_) ? final_seen : override_seen;
			if (!mark_once(seen))
				return fail();
			position = Position::Virt;
			qualifier.kind = FunctionQualifierKind::Virt;
			qualifier.virt = tok().identifier;
			next();
		}
		else
		{
			return true;
		}
		qualifiers.push(qualifier);
	}
}

TypeId* Parser::parse_type_id(DeclaratorMode mode, bool definite, SpecifierInfo* specified, TypeIdContext context)
{
	TypeId* type = make<TypeId>();
	type->location = location();
	type->declarator = nullptr;
	SpecifierInfo info;
	{
		ListFrame<DeclSpecifier> specifiers(specs_);
		const uint8_t saved_definite = definite_type_;
		definite_type_ = definite ? kDefiniteType | (cxx20_ ? kTypeOnly : 0) : 0;
		const bool parsed = parse_type_specifier_seq(specifiers, info, context);
		definite_type_ = saved_definite;
		if (!parsed)
			return nullptr;
		type->specifiers = specifiers.take(arena_);
	}
	if (specified != nullptr)
		*specified = info;
	return finish_type_id(type, info, mode, definite && cxx20_);
}

TypeId* Parser::parse_type_id_from_name(Name* name, const NameInfo& name_info, uint32_t start)
{
	TypeId* type = make<TypeId>();
	type->location = start;
	type->declarator = nullptr;
	SpecifierInfo info = SpecifierInfo();
	{
		ListFrame<DeclSpecifier> specifiers(specs_);
		DeclSpecifier specifier = DeclSpecifier();
		specifier.location = start;
		if (!name->global && name->components.size == 1 && name->last().kind == NameComponentKind::Decltype)
		{
			specifier.kind = DeclSpecKind::Decltype;
			specifier.operand = name->last().decltype_operand;
		}
		else
		{
			specifier.kind = DeclSpecKind::Name;
			specifier.name = name;
			info.type_scope = name_info.scope;
			info.type_template_member = name_info.template_member;
		}
		specifiers.push(specifier);
		info.has_type = true;
		const uint8_t saved_definite = definite_type_;
		definite_type_ = 0;
		const bool parsed = continue_type_specifier_seq(specifiers, info);
		definite_type_ = saved_definite;
		if (!parsed)
			return nullptr;
		type->specifiers = specifiers.take(arena_);
	}
	return finish_type_id(type, info, DeclaratorMode::Abstract, false);
}

TypeId* Parser::finish_type_id(TypeId* type, const SpecifierInfo& info, DeclaratorMode mode, bool type_only)
{
	Declarator* declarator = make<Declarator>();
	*declarator = Declarator();
	declarator->abstract = true;
	declarator->location = location();
	if (!parse_declarator_into(mode, declarator, type_only))
		return nullptr;
	if (!declarator_is_empty(declarator))
		type->declarator = declarator;
	type_id_scope_ = type->declarator == nullptr ? info.type_scope : nullptr;
	type_id_record_ = type->declarator == nullptr && info.type_scope != nullptr && info.type_scope->parameter_bases
		? typedef_record(info.type_name, info.type_name_info.scope, info.type_name_info.category, info.type_mentions)
		: 0;
	return type;
}

} // namespace syntax
