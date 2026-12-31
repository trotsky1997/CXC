#include "syntax/parser.h"
#include "syntax/module_intent_document.h"

#include "lex/identifier_table.h"
#include "preprocess/preprocessor.h"

namespace syntax {

Parser::Parser(ParseTokenStream& tokens, IdentifierTable& identifiers, Arena& arena, bool hosted, bool cxx14,
	bool cxx17, bool c_source, bool lexical_hints, bool cxx20, bool cxx29, bool cxx23, bool cxx26)
	: ParserState(tokens, identifiers, arena, hosted, cxx14, cxx17, c_source, lexical_hints, cxx20, cxx29), cxx23_(cxx23 || cxx26 || cxx29), cxx26_(cxx26 || cxx29)
{}

void Parser::require_cxx_extension(
	uint32_t location, uint8_t edition, const char* message, bool suppressible_in_headers)
{
	if (source_positions_ != nullptr &&
		!source_positions_->allow_cxx_extension(location, edition, message, suppressible_in_headers))
		throw ParseError(location, message);
}

void Parser::require_c_extension(const ParseToken& token, CEdition edition, const char* message)
{
	if ((token.flags & kQuietSystemToken) == 0)
		require_c_extension(token.location, edition, message);
}

void Parser::require_c_extension(uint32_t location, CEdition edition, const char* message)
{
	if (!in_c_extension_ && source_positions_ != nullptr &&
		!source_positions_->allow_c_extension(location, edition, message))
		throw ParseError(location, message);
}

void Parser::require_gnu_c_extension(uint32_t location, const char* message)
{
	if (source_positions_ != nullptr && !source_positions_->allow_gnu_c_extension(location, message))
		throw ParseError(location, message);
}

void Parser::consume_c_extensions()
{
	do
		next();
	while (at_c_extension());
}

TranslationUnit* Parser::parse_translation_unit()
{
	char marker;
	stack_base_ = reinterpret_cast<uintptr_t>(&marker);
	ListFrame<Decl*> list(decls_);
	if (!parse_declaration_seq(list, false, DeclContext::Namespace))
		return nullptr;
	TranslationUnit* unit = make<TranslationUnit>();
	unit->declarations = list.take(arena_);
	unit->assembly_declarations = assembly_environment_;
	unit->has_inline_assembly = has_inline_assembly_;
	return unit;
}

bool Parser::parse_module_intent_document(ModuleIntentDocument& result, bool scan, bool provider,
                                          OrdinaryModuleSyntax* ordinary)
{
    result = {};
    if (c_source_ || !cxx20_) return fail();
    char marker;
    stack_base_ = reinterpret_cast<uintptr_t>(&marker);
    ModuleIntentDocument pending;
    if (ordinary) {
        // The selected runtime requires the actual compiler declarations.
        // They precede, and never belong to, the user's module fragments.
        while (!tok().is_end() && location() >= ordinary->builtin_begin && location() < ordinary->builtin_end) {
            auto* d=parse_declaration(DeclContext::Namespace);
            if (!d) return false;
            ordinary->prelude.push_back(d);
        }
    }
    auto first = inspect_native_module_intent(tokens_);
    bool global_fragment=false, private_fragment=false, ordinary_in_purview=false;
    std::size_t spelling_bytes=0;
    auto account_spelling=[&](const NativeModuleIntent& item){
        auto add=[&](std::size_t count){
            if(count>kModuleAstSpellingBudget-spelling_bytes)
                throw ParseError(item.location,"module AST metadata spelling budget exceeded");
            spelling_bytes+=count;
        };
        add(item.name.size());add(item.written_name.size());
        for(const auto& group:item.attributes) for(const auto& token:group)add(token.size());
    };
    auto check_entry=[&](uint32_t where){
        if(pending.order.size()>=kModuleAstEntryBudget)
            throw ParseError(where,"module AST entry budget exceeded");
    };
    auto append_declaration=[&](const Decl* decl, uint32_t at, WrittenExportForm form, WrittenModuleFragment part){
        pending.order.push_back({false,pending.declarations.size()});
        pending.declarations.push_back({decl, at, form, part});
    };
    auto can_export=[&] {
        return !private_fragment&&!pending.introducer.name.empty()&&pending.introducer.exported;
    };
    // A non-module consumer can include headers before its first
    // named import. Retain them in a separate pre-import namespace
    // view. The ordinary source checker verifies their actual origins.
    if (!scan && !ordinary && (!first || !first->complete_introducer)) return fail();
    if (first && first->kind=="global-module-fragment" && !first->exported) {
        global_fragment=true;
        pending.has_global_fragment=true;
        pending.global_fragment_location=first->location;
        for (uint32_t n=first->recognized_tokens; n; --n) next();
    }
    const auto fragment=[&]{
        return private_fragment ? WrittenModuleFragment::Private :
            ((global_fragment || (ordinary && pending.imports.empty())) &&
             pending.introducer.name.empty()) ? WrittenModuleFragment::Global :
            WrittenModuleFragment::Purview;
    };

    while (!tok().is_end())
    {
        failed_template_lists_.clear();
        angle_fences_.clear();
        const auto token = tok();
        const auto category = token.is_identifier()
            ? scopes_.lookup(token.identifier, false).category : NameCategory::None;
        const auto intent = native_module_introducer(token) &&
            category != NameCategory::Type && category != NameCategory::TypeTemplate
            ? inspect_native_module_intent(tokens_) : std::nullopt;
        if (intent && (intent->kind=="module-interface" || intent->kind=="module-implementation" ||
                               intent->kind=="module-partition")) {
            if (!intent->complete_introducer || !pending.introducer.name.empty() ||
                (!global_fragment && !pending.declarations.empty()) || !pending.imports.empty() ||
                intent->name.empty() || intent->name.front()==':') return fail();
            account_spelling(*intent);
            pending.introducer=*intent;
            ordinary_in_purview=false;
            for (uint32_t n=intent->recognized_tokens; n; --n) next();
            continue;
        }
        if (intent && intent->kind=="private-module-fragment") {
            if (private_fragment || intent->exported || pending.introducer.kind!="module-interface") return fail();
            private_fragment=true;
            pending.has_private_fragment=true;
            pending.private_fragment_location=intent->location;
            ordinary_in_purview=false;
            for (uint32_t n=intent->recognized_tokens; n; --n) next();
            continue;
        }
        if (intent && (intent->kind == "module-import" ||
                       intent->kind == "partition-import" ||
                       (!scan && intent->kind == "header-unit-import") ||
                       intent->kind == "standard-library-import"))
        {
            if(provider) throw ParseError(intent->location,"native module provider does not support imports (S18)");
            if (!intent->complete_introducer || (global_fragment && pending.introducer.name.empty()) ||
                (!pending.introducer.name.empty() && ordinary_in_purview) ||
                (intent->exported && !can_export()))
                throw ParseError(intent->location,"import or export is outside the permitted module prefix");
            auto dependency=*intent;
            dependency.fragment=ordinary&&!global_fragment?WrittenModuleFragment::Purview:fragment();
            if (dependency.kind=="partition-import") {
                if (pending.introducer.name.empty()) return fail();
                dependency.name=pending.introducer.name.substr(0,pending.introducer.name.find(':')) + dependency.name;
            } else if (dependency.kind!="header-unit-import" && dependency.name.find(':')!=std::string::npos) return fail();
            check_entry(intent->location);
            account_spelling(dependency);
            pending.order.push_back({true,pending.imports.size()});
            pending.imports.push_back(std::move(dependency));
            for (uint32_t n = intent->recognized_tokens; n; --n) next();
            continue;
        }
        if (scan && (!pending.imports.empty() || pending.introducer.kind=="module-implementation"))
        {
            // Dependency scanning precedes loading any imported declaration.
            // In a named module, imports precede ordinary declarations in
            // each purview. Their bodies may contain types known only after
            // those imports are resolved. Skip balanced ordinary tokens, but
            // continue with the dependency prefix of a private fragment.
            // An ordinary consumer has no named purview. Further imports
            // between its declarations must return to the same import parser.
            const bool consumer=pending.introducer.name.empty();
            const auto begin=tokens_.position();
            bool boundary=true;
            while (!tok().is_end()) {
                if (boundary && native_module_introducer(tok())) {
                    const auto late=inspect_native_module_intent(tokens_);
                    if(late && consumer) {
                        if(tokens_.position()==begin ||
                           (late->kind!="module-import" && late->kind!="standard-library-import"))
                            return fail();
                        break;
                    }
                    if(late && late->kind=="private-module-fragment") break;
                    if(late && late->kind!="export-block" && late->kind!="export-declaration") return fail();
                    if(!late && (tokens_.peek(1).is_identifier() ||
                       tokens_.peek(1).is(TokenKind::OP_COLON) || tokens_.peek(1).is(TokenKind::OP_LT) ||
                       (tokens_.peek(1).flags&kStringLiteral))) return fail();
                }
                if(at(TokenKind::OP_LPAREN)||at(TokenKind::OP_LSQUARE)||at(TokenKind::OP_LBRACE)) {
                    const bool brace=at(TokenKind::OP_LBRACE);
                    if(!skip_balanced())return false;
                    boundary=brace;
                } else {
                    if(at(TokenKind::OP_RPAREN)||at(TokenKind::OP_RSQUARE)||at(TokenKind::OP_RBRACE))return fail();
                    boundary=at(TokenKind::OP_SEMICOLON);
                    next();
                }
            }
            continue;
        }
        if(!pending.introducer.name.empty())ordinary_in_purview=true;
        if (intent && intent->kind == "export-block")
        {
            if(!can_export())throw ParseError(intent->location,"export requires module interface purview");
            next(); next(); // export {
            while(!at(TokenKind::OP_RBRACE)) {
                if(tok().is_end())return fail();
                check_entry(location());
                failed_template_lists_.clear();
                angle_fences_.clear();
                auto* decl=parse_declaration(DeclContext::Namespace);
                if(!decl)return false;
                append_declaration(decl,intent->location,WrittenExportForm::Block,fragment());
            }
            next();
            continue;
        }
        if (intent && intent->kind != "export-declaration") return fail();
        if (intent && !can_export())throw ParseError(intent->location,"export requires module interface purview");
        check_entry(location());
        if (intent) next(); // export before a genuine declaration
        Decl* decl = parse_declaration(DeclContext::Namespace);
        if (!decl) return false;
        append_declaration(decl, intent ? intent->location : 0,
            intent ? WrittenExportForm::Direct : WrittenExportForm::None,fragment());
    }
    if (global_fragment && pending.introducer.name.empty()) return fail();
    result = std::move(pending);
    return true;
}

bool Parser::parse_declaration_seq(ListFrame<Decl*>& list, bool until_brace, DeclContext context)
{
	for (;;)
	{
        if (!until_brace && !tentative_depth_)
            prefix_size_ = list.size();
		// Outside speculation no earlier position is revisited.
		if (tentative_depth_ == 0)
		{
			failed_template_lists_.clear();
			angle_fences_.clear();
		}
		if (until_brace && at(TokenKind::OP_RBRACE))
			return true;
		if (tok().is_end())
			return until_brace ? fail() : true;
		if (c_source_)
			tokens_.apply_c_float_pragmas(c_float_pragmas_);
		Decl* decl = parse_declaration(context);
		if (decl == nullptr)
			return false;
		list.push(decl);
	}
}

// ------------------------------------------------------ member function bodies

bool Parser::at_function_body_start(bool allow_ctor_initializer)
{
	return at(TokenKind::OP_LBRACE) || at(TokenKind::KW_TRY) || (allow_ctor_initializer && at(TokenKind::OP_COLON));
}

bool Parser::skip_function_body()
{
	const bool try_block = accept(TokenKind::KW_TRY);
	if (accept(TokenKind::OP_COLON))
	{
		// mem-initializers: a `{` right after a name or template-id starts a
		// braced initializer; after `)`, `}` or `...` it starts the body.
		bool after_name = false;
		for (;;)
		{
			if (tok().is_end())
				return fail();
			if (at(TokenKind::OP_LBRACE) && !after_name)
				break;
			if (at(TokenKind::OP_LPAREN) || at(TokenKind::OP_LSQUARE) || at(TokenKind::OP_LBRACE))
			{
				if (!skip_balanced())
					return false;
				after_name = false;
				continue;
			}
			after_name = at_identifier() || at(TokenKind::OP_GT);
			next();
		}
	}
	if (!at(TokenKind::OP_LBRACE) || !skip_balanced())
		return fail();
	if (!try_block)
		return true;
	if (!at(TokenKind::KW_CATCH))
		return fail();
	while (accept(TokenKind::KW_CATCH))
	{
		if (!at(TokenKind::OP_LPAREN) || !skip_balanced() || !at(TokenKind::OP_LBRACE) || !skip_balanced())
			return fail();
	}
	return true;
}

bool Parser::defer_function_body(FunctionBody& body, bool allow_ctor_initializer, Scope* scope)
{
	const uint32_t begin = tokens_.position();
	tokens_.retain();
	const bool skipped = skip_function_body();
	TokenRun run{ nullptr, 0, 0 };
	if (skipped)
		run = tokens_.capture(begin, tokens_.position(), runs_);
	tokens_.release();
	if (!skipped)
		return false;
	deferred_tokens_ += run.size;
	body.ctor_initializer = nullptr;
	body.body = nullptr;
	body.try_block = nullptr;
	deferred_.push_back(DeferredBody{ &body, run, scope, allow_ctor_initializer });
	return true;
}

bool Parser::parse_deferred_bodies(size_t first)
{
	// The outermost class is complete: each captured body is parsed once, in
	// its function's scope (bodies of local classes queue and finish at
	// their own class's end).
	for (size_t i = first; i < deferred_.size(); ++i)
	{
		const DeferredBody entry = deferred_[i];
		++deferred_count_;
		tokens_.push_run(entry.tokens);
		Scope* saved = scopes_.enter(entry.scope);
		const bool saved_angle = angle_;
		angle_ = false;
		bool parsed = parse_function_body(*entry.target, entry.allow_ctor_initializer);
		if (parsed && !tok().is_end())
			parsed = fail();
		angle_ = saved_angle;
		scopes_.set_current(saved);
		tokens_.pop_run();
		if (!parsed)
			return false;
	}
	deferred_.resize(first);
	return true;
}

void Parser::parse_deferred_lambdas(size_t first)
{
	// The outermost speculation has committed, so the lambda bodies it
	// skipped belong to the tree: each is parsed once, in source order, in
	// its scope and with only the names declared before it visible (later
	// name changes of the committed region are detached meanwhile). A body
	// that does not parse is a syntax error of the translation unit: every
	// alternative contained the same lambda.
	const size_t last = lambdas_.size();
	const uint32_t resume = tokens_.position();
	Scope* const scope = scopes_.current();
	Scope* const function_scope = function_scope_;
	Scope* const parameter_scope = parameter_scope_;
	Scope* const type_id_scope = type_id_scope_;
	const uint8_t type_id_record = type_id_record_;
	const bool angle = angle_;
	const bool pending_template = pending_template_;
	const uint8_t definite_type = definite_type_;
	const bool special_member_clause = special_member_clause_;
	const uint32_t base = lambdas_[first].log;
	std::vector<NameScopes::Change> later;
	scopes_.detach(base, later);
	size_t reattached = 0;
	// A body another reading of the statement already has is shared; the
	// statements of the bodies parsed here share their own.
	// (Both are in source order: the search resumes after the last match.)
	std::vector<std::pair<uint32_t, CompoundStmt*>>* const shared = shared_bodies_;
	shared_bodies_ = nullptr;
	size_t next_shared = 0;
	for (size_t i = first; i < last; ++i)
	{
		const DeferredLambda deferred = lambdas_[i];
		scopes_.reattach(later, reattached, deferred.log - base);
		reattached = deferred.log - base;
		size_t match = next_shared;
		while (shared != nullptr && match < shared->size() && (*shared)[match].first < deferred.begin)
			++match;
		if (shared != nullptr && match < shared->size() && (*shared)[match].first == deferred.begin)
		{
			deferred.lambda->body = (*shared)[match].second;
			next_shared = match + 1;
			continue;
		}
		SpeculationBoundary boundary(*this);
		++deferred_lambdas_;
		tokens_.rewind(deferred.begin);
		scopes_.set_current(deferred.scope);
		angle_ = false;
		pending_template_ = false;
		definite_type_ = deferred.definite_type;
		special_member_clause_ = deferred.special_member_clause;
		CompoundStmt* body = parse_lambda_body();
		if (body == nullptr || tokens_.position() != deferred.end)
			throw ParseError(error_location_, "syntax error");
		deferred.lambda->body = body;
		if (shared != nullptr)
			shared->push_back(std::make_pair(deferred.begin, body));
	}
	shared_bodies_ = shared;
	scopes_.reattach(later, reattached, later.size());
	lambdas_.resize(first);
	tokens_.rewind(resume);
	scopes_.set_current(scope);
	function_scope_ = function_scope;
	parameter_scope_ = parameter_scope;
	type_id_scope_ = type_id_scope;
	type_id_record_ = type_id_record;
	angle_ = angle;
	pending_template_ = pending_template;
	definite_type_ = definite_type;
	special_member_clause_ = special_member_clause;
}

bool Parser::parse_function_body(FunctionBody& body, bool allow_ctor_initializer)
{
	body.ctor_initializer = nullptr;
	body.try_block = nullptr;
	// The body's first call of a reserved builtin name no registry holds
	// (an enclosing body's is restored however the parse ends).
	struct ReservedCall
	{
		const Identifier*& current;
		const Identifier* saved;
		FunctionBody& body;
		~ReservedCall()
		{
			body.reserved_call = current;
			current = saved;
		}
	} reserved{ reserved_call_, reserved_call_, body };
	reserved_call_ = nullptr;
	const bool try_block = accept(TokenKind::KW_TRY);
	if (allow_ctor_initializer && at(TokenKind::OP_COLON))
	{
		body.ctor_initializer = parse_ctor_initializer();
		if (body.ctor_initializer == nullptr)
			return false;
	}
	const bool saved_template = pending_template_;
	pending_template_ = false;
	const FunctionBodySyntaxScope syntax_scope(function_body_syntax_);
	body.body = parse_compound_statement(true);
	pending_template_ = saved_template;
	if (body.body == nullptr)
		return false;
	body.body->function_body_syntax = function_body_syntax_;
	if (!try_block)
		return true;
	ListFrame<Handler> handlers(handlers_);
	if (!parse_handlers(handlers))
		return false;
	body.body->function_body_syntax = function_body_syntax_;
	body.try_block = make<TryStmt>(StmtKind::Try, body.body->location);
	body.try_block->body = body.body;
	body.try_block->handlers = handlers.take(arena_);
	return true;
}

bool Parser::parse_handlers(ListFrame<Handler>& handlers)
{
	if (!at(TokenKind::KW_CATCH))
		return fail();
	while (at(TokenKind::KW_CATCH))
	{
		Handler handler;
		if (!parse_handler(handler))
			return false;
		handlers.push(handler);
	}
	return true;
}

CtorInitializer* Parser::parse_ctor_initializer()
{
	CtorInitializer* initializer = make<CtorInitializer>();
	initializer->location = location();
	if (!expect(TokenKind::OP_COLON))
		return nullptr;
	ListFrame<MemInitializer> members(mem_inits_);
	do
	{
		MemInitializer member = MemInitializer();
		member.location = location();
		const uint32_t mentions = pack_mentions_;
		NameInfo info;
		if (at(TokenKind::KW_DECLTYPE))
		{
			NameComponent component = NameComponent();
			component.kind = NameComponentKind::Decltype;
			component.location = location();
			next();
			component.decltype_operand = parse_decltype_operand();
			if (component.decltype_operand == nullptr)
				return nullptr;
			member.name = make<Name>();
			member.name->global = false;
			member.name->typename_keyword = false;
			member.name->location = component.location;
			member.name->components = Slice<NameComponent>{ arena_.copy_array(&component, 1), 1 };
		}
		else
		{
			member.name = parse_name(NameMode::Type, info);
		}
		if (member.name == nullptr)
			return nullptr;
		if (at(TokenKind::OP_LBRACE))
		{
			member.braced = true;
			member.list = parse_braced_init_list();
			if (member.list == nullptr)
				return nullptr;
		}
		else
		{
			if (!expect(TokenKind::OP_LPAREN))
				return nullptr;
			ListFrame<Expr*> arguments(exprs_);
			if (!parse_expression_list(arguments, TokenKind::OP_RPAREN))
				return nullptr;
			member.arguments = arguments.take(arena_);
		}
		member.pack = accept(TokenKind::OP_DOTS);
		if (member.pack)
			pack_mentions_ = mentions;
		members.push(member);
	} while (accept(TokenKind::OP_COMMA));
	initializer->initializers = members.take(arena_);
	return initializer;
}

} // namespace syntax
