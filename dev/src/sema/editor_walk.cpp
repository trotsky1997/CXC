#include "sema/editor_walk.h"
#include "sema/semantic_graph.h"
#include "sema/expression_facts.h"

#include <vector>

namespace sema {
namespace {

struct Work
{
	enum class Kind : uint8_t { Decl, Stmt, Expr } kind;
	const void* node;
	bool escaping_noexcept;
	const Type* return_type;
};

class Walker
{
public:
	Walker(EditorWalkVisitor& visitor, uint32_t budget) : visitor_(visitor), remaining_(budget) {}

	EditorWalkResult unit(const syntax::TranslationUnit& unit)
	{
		for (uint32_t i = unit.declarations.size; i != 0; --i)
			push(Work::Kind::Decl, unit.declarations[i - 1], false);
		run();
        return {visited_,!truncated_&&stack_.empty()};
	}

private:
	void push(Work::Kind kind, const void* node, bool escaping, const Type* result)
	{
		if(node==nullptr)return;
        // The pending stack consumes the same finite budget as visited work.
        // Do not silently exhaust a report's pending capacity.
        if(stack_.size()>=remaining_){truncated_=true;return;}
        stack_.push_back(Work{kind,node,escaping,result});
	}
	void push(Work::Kind kind, const void* node, bool escaping)
	{
		push(kind, node, escaping, return_type_);
	}
	void expr(const syntax::Expr* node) { push(Work::Kind::Expr, node, escaping_noexcept_); }
    void expr_inert(const syntax::Expr* node) { push(Work::Kind::Expr, node, false); }
    void stmt(const syntax::Stmt* node) { push(Work::Kind::Stmt, node, escaping_noexcept_); }
    void decl(const syntax::Decl* node) { push(Work::Kind::Decl, node, escaping_noexcept_); }
    void function_body(const sema::Binding* binding, const syntax::Stmt* body, bool track_escape = true) {
        const auto* entity=binding ? binding->entity : nullptr;
        const auto* type=entity && entity->kind==EntityKind::Function ? entity->type : nullptr;
        if(type && type->kind!=TypeKind::Function) type=nullptr;
        const bool nonthrowing=track_escape && type && type->is_nothrow_function();
        push(Work::Kind::Stmt,body,nonthrowing,type ? type->element : nullptr);
    }
    void expected(const syntax::Expr* expression, const Type* type, EditorExpectedContext context)
    {
        // Parentheses preserve the surrounding semantic target. Record only
        // nodes actually present in the source-backed tree.
        for (unsigned depth=0; expression && type && depth<64; ++depth) {
            visitor_.contextual_type(*expression,*type,context);
            if(expression->kind!=syntax::ExprKind::Paren) break;
            expression=static_cast<const syntax::ParenExpr*>(expression)->inner;
        }
    }
	void binding(const sema::Binding* value, uint32_t location)
	{
		if (value != nullptr)
			visitor_.binding(*value, location);
	}
	void named_binding(const sema::Binding* value, const syntax::Name* name, uint32_t fallback)
	{
		if (!value) return;
		if (name && name->components.size && name->last().kind == syntax::NameComponentKind::Identifier &&
			name->last().identifier)
			visitor_.named_binding(*value, *name->last().identifier, name->last().location);
		else
			visitor_.binding(*value, fallback);
	}
	void run()
	{
		while (!stack_.empty() && remaining_ != 0)
		{
			const Work work = stack_.back();
			stack_.pop_back();
			--remaining_;++visited_;
			escaping_noexcept_ = work.escaping_noexcept;
			return_type_ = work.return_type;
			switch (work.kind)
			{
			case Work::Kind::Decl: declaration(*static_cast<const syntax::Decl*>(work.node)); break;
			case Work::Kind::Stmt: statement(*static_cast<const syntax::Stmt*>(work.node)); break;
			case Work::Kind::Expr: expression(*static_cast<const syntax::Expr*>(work.node)); break;
			}
		}
	}
	void initializer(const syntax::Initializer* init, const Type* target = nullptr)
	{
		if (init == nullptr) return;
		if (init->kind == syntax::InitializerKind::Parenthesized)
		{
			// A class constructor's arguments have their own selected parameter types.
			if (target && target->kind != TypeKind::Class && target->kind != TypeKind::Array &&
			    init->arguments.size == 1)
				expected(init->arguments[0],target,EditorExpectedContext::initializer);
			for (uint32_t i = init->arguments.size; i != 0; --i) expr(init->arguments[i - 1]);
		}
		else {
			expected(init->expression,target,EditorExpectedContext::initializer);
			expr(init->expression);
		}
	}
	void declaration(const syntax::Decl& d)
	{
		using namespace syntax;
		switch (d.kind)
		{
		case DeclKind::Namespace:
			for (uint32_t i = static_cast<const NamespaceDecl&>(d).declarations.size; i != 0; --i)
				decl(static_cast<const NamespaceDecl&>(d).declarations[i - 1]);
			break;
		case DeclKind::Linkage:
			for (uint32_t i = static_cast<const LinkageDecl&>(d).declarations.size; i != 0; --i)
				decl(static_cast<const LinkageDecl&>(d).declarations[i - 1]);
			break;
		case DeclKind::Template:
		case DeclKind::ConstrainedTemplate:
		{
			const auto& t = static_cast<const TemplateDecl&>(d);
			decl(t.declaration);
			if (const Expr* c = TemplateConstraint(t)) expr(c);
			break;
		}
		case DeclKind::Class:
		{
			const auto& spec = static_cast<const ClassDecl&>(d).specifier;
			if (spec.kind == DeclSpecKind::Class && spec.class_specifier != nullptr)
			{
				const auto& members = spec.class_specifier->members;
				for (uint32_t i = members.size; i != 0; --i) decl(members[i - 1]);
			}
			break;
		}
		case DeclKind::Simple:
		{
			const auto& s = static_cast<const SimpleDecl&>(d);
            bool deduced = false;
            for (const auto& spec : s.specifiers)
                if (spec.kind == DeclSpecKind::DecltypeAuto || spec.kind == DeclSpecKind::ConstrainedAuto ||
                    spec.kind == DeclSpecKind::CAutoType ||
                    (spec.kind == DeclSpecKind::Keyword && spec.keyword == TokenKind::KW_AUTO))
                    deduced = true;
			for (uint32_t i = s.declarators.size; i != 0; --i)
			{
				const auto& item = s.declarators[i - 1];
				named_binding(item.declared, NameOfDeclarator(item.declarator), d.location);
                if(deduced && item.declared && item.declarator && item.initializer)
                    visitor_.deduced_binding(*item.declared,item.declarator->location);
				initializer(item.initializer, !deduced && item.declared && !item.declared->dependent ? item.declared->type : nullptr);
			}
			for (const auto& spec : s.specifiers)
				if (spec.kind == DeclSpecKind::Class && spec.class_specifier != nullptr)
				{
					const auto& members = spec.class_specifier->members;
					for (uint32_t i = members.size; i != 0; --i) decl(members[i - 1]);
				}
			break;
		}
		case DeclKind::Alias:
		{
			const auto& alias = static_cast<const AliasDecl&>(d);
			if (alias.declared && alias.name)
				visitor_.named_binding(*alias.declared, *alias.name, alias.name_location);
			break;
		}
		case DeclKind::Function:
		{
			const auto& f = static_cast<const FunctionDecl&>(d);
			named_binding(f.declared, NameOfDeclarator(f.declarator), d.location);
			if (f.body.try_block != nullptr) function_body(f.declared, f.body.try_block, false);
			else function_body(f.declared,f.body.body);
			break;
		}
		case DeclKind::SpecialMember:
		{
			const auto& f = static_cast<const SpecialMemberDecl&>(d);
			named_binding(f.declared, f.name, d.location);
			initializer(f.initializer);
			if (f.body.try_block != nullptr) function_body(f.declared, f.body.try_block, false);
			else function_body(f.declared,f.body.body);
			break;
		}
		case DeclKind::StaticAssert: expr(static_cast<const StaticAssertDecl&>(d).condition); break;
		case DeclKind::Concept: expr(static_cast<const ConceptDecl&>(d).constraint); break;
		case DeclKind::Enum:
		{
			const auto* e = static_cast<const EnumDecl&>(d).enum_specifier;
			if (e != nullptr) for (uint32_t i = e->enumerators.size; i != 0; --i) expr(e->enumerators[i - 1].value);
			break;
		}
		default: break;
		}
	}
	void condition(const syntax::Condition& c)
	{
		if (c.declaration != nullptr)
		{
			named_binding(c.declaration->declared, syntax::NameOfDeclarator(c.declaration->declarator),
				c.declaration->declarator != nullptr ? c.declaration->declarator->location : 0);
			initializer(c.declaration->initializer);
		}
		else expr(c.expression);
	}
	void statement(const syntax::Stmt& s)
	{
		using namespace syntax;
		switch (s.kind)
		{
		case StmtKind::Compound:
			for (uint32_t i = static_cast<const CompoundStmt&>(s).items.size; i != 0; --i) stmt(static_cast<const CompoundStmt&>(s).items[i - 1]);
			break;
		case StmtKind::Expression:
		{
			const auto& statement = static_cast<const ExpressionStmt&>(s);
			visitor_.expression_statement(statement);
			expr(statement.expression);
			break;
		}
		case StmtKind::Declaration: decl(static_cast<const DeclarationStmt&>(s).declaration); break;
		case StmtKind::If:
		{
			const auto& x = static_cast<const IfStmt&>(s);
			stmt(x.else_branch); stmt(LiveThen(x) == nullptr ? nullptr : x.then_branch); condition(x.condition); break;
		}
		case StmtKind::Switch: case StmtKind::While:
			stmt(static_cast<const ConditionalLoopStmt&>(s).body); condition(static_cast<const ConditionalLoopStmt&>(s).condition); break;
		case StmtKind::Do:
			stmt(static_cast<const DoStmt&>(s).body); expr(static_cast<const DoStmt&>(s).condition); break;
		case StmtKind::For:
		{
			const auto& x = static_cast<const ForStmt&>(s);
			stmt(x.body); expr(x.iteration); if (x.condition != nullptr) condition(*x.condition);
			if (x.init_declaration != nullptr) decl(x.init_declaration); else expr(x.init_expression); break;
		}
		case StmtKind::RangeFor:
			stmt(static_cast<const RangeForStmt&>(s).body); expr(static_cast<const RangeForStmt&>(s).range); break;
		case StmtKind::Case:
			stmt(static_cast<const CaseStmt&>(s).body); if (static_cast<const CaseStmt&>(s).range_end != nullptr) expr(static_cast<const CaseStmt&>(s).range_end->expression); expr(static_cast<const CaseStmt&>(s).value); break;
		case StmtKind::Default: case StmtKind::Labeled: stmt(static_cast<const LabeledStmt&>(s).body); break;
		case StmtKind::Return: {const auto& value=static_cast<const ValueStmt&>(s);visitor_.return_statement(value);expected(value.value,return_type_,EditorExpectedContext::return_value);expr(value.value);break;}
		case StmtKind::Throw: if(escaping_noexcept_)visitor_.escaping_noexcept_throw(s.location); expr(static_cast<const ValueStmt&>(s).value); break;
		case StmtKind::Try:
		{
			const auto& t = static_cast<const TryStmt&>(s);
			for (uint32_t i = t.handlers.size; i != 0; --i) push(Work::Kind::Stmt,t.handlers[i - 1].body,false);
			push(Work::Kind::Stmt,t.body,false); break;
		}
		case StmtKind::Ambiguous: stmt(&static_cast<const AmbiguousStmt&>(s).reading()); break;
		default: break;
		}
	}
	void expression(const syntax::Expr& e)
	{
		using namespace syntax;
		visitor_.expression(e);
		// Children are pushed in reverse source order because the stack is LIFO.
		switch (e.kind)
		{
		case ExprKind::Paren: expr(static_cast<const ParenExpr&>(e).inner); break;
		case ExprKind::Binary: case ExprKind::Assign: { const auto& x=static_cast<const BinaryExpr&>(e); expr(x.right); expr(x.left); break; }
		case ExprKind::Conditional: { const auto& x=static_cast<const ConditionalExpr&>(e); expr(x.else_expr); expr(x.then_expr); expr(x.condition); break; }
		case ExprKind::Unary: case ExprKind::Postfix: expr(static_cast<const UnaryExpr&>(e).operand); break;
		case ExprKind::Call: {
            const auto& x=static_cast<const CallExpr&>(e);
            const auto* facts=e.facts;
            const auto* function=facts && (facts->flags & kDirectCall) && facts->entity &&
                facts->entity->kind==EntityKind::Function ? facts->entity->type : nullptr;
            if(function && function->kind==TypeKind::Function && !function->c_unprototyped() && function->params)
                for(uint32_t i=0;i<x.arguments.size && i<function->param_count;++i)
                    expected(x.arguments[i],function->params[i],EditorExpectedContext::call_argument);
            for(uint32_t i=x.arguments.size;i!=0;--i) expr(x.arguments[i-1]);
            expr(x.callee);
            break;
        }
		case ExprKind::Subscript: { const auto& x=static_cast<const SubscriptExpr&>(e);
			if (!x.extended_subscript) expr(x.index); else for (const auto* a:x.multi_arguments) expr(a);
			expr(x.base); break; }
		case ExprKind::Member: expr(static_cast<const MemberExpr&>(e).base); break;
		case ExprKind::Cast: expr(static_cast<const CastExpr&>(e).operand); break;
		case ExprKind::Sizeof: { const auto& x=static_cast<const SizeofExpr&>(e); expr_inert(x.operand); break; }
		case ExprKind::TypeTrait: { const auto& x=static_cast<const TypeTraitExpr&>(e); expr_inert(x.operand); break; }
		case ExprKind::New: { const auto& x=static_cast<const NewExpr&>(e); initializer(x.initializer); for(uint32_t i=x.placement.size;i!=0;--i) expr(x.placement[i-1]); break; }
		case ExprKind::Delete: expr(static_cast<const DeleteExpr&>(e).operand); break;
		case ExprKind::BracedInit: { const auto& x=static_cast<const BracedInitList&>(e); for(uint32_t i=x.elements.size;i!=0;--i) expr(x.elements[i-1]); break; }
		case ExprKind::FunctionalCast: { const auto& x=static_cast<const FunctionalCastExpr&>(e); if(x.braced) expr(x.braced); for(uint32_t i=x.arguments.size;i!=0;--i) expr(x.arguments[i-1]); break; }
		case ExprKind::PackExpansion: expr(static_cast<const PackExpansionExpr&>(e).pattern); break;
		case ExprKind::Throw: if(escaping_noexcept_)visitor_.escaping_noexcept_throw(e.location); expr(static_cast<const ThrowExpr&>(e).operand); break;
		case ExprKind::Statement: stmt(static_cast<const StatementExpr&>(e).body); break;
		case ExprKind::Lambda: { const auto& x=static_cast<const LambdaExpr&>(e); push(Work::Kind::Stmt,x.body,false,nullptr); for(uint32_t i=x.captures.size;i!=0;--i) initializer(x.captures[i-1].initializer); expr_inert(x.noexcept_operand); break; }
		case ExprKind::Selection: { escaping_noexcept_=false; const auto& x=static_cast<const SelectionExpr&>(e); if(x.selection==SelectionKind::Choose) { const auto& c=static_cast<const ChooseExpr&>(x); expr(c.else_expr); expr(c.then_expr); } else { const auto& g=static_cast<const GenericExpr&>(x); for(uint32_t i=g.associations.size;i!=0;--i) expr(g.associations[i-1].expression); } expr(x.control); break; }
		case ExprKind::Fold: { const auto& x=static_cast<const FoldExpr&>(e); expr(x.init); expr(x.pattern); break; }
		case ExprKind::Coroutine: expr(static_cast<const CoroutineExpr&>(e).operand); break;
		default: break;
		}
	}
	EditorWalkVisitor& visitor_;
	bool escaping_noexcept_ = false;
	const Type* return_type_ = nullptr;
	uint32_t remaining_,visited_=0;
    bool truncated_=false;
	std::vector<Work> stack_;
};
} // namespace

EditorWalkResult WalkEditorFacts(const syntax::TranslationUnit& unit, EditorWalkVisitor& visitor, EditorWalkOptions options)
{
	return Walker(visitor, options.node_budget).unit(unit);
}

} // namespace sema
