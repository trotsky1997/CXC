#include "syntax/parser.h"

#include "lex/identifier_table.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace syntax {

void Parser::restore_local_labels(size_t first)
{
	while (local_label_bindings_.size() > first)
	{
		const LocalLabelBinding& binding = local_label_bindings_.back();
		local_label_indices_.set(binding.name, binding.previous);
		local_label_bindings_.pop_back();
	}
}

const Identifier* Parser::local_label(const Identifier* name) const
{
	if (local_label_bindings_.empty())
		return name;
	const uint32_t index = local_label_indices_.find(name);
	return index == PointerMap::kMissing ? name : local_label_bindings_[index].identity;
}

bool Parser::at_local_label()
{
	const char keyword[] = "__label__";
	return at_identifier() && tok().identifier->length == sizeof(keyword) - 1 &&
		std::memcmp(tok().identifier->spelling, keyword, sizeof(keyword) - 1) == 0;
}

bool Parser::parse_local_labels(size_t first)
{
	do
	{
		require_gnu_c_extension(location(), "local label declarations are a GNU C extension");
		next();
		do
		{
			if (!at_identifier())
				return fail();
			const Identifier* name = tok().identifier;
			const uint32_t previous = local_label_indices_.find(name);
			if (previous != PointerMap::kMissing && previous >= first)
				throw ParseError(location(), "duplicate local label declaration");
			std::string spelling(name->spelling, name->length);
			spelling += ".local." + std::to_string(local_label_count_++);
			const Identifier* identity = identifiers_.intern(spelling.data(), static_cast<uint32_t>(spelling.size()));
			local_label_indices_.set(name, static_cast<uint32_t>(local_label_bindings_.size()));
			local_label_bindings_.push_back(LocalLabelBinding{ name, identity, previous });
			next();
		} while (accept(TokenKind::OP_COMMA));
		if (!expect(TokenKind::OP_SEMICOLON))
			return false;
	} while (at_local_label());
	return true;
}

CompoundStmt* Parser::parse_compound_statement(bool new_scope)
{
	CompoundStmt* stmt = make<CompoundStmt>(StmtKind::Compound, location());
	if (!expect(TokenKind::OP_LBRACE))
		return nullptr;
	// A body in a statement read again (a lambda's, a local class member's)
	// is read as written: its statements have readings of their own.
	const ConflictScope conflicts(conflicts_);
	const CFloatPragmas saved_pragmas = c_float_pragmas_;
	if (c_source_)
	{
		tokens_.apply_c_float_pragmas(c_float_pragmas_);
		const CPragmaSetting contract = c_float_pragmas_.contract;
		if (c_float_pragmas_.fenv == CPragmaSetting::On)
			stmt->c_float_settings |= Stmt::FenvAccess;
		if (contract == CPragmaSetting::On || (contract != CPragmaSetting::Off && c_contract_by_default_))
			stmt->c_float_settings |= Stmt::FloatContract;
		if (c_float_pragmas_.complex_range == CPragmaSetting::On)
			stmt->c_float_settings |= Stmt::ComplexLimitedRange;
	}
	Scope* saved = scopes_.current();
	if (new_scope)
		scopes_.push(ScopeKind::Block, nullptr);
	ListFrame<Stmt*> items(stmts_);
	const LocalLabelScope local_labels(*this);
	bool parsed = !c_source_ || !at_local_label() || parse_local_labels(local_labels.first);
	bool statements = false;
	while (parsed && !at(TokenKind::OP_RBRACE))
	{
		if (tentative_depth_ == 0)
		{
			failed_template_lists_.clear();
			angle_fences_.clear();
		}
		if (tok().is_end())
		{
			parsed = fail();
			break;
		}
		Stmt* declaration_after_label = nullptr;
		Stmt* item = parse_statement(&declaration_after_label);
		if (item == nullptr)
		{
			parsed = false;
			break;
		}
		if (c_before_c99_)
		{
			if (item->kind != StmtKind::Declaration)
				statements = true;
			else if (statements)
				require_c_extension(item->location, CEdition::C99, "a declaration after a statement requires C99");
		}
		items.push(item);
		if (declaration_after_label != nullptr)
			items.push(declaration_after_label);
	}
	c_float_pragmas_ = saved_pragmas;
	scopes_.set_current(saved);
	if (!parsed)
		return nullptr;
	stmt->items.closing_location = location();
	if (!expect(TokenKind::OP_RBRACE))
		return nullptr;
	stmt->items = items.take(arena_);
	return stmt;
}

namespace {

// `keyword ( N <` or `keyword ( N ::` with N a template whose
// specializations may disagree on a member's category: the head may begin
// with a declaration whose type is such a member (an expression's
// operand's category does not decide its parse).
bool HeadNamesSpecialized(const ParseToken& name, const ParseToken& next, const NameScopes& scopes)
{
	return name.is_identifier() && (next.is(TokenKind::OP_LT) || next.is(TokenKind::OP_COLON2)) &&
		scopes.member_conflicts(name.identifier);
}

} // namespace

Stmt* Parser::parse_statement(Stmt** declaration_after_label)
{
	NestingGuard nesting(*this);
	// The next label or the final statement fills the previous label's
	// body directly in the arena. Only a nested statement needs a new frame.
	Stmt* first = nullptr;
	Stmt** slot = &first;
	for (;;)
	{
		const ParseToken following = tok();
		if (first != nullptr && (c_source_ || cxx23_) &&
			declaration_after_label != nullptr && following.is(TokenKind::OP_RBRACE))
		{
			// P2324R2: in C++23, like C23, a trailing label in a
			// compound statement labels an implicit null statement.
			if (c_source_)
				require_c_extension(following, CEdition::C23, "a label at the end of a compound statement requires C23");
		}
		else
		{
			// Leading attributes belong to a declaration, otherwise drop them.
			Attribute* attributes = nullptr;
			if (!collect_attributes(attributes, nullptr, CAlignment::EndAttributes))
				return nullptr;
			const ParseToken token = tok();
			const uint32_t start = token.location;
			if (token.is(TokenKind::KW_CASE))
			{
				CaseStmt* label = make<CaseStmt>(StmtKind::Case, start);
				next();
				label->value = parse_conditional_expression();
				if (c_source_ && accept(TokenKind::OP_DOTS))
				{
					require_gnu_c_extension(start, "case ranges are a GNU C extension");
					Expr* last = parse_conditional_expression();
					if (last == nullptr)
						return nullptr;
					label->range_end = make<CaseRangeEnd>();
					label->range_end->expression = last;
				}
				if (label->value == nullptr || !expect(TokenKind::OP_COLON))
					return nullptr;

				*slot = label;
				slot = &label->body;
				continue;
			}
			if (token.is(TokenKind::KW_DEFAULT) || (token.is_identifier() && at(TokenKind::OP_COLON, 1)))
			{
				const bool named = token.is_identifier();
				LabeledStmt* label = make<LabeledStmt>(named ? StmtKind::Labeled : StmtKind::Default, start);
				label->label = named ? local_label(token.identifier) : nullptr;
				next();
				if (!expect(TokenKind::OP_COLON))
					return nullptr;
				*slot = label;
				slot = &label->body;
				continue;
			}
			Stmt* body = parse_unlabeled_statement(attributes, token);
			if (body == nullptr)
				return nullptr;
			if (first == nullptr || !c_source_ || body->kind != StmtKind::Declaration)
			{
				*slot = body;
				return first;
			}
			if (declaration_after_label == nullptr)
				throw ParseError(
					following.location, "a label before a declaration requires an enclosing compound statement");
			require_c_extension(following, CEdition::C23, "a label before a declaration requires C23");
			*declaration_after_label = body;
		}
		// A C23 or terminal C++23 label ends in an implicit null statement. A following
		// declaration is a separate item in the same block.
		ExpressionStmt* empty = make<ExpressionStmt>(StmtKind::Expression, following.location);
		empty->expression = nullptr;
		*slot = empty;
		return first;
	}
}

Stmt* Parser::parse_unlabeled_statement(Attribute* attributes, const ParseToken& token)
{
	const uint32_t start = token.location;
	if (is_coroutine_keyword(token, TokenKind::KW_CO_RETURN, coroutine_keywords_[2]))
	{
		// co_return expression-or-braced-init-list? ; (C++20 9.5.4).
		next();
		Expr* operand = nullptr;
		if (!at(TokenKind::OP_SEMICOLON) &&
			(operand = at(TokenKind::OP_LBRACE) ? parse_braced_init_list() : parse_expression()) == nullptr)
			return nullptr;
		if (!expect(TokenKind::OP_SEMICOLON))
			return nullptr;
		ExpressionStmt* stmt = make<ExpressionStmt>(StmtKind::Expression, start);
		stmt->expression = coroutine_operation(TokenKind::KW_CO_RETURN, operand, start);
		return stmt;
	}
	if (cxx26_ && !c_source_ && token.is_identifier() &&
		at_identifier(identifiers_.intern("contract_assert", 15)) && at(TokenKind::OP_LPAREN, 1))
	{
		next();
		next();
		auto* stmt = make<ExpressionStmt>(StmtKind::Expression, start);
		stmt->contract_assertion = true;
		stmt->expression = parse_expression();
		if (!stmt->expression || !expect(TokenKind::OP_RPAREN) || !expect(TokenKind::OP_SEMICOLON))
			return nullptr;
		return stmt;
	}
	// `co_await e;`, `co_yield e;` and GNU's `__real__ e ...;` are no
	// declarations.
	const uint8_t part = token.is_identifier() ? gnu_names_.kind(token.identifier) : 0;
	if (is_coroutine_keyword(token, TokenKind::KW_CO_AWAIT, coroutine_keywords_[0]) ||
		is_coroutine_keyword(token, TokenKind::KW_CO_YIELD, coroutine_keywords_[1]) || part == GnuNames::kRealPart ||
		part == GnuNames::kImagPart)
		return parse_expression_statement();
	if (token.kind != ParseTokenKind::Simple)
		return parse_declaration_or_expression_statement(attributes);
	switch (token.simple)
	{
	case TokenKind::OP_LBRACE:
		return parse_compound_statement(true);
	// A condition's or for-range-declaration's names, like a declaration
	// statement's, may need the statement read each way.
	case TokenKind::KW_IF:
		if (scopes_.any_member_conflicts() && HeadNamesSpecialized(tok(2), tok(3), scopes_))
			return read_statement(&Parser::parse_control_reading, nullptr);
		return parse_if();
	case TokenKind::KW_SWITCH:
		if (scopes_.any_member_conflicts() && HeadNamesSpecialized(tok(2), tok(3), scopes_))
			return read_statement(&Parser::parse_control_reading, nullptr);
		return parse_loop_or_switch(StmtKind::Switch);
	case TokenKind::KW_WHILE:
		if (scopes_.any_member_conflicts() && HeadNamesSpecialized(tok(2), tok(3), scopes_))
			return read_statement(&Parser::parse_control_reading, nullptr);
		return parse_loop_or_switch(StmtKind::While);
	case TokenKind::KW_DO:
		return parse_do();
	case TokenKind::KW_FOR:
		if (scopes_.any_member_conflicts() && HeadNamesSpecialized(tok(2), tok(3), scopes_))
			return read_statement(&Parser::parse_control_reading, nullptr);
		return parse_for();
	case TokenKind::KW_TRY:
		return parse_try();
	case TokenKind::KW_BREAK:
	case TokenKind::KW_CONTINUE:
	{
		JumpStmt* jump = make<JumpStmt>(
			token.simple == TokenKind::KW_BREAK ? StmtKind::Break : StmtKind::Continue, start);
		next();
		if (cxx29_ && at_identifier())
		{
			jump->label = local_label(tok().identifier);
			next();
		}
		return expect(TokenKind::OP_SEMICOLON) ? jump : nullptr;
	}
	case TokenKind::KW_GOTO:
	{
		GotoStmt* jump = make<GotoStmt>(StmtKind::Goto, start);
		next();
		if (accept(TokenKind::OP_STAR))
		{
			jump->label = nullptr;
			jump->target = parse_expression();
			return jump->target != nullptr && expect(TokenKind::OP_SEMICOLON) ? jump : nullptr;
		}
		if (!at_identifier())
		{
			fail();
			return nullptr;
		}
		jump->label = local_label(tok().identifier);
		next();
		return expect(TokenKind::OP_SEMICOLON) ? jump : nullptr;
	}
	case TokenKind::KW_RETURN:
	case TokenKind::KW_THROW:
		return read_statement(&Parser::parse_value_statement, nullptr);
	case TokenKind::KW_ASM:
		return parse_asm();
	default:
		return parse_declaration_or_expression_statement(attributes);
	}
}

Decl* Parser::parse_asm_declaration()
{
	AsmDecl* decl = make<AsmDecl>(DeclKind::Asm, location());
	next();
	if (!expect(TokenKind::OP_LPAREN) || !tok().is_literal() || (tok().flags & kStringLiteral) == 0)
	{
		fail();
		return nullptr;
	}
	decl->text = tok().spelling;
	next();
	if (!expect(TokenKind::OP_RPAREN) || !expect(TokenKind::OP_SEMICOLON))
		return nullptr;
	if (assembly_environment_ == UINT32_MAX)
	{
		fail();
		return nullptr;
	}
	++assembly_environment_;
	return decl;
}

Stmt* Parser::parse_asm()
{
	// asm volatile? inline? ( string-literal [: outputs [: inputs
	// [: clobbers]]] ) ; -- `::` stands for two colons.
	AsmStmt* stmt = make<AsmStmt>(StmtKind::Asm, location());
	has_inline_assembly_ = true;
	stmt->assembly_environment = assembly_environment_;
	stmt->is_volatile = false;
	next();
	for (;;)
	{
		if (accept(TokenKind::KW_VOLATILE))
			stmt->is_volatile = true;
		else if (accept(TokenKind::KW_INLINE))
			stmt->is_inline = true;
		else if (accept(TokenKind::KW_GOTO))
			stmt->is_goto = true;
		else
			break;
	}
	if (!expect(TokenKind::OP_LPAREN) || !tok().is_literal() || (tok().flags & kStringLiteral) == 0)
	{
		fail();
		return nullptr;
	}
	stmt->text = tok().spelling;
	next();
	// Rare: collected locally rather than on the scratch stacks.
	std::vector<AsmOperand> outputs, inputs;
	std::vector<GotoStmt*> labels;
	std::vector<TokenSpelling> clobbers;
	uint32_t section = 0;
	uint32_t pending_colons = 0;
	for (;;)
	{
		if (pending_colons == 0)
		{
			if (accept(TokenKind::OP_COLON))
				pending_colons = 1;
			else if (accept(TokenKind::OP_COLON2))
				pending_colons = 2;
			else
				break;
		}
		--pending_colons;
		if (++section > (stmt->is_goto ? 4u : 3u))
		{
			fail();
			return nullptr;
		}
		if (pending_colons != 0 || at(TokenKind::OP_COLON) || at(TokenKind::OP_COLON2) || at(TokenKind::OP_RPAREN))
			continue;
		do
		{
			if (section == 4)
			{
				if (!at_identifier())
				{
					fail();
					return nullptr;
				}
				GotoStmt* label = make<GotoStmt>(StmtKind::Goto, location());
				const Identifier* name = tok().identifier;
				label->label = local_label(name);
				if (label->label != name)
					label->asm_spelling = name;
				labels.push_back(label);
				next();
				continue;
			}
			if (section == 3)
			{
				if (!tok().is_literal() || (tok().flags & kStringLiteral) == 0)
				{
					fail();
					return nullptr;
				}
				clobbers.push_back(tok().spelling);
				next();
				continue;
			}
			AsmOperand operand = AsmOperand();
			operand.location = location();
			if (accept(TokenKind::OP_LSQUARE))
			{
				if (!at_identifier())
				{
					fail();
					return nullptr;
				}
				operand.name = tok().identifier;
				next();
				if (!expect(TokenKind::OP_RSQUARE))
					return nullptr;
			}
			if (!tok().is_literal() || (tok().flags & kStringLiteral) == 0)
			{
				fail();
				return nullptr;
			}
			operand.constraint = tok().spelling;
			next();
			if (!expect(TokenKind::OP_LPAREN))
				return nullptr;
			operand.expression = parse_expression();
			if (operand.expression == nullptr || !expect(TokenKind::OP_RPAREN))
				return nullptr;
			(section == 1 ? outputs : inputs).push_back(operand);
		} while (accept(TokenKind::OP_COMMA));
	}
	if (!expect(TokenKind::OP_RPAREN) || !expect(TokenKind::OP_SEMICOLON))
		return nullptr;
	stmt->is_extended = section != 0;
	stmt->labels = Slice<GotoStmt*>{ labels.empty() ? nullptr : arena_.copy_array(labels.data(), labels.size()),
		static_cast<uint32_t>(labels.size()) };
	stmt->outputs = Slice<AsmOperand>{
		outputs.empty() ? nullptr : arena_.copy_array(outputs.data(), static_cast<uint32_t>(outputs.size())),
		static_cast<uint32_t>(outputs.size())
	};
	stmt->inputs = Slice<AsmOperand>{
		inputs.empty() ? nullptr : arena_.copy_array(inputs.data(), static_cast<uint32_t>(inputs.size())),
		static_cast<uint32_t>(inputs.size())
	};
	stmt->clobbers = Slice<TokenSpelling>{
		clobbers.empty() ? nullptr : arena_.copy_array(clobbers.data(), static_cast<uint32_t>(clobbers.size())),
		static_cast<uint32_t>(clobbers.size())
	};
	return stmt;
}

Stmt* Parser::parse_value_statement(Attribute*)
{
	const uint32_t start = location();
	const bool is_return = at(TokenKind::KW_RETURN);
	if (cxx20_ && is_return)
		function_body_syntax_ |= kOrdinaryReturn;
	ValueStmt* jump = make<ValueStmt>(is_return ? StmtKind::Return : StmtKind::Throw, start);
	jump->value = nullptr;
	next();
	if (!at(TokenKind::OP_SEMICOLON))
	{
		if (is_return)
			jump->value = at(TokenKind::OP_LBRACE) ? parse_braced_init_list() : parse_expression();
		else
			jump->value = parse_assignment_expression();
		if (jump->value == nullptr)
			return nullptr;
	}
	return expect(TokenKind::OP_SEMICOLON) ? jump : nullptr;
}

bool Parser::statement_starts_declaration(bool& tentative)
{
	if (at_c_extension())
	{
		Tentative probe(*this);
		consume_c_extensions();
		return statement_starts_declaration(tentative);
	}
	// Declarations win when both parses are possible (6.8): keywords that
	// only begin declarations commit to one; a type followed by `(` might be
	// a functional cast, so that declaration is tentative.
	tentative = false;
	const ParseToken token = tok();
	if (token.kind == ParseTokenKind::Simple)
	{
		switch (token.simple)
		{
		case TokenKind::KW_ALIGNAS:
			return c_source_;
		case TokenKind::KW_TYPEDEF:
		case TokenKind::KW_STATIC:
		case TokenKind::KW_EXTERN:
		case TokenKind::KW_REGISTER:
		case TokenKind::KW_THREAD_LOCAL:
		case TokenKind::KW_CONSTEXPR:
		case TokenKind::KW_CONSTEVAL:
		case TokenKind::KW_CONSTINIT:
		case TokenKind::KW_MUTABLE:
		case TokenKind::KW_INLINE:
		case TokenKind::KW_VIRTUAL:
		case TokenKind::KW_EXPLICIT:
		case TokenKind::KW_FRIEND:
		case TokenKind::KW_CLASS:
		case TokenKind::KW_STRUCT:
		case TokenKind::KW_UNION:
		case TokenKind::KW_ENUM:
		case TokenKind::KW_NAMESPACE:
		case TokenKind::KW_USING:
		case TokenKind::KW_STATIC_ASSERT:
		case TokenKind::KW_TYPEOF:
		case TokenKind::KW_TYPEOF_UNQUAL:
		case TokenKind::KW_TEMPLATE:
		case TokenKind::KW_CONST:
		case TokenKind::KW_VOLATILE:
		case TokenKind::KW_RESTRICT:
		case TokenKind::KW_AUTO:
			return true;
		case TokenKind::KW_BOOL:
		case TokenKind::KW_CHAR:
		case TokenKind::KW_CHAR8_T:
		case TokenKind::KW_CHAR16_T:
		case TokenKind::KW_CHAR32_T:
		case TokenKind::KW_DOUBLE:
		case TokenKind::KW_FLOAT:
		case TokenKind::KW_INT:
		case TokenKind::KW_LONG:
		case TokenKind::KW_SHORT:
		case TokenKind::KW_SIGNED:
		case TokenKind::KW_UNSIGNED:
		case TokenKind::KW_VOID:
		case TokenKind::KW_WCHAR_T:
			if (at(TokenKind::OP_LBRACE, 1))
				return false;
			tentative = at(TokenKind::OP_LPAREN, 1);
			return true;
		case TokenKind::KW_TYPENAME:
		case TokenKind::KW_DECLTYPE:
			tentative = true;
			return true;
		case TokenKind::OP_COLON2:
			break;
		default:
			return false;
		}
	}
	else if (!token.is_identifier())
	{
		return false;
	}
	else
	{
		const uint8_t gnu = gnu_names_.kind(token.identifier);
		if (gnu == GnuNames::kCAutoType || (c_source_ && gnu == static_cast<uint8_t>(GnuTrait::AddAtomic) + 1) ||
			(gnu == GnuNames::kConstinit && at_constinit_specifier()))
			return true;
		if (at_gnu_decltype())
		{
			// GNU `__typeof__ (` and `__underlying_type (`, as decltype.
			tentative = true;
			return true;
		}
	}
	Tentative probe(*this);
	NameInfo info;
	Name* name = parse_name(NameMode::Type, info);
	if (name == nullptr)
		return false;
	bool type = is_type(name, info);
	if (!type && info.category == NameCategory::None && at_identifier() && !at_identifier(final_) &&
		!at_identifier(override_))
		type = true;
	// C++20: a type-constraint and its placeholder begin a declaration.
	if (info.category == NameCategory::Concept && cxx20_ &&
		(at(TokenKind::KW_AUTO) ||
			(at(TokenKind::KW_DECLTYPE) && at(TokenKind::OP_LPAREN, 1) && at(TokenKind::KW_AUTO, 2) &&
				at(TokenKind::OP_RPAREN, 3))))
		return true;
	if (!type || at(TokenKind::OP_LBRACE))
		return false;
	tentative = at(TokenKind::OP_LPAREN);
	return true;
}

Stmt* Parser::parse_declaration_or_expression_statement(Attribute* attributes)
{
	return read_statement(&Parser::parse_statement_reading, attributes);
}

Stmt* Parser::read_statement(StatementReader reader, Attribute* attributes)
{
	// A statement (with no substatement, or a selection or iteration
	// statement whose head may declare such a name's type, see
	// control_head_qualified; its substatements' statements are read in
	// their own right) whose lookups met names the specializations of their
	// templates give different categories is read again once per other
	// category those names have (the ones that have it
	// take it, see resolve_component). A reading is kept when it parses, takes
	// the tokens the first kept one took, and took the first such name its
	// reading records with a category no kept one did; several are kept for
	// semantic analysis to choose by that name (AmbiguousStmt). The tokens
	// stay retained for the other readings.
	if (!reads_alternatives())
		return (this->*reader)(attributes);
	const bool outer_active = alternatives_active_;
	alternatives_active_ = true;
	const uint32_t start_location = location();
	tokens_.retain();
	const uint32_t start = tokens_.position();
	const ConflictScope outer(conflicts_);
	std::vector<std::pair<uint32_t, CompoundStmt*>> shared;
	std::vector<std::pair<uint32_t, CompoundStmt*>>* const outer_shared = shared_bodies_;
	shared_bodies_ = &shared;
	Stmt* readings[AmbiguousStmt::kMaxReadings];
	ReadingCategory categories[AmbiguousStmt::kMaxReadings];
	uint32_t count = 0;
	uint32_t end = start;
	StatementConflict kept = StatementConflict{ nullptr, 0, NameCategory::None, 0 };
	uint8_t seen = 0;
	for (unsigned take = 0; take <= static_cast<unsigned>(NameCategory::Namespace); ++take)
	{
		// The first reading takes each name's found category.
		if (take != 0 && (seen & CategoryBit(static_cast<NameCategory>(take))) == 0)
			continue;
		tokens_.rewind(start);
		conflicts_.take = static_cast<NameCategory>(take);
		conflicts_.statement.name = nullptr;
		conflicts_.seen = 0;
		Tentative attempt(*this);
		Stmt* reading = (this->*reader)(attributes);
		const StatementConflict conflict = conflicts_.statement;
		const ReadingCategory category = ReadingOf(conflict.category);
		if (take == 0)
			seen = conflicts_.seen;
		bool repeated = false;
		for (uint32_t i = 0; i < count; ++i)
			repeated = repeated || categories[i] == category;
		if (reading == nullptr ||
			(count != 0 && (tokens_.position() != end || kept.name == nullptr || conflict.name == nullptr || repeated)))
			continue;
		conflicts_.take = NameCategory::None;
		attempt.commit();
		if (count == 0)
			kept = conflict;
		readings[count] = reading;
		categories[count++] = category;
		end = tokens_.position();
	}
	shared_bodies_ = outer_shared;
	alternatives_active_ = outer_active;
	tokens_.rewind(end);
	tokens_.release();
	if (count <= 1)
		return count != 0 ? readings[0] : nullptr;
	AmbiguousStmt* ambiguous = make<AmbiguousStmt>(StmtKind::Ambiguous, start_location);
	for (uint32_t i = 0; i < count; ++i)
	{
		ambiguous->readings[i] = readings[i];
		ambiguous->categories[i] = categories[i];
	}
	ambiguous->count = static_cast<uint8_t>(count);
	ambiguous->name = kept.name;
	ambiguous->component = kept.component;
	return ambiguous;
}

Stmt* Parser::parse_control_reading(Attribute*)
{
	// A selection or iteration statement whose head is read each way (see
	// parse_statement).
	switch (tok().simple)
	{
	case TokenKind::KW_IF:
		return parse_if();
	case TokenKind::KW_SWITCH:
		return parse_loop_or_switch(StmtKind::Switch);
	case TokenKind::KW_WHILE:
		return parse_loop_or_switch(StmtKind::While);
	default:
		return parse_for();
	}
}

Stmt* Parser::parse_statement_reading(Attribute* attributes)
{
	return parse_statement_reading(attributes, false);
}

Stmt* Parser::parse_statement_reading(Attribute* attributes, bool scoped_declaration)
{
	const uint32_t start = location();
	bool tentative = false;
	if (statement_starts_declaration(tentative))
	{
		if (!tentative)
		{
			if (scoped_declaration)
				scopes_.push(ScopeKind::Block, nullptr);
			DeclarationStmt* stmt = make<DeclarationStmt>(StmtKind::Declaration, start);
			stmt->declaration = parse_declaration(DeclContext::Block, attributes);
			return stmt->declaration == nullptr ? nullptr : stmt;
		}
		Tentative attempt(*this);
		if (scoped_declaration)
			scopes_.push(ScopeKind::Block, nullptr);
		DeclarationStmt* stmt = make<DeclarationStmt>(StmtKind::Declaration, start);
		stmt->declaration = parse_declaration(DeclContext::Block, attributes);
		if (stmt->declaration != nullptr)
		{
			attempt.commit();
			return stmt;
		}
	}
	return parse_expression_statement();
}

Stmt* Parser::parse_expression_statement()
{
	ExpressionStmt* stmt = make<ExpressionStmt>(StmtKind::Expression, location());
	stmt->expression = nullptr;
	if (accept(TokenKind::OP_SEMICOLON))
		return stmt;
	stmt->expression = parse_expression();
	if (stmt->expression == nullptr || !expect(TokenKind::OP_SEMICOLON))
		return nullptr;
	return stmt;
}

bool Parser::parse_condition(Condition& condition)
{
	condition.expression = nullptr;
	condition.declaration = nullptr;
	// An attribute-specifier-seq begins a condition declaration (6.4p1;
	// the attributes are skipped).
	Attribute* attributes = nullptr;
	const bool attributed = at_attribute();
	if (attributed && !collect_attributes(attributes))
		return false;
	bool tentative = false;
	if (attributed || statement_starts_declaration(tentative))
	{
		// A condition declaration needs its initializer (6.4p1).
		Tentative attempt(*this);
		ListFrame<DeclSpecifier> specifiers(specs_);
		SpecifierInfo info;
		if (parse_decl_specifier_seq(specifiers, info) && info.has_type && !info.c_auto_type)
		{
			Declarator* declarator = parse_declarator(DeclaratorMode::Named);
			if (declarator != nullptr && (at(TokenKind::OP_ASS) || at(TokenKind::OP_LBRACE)))
			{
				declare_declarator(declarator, info);
				Initializer* initializer = parse_initializer(false);
				if (initializer != nullptr)
				{
					ConditionDeclaration* declaration = make<ConditionDeclaration>();
					declaration->specifiers = specifiers.take(arena_);
					declaration->declarator = declarator;
					declaration->initializer = initializer;
					condition.declaration = declaration;
					attempt.commit();
					return true;
				}
			}
		}
	}
	condition.expression = parse_expression();
	return condition.expression != nullptr;
}

namespace {

// The tokens a selection statement's scan for an init-statement's `;`
// looks ahead (see Parser::parse_selection_head).
const uint32_t kSelectionScan = 1024;

} // namespace

bool Parser::parse_selection_head(Stmt*& init, Condition& condition)
{
	// C++17's `if ( init-statement condition )` and switch alike (an
	// extension here, as hosted headers use it): an expression-statement, a
	// simple-declaration or (C++23) an alias-declaration, recognized by a
	// `;` before the closing parenthesis. The statement is then as if
	// `{ init-statement if ( condition ) ... }`. The scan for the `;` looks
	// at most kSelectionScan tokens ahead, which the token window holds
	// until they are parsed (a lambda's body in a condition would otherwise
	// be held whole). Past that a declaration is tried as the
	// init-statement (it is one when a `;` ends it), and the tokens are
	// otherwise parsed as the condition and, if a `;` follows, taken as the
	// init-statement (an expression).
	init = nullptr;
	// If no declaration can start here, the first expression is either
	// the condition or the initializer. Parse it once and use its delimiter.
	bool declaration = false;
	const bool may_declare = at_attribute() || at(TokenKind::KW_USING) || statement_starts_declaration(declaration);
	if (!may_declare && !at(TokenKind::OP_SEMICOLON))
	{
		const uint32_t start = location();
		condition.declaration = nullptr;
		condition.expression = parse_expression();
		if (condition.expression == nullptr)
			return false;
		if (!accept(TokenKind::OP_SEMICOLON))
			return true;
		ExpressionStmt* statement = make<ExpressionStmt>(StmtKind::Expression, start);
		statement->expression = condition.expression;
		init = statement;
		return parse_condition(condition);
	}
	int depth = 0;
	bool found = false;
	bool stopped = false;
	for (uint32_t ahead = 0;; ++ahead)
	{
		const ParseToken token = tok(ahead);
		if (token.is_end() || (depth == 0 && (token.is(TokenKind::OP_RPAREN) || token.is(TokenKind::OP_RBRACE))))
			break;
		if (depth == 0 && token.is(TokenKind::OP_SEMICOLON))
		{
			found = true;
			break;
		}
		if (ahead == kSelectionScan)
		{
			stopped = true;
			break;
		}
		if (token.is(TokenKind::OP_LPAREN) || token.is(TokenKind::OP_LSQUARE) || token.is(TokenKind::OP_LBRACE))
			++depth;
		else if (token.is(TokenKind::OP_RPAREN) || token.is(TokenKind::OP_RSQUARE) || token.is(TokenKind::OP_RBRACE))
			--depth;
	}
	const uint64_t position = tokens_.absolute_position();
	const auto failed = std::lower_bound(failed_selection_inits_.begin(), failed_selection_inits_.end(), position);
	const bool tried = failed != failed_selection_inits_.end() && *failed == position;
	if (!found && stopped && !tried && may_declare)
	{
		{
			Tentative attempt(*this);
			const uint32_t start = location();
			Attribute* attributes = nullptr;
			if (!at_attribute() || collect_attributes(attributes))
			{
				DeclarationStmt* statement = make<DeclarationStmt>(StmtKind::Declaration, start);
				statement->declaration = parse_declaration(DeclContext::Block, attributes);
				if (statement->declaration != nullptr)
				{
					attempt.commit();
					init = statement;
					return parse_condition(condition);
				}
			}
		}
		failed_selection_inits_.insert(
			std::lower_bound(failed_selection_inits_.begin(), failed_selection_inits_.end(), position), position);
	}
	if (!found)
	{
		const uint32_t start = location();
		if (!parse_condition(condition))
			return false;
		if (!stopped || !at(TokenKind::OP_SEMICOLON))
			return true;
		if (condition.expression != nullptr)
		{
			ExpressionStmt* statement = make<ExpressionStmt>(StmtKind::Expression, start);
			statement->expression = condition.expression;
			init = statement;
		}
		else
		{
			SimpleDecl* decl = make<SimpleDecl>(DeclKind::Simple, start);
			decl->specifiers = condition.declaration->specifiers;
			InitDeclarator* declarators = arena_.allocate_array<InitDeclarator>(1);
			declarators[0].declarator = condition.declaration->declarator;
			declarators[0].initializer = condition.declaration->initializer;
			decl->declarators = Slice<InitDeclarator>{ declarators, 1 };
			DeclarationStmt* statement = make<DeclarationStmt>(StmtKind::Declaration, start);
			statement->declaration = decl;
			init = statement;
		}
		next();
		return parse_condition(condition);
	}
	if (at(TokenKind::KW_USING))
	{
		const uint32_t start = location();
		Decl* alias = parse_using();
		if (alias == nullptr || alias->kind != DeclKind::Alias)
			return false;
		if (!cxx23_)
			throw ParseError(start, "a selection alias initializer requires C++23");
		DeclarationStmt* declaration = make<DeclarationStmt>(StmtKind::Declaration, start);
		declaration->declaration = alias;
		init = declaration;
		return parse_condition(condition);
	}
	Attribute* attributes = nullptr;
	if (at_attribute() && !collect_attributes(attributes))
		return false;
	init = at(TokenKind::OP_SEMICOLON) ? parse_expression_statement()
									   : parse_declaration_or_expression_statement(attributes);
	return init != nullptr && parse_condition(condition);
}

bool Parser::coroutine_operator(const Identifier* keyword)
{
	// C++20's co_await, co_yield and co_return are identifiers in C++11;
	// hosted headers' coroutine templates use them as operators, which they
	// are here where no declaration of the name is visible and an operand
	// (or co_return's `;`) follows (is_coroutine_keyword has checked that
	// the parse is hosted and the token is the keyword).
	if (scopes_.lookup(keyword, false).category != NameCategory::None)
		return false;
	const ParseToken following = tok(1);
	return !following.is(TokenKind::OP_RPAREN) && !following.is(TokenKind::OP_COMMA) &&
		!following.is(TokenKind::OP_ASS) && !following.is(TokenKind::OP_RSQUARE) &&
		(keyword == coroutine_keywords_[2] || !following.is(TokenKind::OP_SEMICOLON));
}

Expr* Parser::coroutine_operation(TokenKind kind, Expr* operand, uint32_t location)
{
	if (cxx20_)
		function_body_syntax_ |= kCoroutineOperation;
	CoroutineExpr* expr = make<CoroutineExpr>(ExprKind::Coroutine, location);
	expr->operation = kind;
	expr->operand = operand;
	return expr;
}

Stmt* Parser::with_selection_init(Stmt* init, Stmt* stmt, uint32_t start)
{
	if (init == nullptr || stmt == nullptr)
		return stmt;
	if (!cxx17_ && !c_source_)
		require_cxx_extension(init->location, 17, "a selection initializer is a C++17 extension");
	CompoundStmt* block = make<CompoundStmt>(StmtKind::Compound, start);
	block->selection_init = true;
	Stmt** items = arena_.allocate_array<Stmt*>(2);
	items[0] = init;
	items[1] = stmt;
	block->items = Slice<Stmt*>{ items, 2 };
	return block;
}

Stmt* Parser::parse_control_body()
{
	if (!c_source_ || c_before_c99_ || at(TokenKind::OP_LBRACE))
		return parse_statement();
	// C99 6.8.4 and 6.8.5 give each substatement its own block scope.
	Scope* saved = scopes_.current();
	scopes_.push(ScopeKind::Block, nullptr);
	Stmt* body = parse_statement();
	scopes_.set_current(saved);
	return body;
}

Stmt* Parser::parse_if()
{
	const uint32_t start = location();
	IfStmt* stmt = make<IfStmt>(StmtKind::If, start);
	stmt->else_branch = nullptr;
	next();
	stmt->is_constexpr = !c_source_ && at(TokenKind::KW_CONSTEXPR);
	if (!c_source_ && (at(TokenKind::KW_CONSTEVAL) || at(TokenKind::OP_LNOT)))
	{
		const bool negate = accept(TokenKind::OP_LNOT);
		if (!expect(TokenKind::KW_CONSTEVAL))
			return nullptr;
		if (!cxx23_)
			throw ParseError(start, "if consteval requires C++23");
		stmt->consteval_kind = negate ? IfStmt::Consteval::Negated : IfStmt::Consteval::Positive;
		stmt->condition = Condition{};
		if (!at(TokenKind::OP_LBRACE))
			throw ParseError(location(), "consteval if requires a compound statement");
		stmt->then_branch = parse_control_body();
		if (stmt->then_branch == nullptr)
			return nullptr;
		if (accept(TokenKind::KW_ELSE))
		{
			if (!at(TokenKind::OP_LBRACE))
				throw ParseError(location(), "consteval if requires a compound else statement");
			stmt->else_branch = parse_control_body();
			if (stmt->else_branch == nullptr)
				return nullptr;
		}
		return stmt;
	}
	if (stmt->is_constexpr)
	{
		if (!cxx17_)
			require_cxx_extension(location(), 17, "if constexpr is a C++17 extension");
		next();
	}
	Scope* saved = scopes_.current();
	if (!c_before_c99_)
		scopes_.push(ScopeKind::Block, nullptr);
	Stmt* init = nullptr;
	bool parsed = expect(TokenKind::OP_LPAREN) && parse_selection_head(init, stmt->condition) &&
		expect(TokenKind::OP_RPAREN);
	if (parsed)
	{
		stmt->then_branch = parse_control_body();
		parsed = stmt->then_branch != nullptr;
	}
	if (parsed && accept(TokenKind::KW_ELSE))
	{
		stmt->else_branch = parse_control_body();
		parsed = stmt->else_branch != nullptr;
	}
	scopes_.set_current(saved);
	return parsed ? with_selection_init(init, stmt, start) : nullptr;
}

Stmt* Parser::parse_loop_or_switch(StmtKind kind)
{
	const uint32_t start = location();
	ConditionalLoopStmt* stmt = make<ConditionalLoopStmt>(kind, start);
	next();
	Scope* saved = scopes_.current();
	if (!c_before_c99_)
		scopes_.push(ScopeKind::Block, nullptr);
	Stmt* init = nullptr;
	bool parsed = expect(TokenKind::OP_LPAREN) &&
		(kind == StmtKind::Switch ? parse_selection_head(init, stmt->condition) : parse_condition(stmt->condition)) &&
		expect(TokenKind::OP_RPAREN);
	if (parsed)
	{
		stmt->body = parse_control_body();
		parsed = stmt->body != nullptr;
	}
	scopes_.set_current(saved);
	return parsed ? with_selection_init(init, stmt, start) : nullptr;
}

Stmt* Parser::parse_do()
{
	DoStmt* stmt = make<DoStmt>(StmtKind::Do, location());
	next();
	Scope* saved = scopes_.current();
	if (c_source_ && !c_before_c99_)
		scopes_.push(ScopeKind::Block, nullptr);
	stmt->body = parse_control_body();
	const bool parsed = stmt->body != nullptr && expect(TokenKind::KW_WHILE) && expect(TokenKind::OP_LPAREN) &&
		(stmt->condition = parse_expression()) != nullptr && expect(TokenKind::OP_RPAREN) &&
		expect(TokenKind::OP_SEMICOLON);
	scopes_.set_current(saved);
	return parsed ? stmt : nullptr;
}

Stmt* Parser::parse_for()
{
	const uint32_t start = location();
	next();
	if (!expect(TokenKind::OP_LPAREN))
		return nullptr;
	Scope* saved = scopes_.current();
	if (!c_before_c99_)
		scopes_.push(ScopeKind::Block, nullptr);
	Stmt* result = nullptr;
	// A for-range-declaration or the for-init-statement's declaration may
	// begin with an attribute-specifier-seq (6.5.4p1, 6.5p1).
	Attribute* attributes = nullptr;
	if (at_attribute() && !collect_attributes(attributes, nullptr, CAlignment::EndAttributes))
	{
		scopes_.set_current(saved);
		return nullptr;
	}
	// P2360R0: an alias-declaration can be an init-statement. Parse
	// and bind it before distinguishing a range declaration from the
	// traditional for condition. Its written semicolon is consumed by
	// parse_using, and its name is in the loop's existing lexical scope.
	Decl* alias_init = nullptr;
	if (!c_source_ && attributes == nullptr && at(TokenKind::KW_USING))
	{
		alias_init = parse_using();
		if (alias_init == nullptr || alias_init->kind != DeclKind::Alias)
		{
			fail();
			scopes_.set_current(saved);
			return nullptr;
		}
		if (!cxx23_)
			throw ParseError(alias_init->location, "a for alias initializer requires C++23");
	}
	// The existing range-for equivalent has no init-statement field.
	// A declaration-only outer scope models the equivalent compound:
	// { alias; for (range-declaration : range-initializer) body; }.
	auto with_range_alias = [&](Stmt* loop) -> Stmt*
	{
		if (loop == nullptr || alias_init == nullptr)
			return loop;
		DeclarationStmt* declaration = make<DeclarationStmt>(StmtKind::Declaration, alias_init->location);
		declaration->declaration = alias_init;
		CompoundStmt* block = make<CompoundStmt>(StmtKind::Compound, start);
		Stmt** items = arena_.allocate_array<Stmt*>(2);
		items[0] = declaration;
		items[1] = loop;
		block->items = Slice<Stmt*>{items, 2};
		return block;
	};
	bool tentative = false;
	if (!c_source_ && statement_starts_declaration(tentative))
	{
		// for ( for-range-declaration : for-range-initializer ) (6.5.4).
		Tentative attempt(*this);
		ListFrame<DeclSpecifier> specifiers(specs_);
		SpecifierInfo info;
		const bool specified = parse_decl_specifier_seq(specifiers, info, true) && info.has_type;
		if (specified && at_structured_binding())
		{
			// for ( specifiers ref? [ names ] : range ): the object e is the
			// for-range-declaration's, and the names are declared first in
			// the body (C++17's 11.5), by a declaration naming e without its
			// initializer.
			TokenKind ref;
			const Identifier* hidden = nullptr;
			std::vector<Declarator*> names;
			if (parse_binding_names(ref, hidden, names) && accept(TokenKind::OP_COLON))
			{
				attempt.commit();
				RangeForStmt* stmt = make<RangeForStmt>(StmtKind::RangeFor, start);
				stmt->specifiers = specifiers.take(arena_);
				stmt->declarator = binding_declarator(hidden, ref, start);
				stmt->array_decomposition_by_value = ref == TokenKind::OP_COMMA;
				InitDeclarator object = InitDeclarator();
				object.declarator = binding_declarator(hidden, ref, start);
				object.initializer = nullptr;
				SimpleDecl* bindings = make<SimpleDecl>(DeclKind::Simple, start);
				bindings->specifiers = stmt->specifiers;
				bindings->attributes = nullptr;
				bindings->declarators = binding_declarators(names, info, object);
				bindings->decomposition = true;
				stmt->range = at(TokenKind::OP_LBRACE) ? parse_braced_init_list() : parse_expression();
				Stmt* body = stmt->range != nullptr && expect(TokenKind::OP_RPAREN) ? parse_statement() : nullptr;
				if (body != nullptr)
				{
					DeclarationStmt* declaration = make<DeclarationStmt>(StmtKind::Declaration, start);
					declaration->declaration = bindings;
					CompoundStmt* block = make<CompoundStmt>(StmtKind::Compound, start);
					Stmt** items = arena_.allocate_array<Stmt*>(2);
					items[0] = declaration;
					items[1] = body;
					block->items = Slice<Stmt*>{ items, 2 };
					stmt->body = block;
					result = stmt;
				}
				scopes_.set_current(saved);
				return with_range_alias(result);
			}
		}
		else if (specified)
		{
			Declarator* declarator = parse_declarator(DeclaratorMode::Named);
			if (declarator != nullptr && !c_source_ && accept(TokenKind::OP_COLON))
			{
				attempt.commit();
				RangeForStmt* stmt = make<RangeForStmt>(StmtKind::RangeFor, start);
				stmt->specifiers = specifiers.take(arena_);
				stmt->declarator = declarator;
				declare_declarator(declarator, info);
				stmt->range = at(TokenKind::OP_LBRACE) ? parse_braced_init_list() : parse_expression();
				if (stmt->range != nullptr && expect(TokenKind::OP_RPAREN))
				{
					stmt->body = parse_statement();
					if (stmt->body != nullptr)
						result = stmt;
				}
				scopes_.set_current(saved);
				return with_range_alias(result);
			}
		}
	}
	ForStmt* stmt = make<ForStmt>(StmtKind::For, start);
	stmt->init_declaration = alias_init;
	stmt->init_expression = nullptr;
	stmt->condition = nullptr;
	stmt->iteration = nullptr;
	bool parsed = true;
	// A for-init-statement with several readings (see
	// parse_declaration_or_expression_statement) precedes the loop in a
	// block, as 6.5.3p1's equivalent has it.
	Stmt* readings = nullptr;
	if (alias_init == nullptr && !accept(TokenKind::OP_SEMICOLON))
	{
		// Pre-C99 for has no block scope. Keep the C99 scope when its
		// declaration form is used as an extension.
		Stmt* init = c_before_c99_ ? parse_statement_reading(attributes, true)
								   : parse_declaration_or_expression_statement(attributes);
		if (init == nullptr)
			parsed = false;
		else if (init->kind == StmtKind::Declaration)
		{
			Decl* declaration = static_cast<DeclarationStmt*>(init)->declaration;
			if (c_before_c99_)
				require_c_extension(declaration->location, CEdition::C99, "a for-loop declaration requires C99");
			// In C a static assertion is a declaration and declares no
			// identifier (6.8.5p3). C++ requires a simple-declaration.
			if (declaration->kind != DeclKind::Simple && declaration->kind != DeclKind::Class &&
				declaration->kind != DeclKind::Enum && !(c_source_ && declaration->kind == DeclKind::StaticAssert))
			{
				fail();
				parsed = false;
			}
			stmt->init_declaration = declaration;
		}
		else if (init->kind == StmtKind::Ambiguous)
			readings = init;
		else
			stmt->init_expression = static_cast<ExpressionStmt*>(init)->expression;
	}
	if (parsed && !at(TokenKind::OP_SEMICOLON))
	{
		stmt->condition = make<Condition>();
		parsed = parse_condition(*stmt->condition);
	}
	parsed = parsed && expect(TokenKind::OP_SEMICOLON);
	if (parsed && !at(TokenKind::OP_RPAREN))
	{
		stmt->iteration = parse_expression();
		parsed = stmt->iteration != nullptr;
	}
	parsed = parsed && expect(TokenKind::OP_RPAREN);
	if (parsed)
	{
		stmt->body = parse_control_body();
		parsed = stmt->body != nullptr;
	}
	scopes_.set_current(saved);
	if (!parsed)
		return nullptr;
	if (readings == nullptr)
		return stmt;
	CompoundStmt* block = make<CompoundStmt>(StmtKind::Compound, start);
	Stmt** items = arena_.allocate_array<Stmt*>(2);
	items[0] = readings;
	items[1] = stmt;
	block->items = Slice<Stmt*>{ items, 2 };
	return block;
}

Stmt* Parser::parse_try()
{
	TryStmt* stmt = make<TryStmt>(StmtKind::Try, location());
	next();
	stmt->body = parse_compound_statement(true);
	if (stmt->body == nullptr)
		return nullptr;
	ListFrame<Handler> handlers(handlers_);
	if (!parse_handlers(handlers))
		return nullptr;
	stmt->handlers = handlers.take(arena_);
	return stmt;
}

bool Parser::parse_handler(Handler& handler)
{
	handler = Handler();
	if (!expect(TokenKind::KW_CATCH) || !expect(TokenKind::OP_LPAREN))
		return false;
	Scope* saved = scopes_.current();
	scopes_.push(ScopeKind::Block, nullptr);
	bool parsed = true;
	if (accept(TokenKind::OP_DOTS))
	{
		handler.exception.ellipsis = true;
	}
	else
	{
		ListFrame<DeclSpecifier> specifiers(specs_);
		SpecifierInfo info;
		parsed = parse_decl_specifier_seq(specifiers, info) && info.has_type;
		if (parsed)
		{
			handler.exception.specifiers = specifiers.take(arena_);
			Declarator* declarator = nullptr;
			{
				Tentative attempt(*this);
				declarator = parse_declarator(DeclaratorMode::Parameter);
				if (declarator != nullptr)
					attempt.commit();
			}
			if (declarator == nullptr)
				declarator = parse_declarator(DeclaratorMode::Abstract);
			parsed = declarator != nullptr;
			if (parsed && !declarator_is_empty(declarator))
			{
				handler.exception.declarator = declarator;
				declare_declarator(declarator, info);
			}
		}
		else
		{
			fail();
		}
	}
	parsed = parsed && expect(TokenKind::OP_RPAREN);
	if (parsed)
	{
		handler.body = parse_compound_statement(false);
		parsed = handler.body != nullptr;
	}
	scopes_.set_current(saved);
	return parsed;
}

} // namespace syntax
