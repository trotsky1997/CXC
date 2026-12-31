// SPDX-License-Identifier: Apache-2.0
// A closed, uncalled significand expansion. Check the source template
// and both instantiated bodies. These checks grant no right to execute
// an expansion, access a caller's buffer or rely on runtime input ranges.
    struct Expansion {
        const FunctionEntity* primary=nullptr;
        const FunctionEntity* roots[2]{};
        const FunctionEntity* instances[2]{};
        const FunctionEntity* trim[2]{};
        const FunctionEntity* trap=nullptr;
        const Type* word=nullptr;
        const Type* wide=nullptr;
        const Identifier* word_name=nullptr;
        const Identifier* wide_name=nullptr;
        const Identifier* trap_name=nullptr;
        unsigned keys=0;
    } expansion_;
    // The two loop indices and the two scalar temporaries called
    // "value" in the library have distinct identities and disjoint scopes.
    enum class Part {
        Output, Mantissa, Exponent, High, Shift, Radix, Limbs, Used,
        Upper, Lower, Decimals, Factor, Carry, Forward, Product,
        Length, Reverse, Chunk, Divisor, Value, Decimal, Magnitude, Sample, Close, Limit, Even,
        RoundUp, Alternative, Raised, CopyIndex, Inside, Slots,
        Capacity, Text, Count, Point, SampleText, SampleCount, SamplePoint, PostInc, PostDec, PreInc, Negate, Not,
        Select, ToWord, ToWide, ToChar, ToBool, Index, BitOne, ByteSize, Raw, Complement,
        Fraction, Bias, Implicit, Sign, Infinity, MagnitudeCall, BinaryExponent, ToInt
    };
    struct ExpansionFrame {
        const FunctionEntity* f;
        const ClassEntity* buffer;
        const ClassEntity* sample;
        const Entity* slot[unsigned(Part::Slots)]{};
        const Identifier* capacity;
        uint64_t bound;
        unsigned index;
        bool typed=false;
        bool concrete() const {return typed||bound!=0;}
        const Entity* get(Part p) const {return slot[unsigned(p)];}
    };
    struct ExpansionTerm {
        enum Kind { Name, Operation, Literal } kind;
        Part part{};
        TokenKind op{};
        const char* text=nullptr;
        ExpansionTerm(Part p):kind(Name),part(p) {}
        ExpansionTerm(TokenKind k):kind(Operation),op(k) {}
        ExpansionTerm(const char* s):kind(Literal),text(s) {}
    };
    bool expansion_value(const Expr* e,bool typed) {
        if(!e||!step(e->location)||e->explicit_c_extension||e->adl_only)return false;
        const auto* x=e->facts;
        if(!x)return !typed;
        if(!x->type||!checked_type(x->type)||
           (x->flags&~uint32_t(kNullLiteral|kFolded|kStaticConstant|kImplicit|kDependentUse|kValueDependentUse)))
            return false;
        const auto* c=x->conversion;
        return !c||(c->form==ConversionForm::Standard&&!c->constructor&&!c->argument&&!c->after&&!c->ambiguous);
    }
    bool expansion_field(const ExpansionFrame& env,const Expr* e,unsigned field,bool sample=false) {
        if(!e||e->kind!=ExprKind::Member||field>=3||!decimal_.fields[field])return false;
        const auto& m=static_cast<const MemberExpr&>(*e);
        if(m.op!=TokenKind::OP_DOT||!writer_id(m.base,env.get(sample?Part::Sample:Part::Output),env.concrete())||
           !expected_param_name(m.member,decimal_.fields[field]->name))return false;
        if(!env.concrete())return !e->facts;
        const auto* layout=decimal_layout(sample?env.sample:env.buffer);
        if(!layout||!e->facts||e->facts->entity!=layout->fields[field]||
           e->facts->category!=ValueCategory::LValue||!m.base->facts->type||!e->facts->type)return false;
        const auto* seen=e->facts->type;
        const auto* stored=layout->fields[field]->type;
        const auto cv=m.base->facts->type->cv;
        if(!cv)return same_type(seen,stored);
        if(cv!=kConst||ClassOf(m.base->facts->type)!=(sample?env.sample:env.buffer))return false;
        // Array qualification is represented on its elements.
        if(!field)return seen->kind==TypeKind::Array&&stored->kind==TypeKind::Array&&
            !seen->cv&&seen->bound==stored->bound&&seen->element&&seen->element->cv==kConst&&
            same_type(seen->element->unqualified,stored->element);
        return seen->cv==kConst&&same_type(seen->unqualified,stored);
    }
    // The fixed rules below consume one expression per preorder subtree.
    // Both operand order and the precise cast, update and assignment
    // operators matter. No tokens are reparsed or expressions evaluated.
    bool expansion_term(const ExpansionFrame& env,const Expr* e,
                        const ExpansionTerm*& next,const ExpansionTerm* end) {
        using K=TokenKind;using P=Part;
        e=bare(e);
        if(next==end||!expansion_value(e,env.concrete()))return false;
        const auto& node=*next++;
        if(node.kind==ExpansionTerm::Literal)return expected_literal(e,node.text);
        if(node.kind==ExpansionTerm::Operation) {
            const auto k=node.op;
            const bool write=k==K::OP_ASS||k==K::OP_PLUSASS||k==K::OP_MINUSASS||k==K::OP_STARASS||
                k==K::OP_DIVASS||k==K::OP_MODASS||k==K::OP_RSHIFTASS;
            const auto* x=expected_binary(e,k,write?ExprKind::Assign:ExprKind::Binary);
            return x&&(!e->facts||!e->facts->entity)&&
                expansion_term(env,x->left,next,end)&&expansion_term(env,x->right,next,end);
        }
        const auto p=node.part;
        // Non-dependent pieces may already have resolved bindings in
        // the primary. A recorded entity must always match the local.
        if(unsigned(p)<unsigned(P::Slots))return writer_id(e,env.get(p),env.concrete()||e->facts);
        if(p>=P::BitOne)return binary_term(env,e,p,next,end);
        if(p==P::Capacity) {
            if(!unqualified_id(e,env.capacity))return false;
            if(!env.concrete())return true;
            return e->facts&&e->facts->value==env.bound&&wide_unsigned(e->facts->type);
        }
        if(p==P::Text||p==P::Count||p==P::Point)
            return expansion_field(env,e,unsigned(p)-unsigned(P::Text));
        if(p==P::SampleText||p==P::SampleCount||p==P::SamplePoint)
            return expansion_field(env,e,unsigned(p)-unsigned(P::SampleText),true);
        if(p==P::Select) {
            if(e->kind!=ExprKind::Conditional)return false;
            const auto& q=static_cast<const ConditionalExpr&>(*e);
            return expansion_term(env,q.condition,next,end)&&expansion_term(env,q.then_expr,next,end)&&
                expansion_term(env,q.else_expr,next,end);
        }
        if(p==P::Index) {
            if(e->kind!=ExprKind::Subscript)return false;
            const auto& x=static_cast<const SubscriptExpr&>(*e);
            return !x.extended_subscript&&x.multi_arguments.empty()&&
                expansion_term(env,x.base,next,end)&&expansion_term(env,x.index,next,end);
        }
        if(p==P::ToWord||p==P::ToWide||p==P::ToChar||p==P::ToBool) {
            if(e->kind!=ExprKind::FunctionalCast)return false;
            const auto& x=static_cast<const FunctionalCastExpr&>(*e);
            if(x.compound_type||x.compound_storage||x.list()||x.arguments.size!=1||x.type.size!=1)return false;
            if(p==P::ToChar||p==P::ToBool) {
                if(!search_word(x.type[0],p==P::ToChar?K::KW_CHAR:K::KW_BOOL))return false;
            }else {
                const bool narrow=p==P::ToWord;
                if(!view_named(x.type[0],narrow?expansion_.word_name:expansion_.wide_name)||
                   (env.concrete()&&!same_type(e->facts->type,narrow?expansion_.word:expansion_.wide)))return false;
            }
            return expansion_term(env,x.arguments[0],next,end);
        }
        if(e->kind!=(p==P::PostInc||p==P::PostDec?ExprKind::Postfix:ExprKind::Unary))return false;
        const auto& x=static_cast<const UnaryExpr&>(*e);
        const auto k=p==P::Negate?K::OP_MINUS:p==P::Not?K::OP_LNOT:p==P::PostDec?K::OP_DEC:K::OP_INC;
        return !x.alternative&&x.op==k&&expansion_term(env,x.operand,next,end);
    }
    bool expansion_expr(const ExpansionFrame& env,const Expr* e,std::initializer_list<ExpansionTerm> terms) {
        const auto* next=terms.begin();
        return expansion_term(env,e,next,terms.end())&&next==terms.end();
    }

    using ExpansionRule=std::initializer_list<ExpansionTerm>;
    static const CompoundItems* expansion_block(const Stmt* s,unsigned count) {
        if(!s||s->kind!=StmtKind::Compound||s->selection_init||s->c_float_settings)return nullptr;
        const auto& items=static_cast<const CompoundStmt&>(*s).items;
        return items.size==count?&items:nullptr;
    }
    const IfStmt* expansion_if(const ExpansionFrame& env,const Stmt* s,ExpansionRule rule,bool paired=false) {
        if(!s||s->kind!=StmtKind::If)return nullptr;
        const auto& x=static_cast<const IfStmt&>(*s);
        return x.then_branch&&bool(x.else_branch)==paired&&!x.is_constexpr&&!x.constexpr_value&&
            x.consteval_kind==IfStmt::Consteval::None&&!x.condition.declaration&&
            expansion_expr(env,x.condition.expression,rule)?&x:nullptr;
    }
    const Stmt* expansion_while(const ExpansionFrame& env,const Stmt* s,ExpansionRule rule) {
        if(!s||s->kind!=StmtKind::While)return nullptr;
        const auto& x=static_cast<const ConditionalLoopStmt&>(*s);
        return !x.condition.declaration&&expansion_expr(env,x.condition.expression,rule)?x.body:nullptr;
    }
    bool expansion_local(ExpansionFrame& env,const Decl* decl,Part local,ExpansionRule init) {
        using K=TokenKind;using P=Part;
        if(!decl||decl->kind!=DeclKind::Simple||env.get(local))return false;
        const auto& d=static_cast<const SimpleDecl&>(*decl);
        const bool two=local==P::Chunk||local==P::Divisor;
        const bool wide=local==P::Upper||local==P::Lower||local==P::Carry||local==P::Product;
        const bool word=local==P::Radix||local==P::Limbs||local==P::Factor||two;
        const bool immutable=local==P::Radix||local==P::Upper||local==P::Lower||local==P::Decimals;
        if(d.attributes||d.decomposition||d.declarators.size!=(two?2u:1u)||d.specifiers.size!=1u+immutable||
           (immutable&&!search_word(d.specifiers[0],local==P::Radix?K::KW_CONSTEXPR:K::KW_CONST)))return false;
        const auto& type=d.specifiers[unsigned(immutable)];
        if(word||wide) {
            if(!view_named(type,wide?expansion_.wide_name:expansion_.word_name))return false;
        }else if(!search_word(type,K::KW_INT))return false;
        const auto& x=d.declarators[unsigned(local==P::Divisor)];
        const auto* b=x.declared;
        const auto* scope=b?b->declared_in:nullptr;
        const auto* slot=scope&&b->name?graph_.names.find(scope,b->name):nullptr;
        if(!scope||!slot||slot->value!=b||slot->type||scope->kind!=ScopeKind::Block||
           !enclosing_scope(env.f->scope,scope)||b->kind!=BindingKind::Variable||!b->entity||
           b->entity->kind!=EntityKind::Variable||b->entity->owner!=scope||b->entity->name!=b->name||
           !automatic(b->entity)||!same_type(b->type,b->entity->type)||!checked_type(b->type)||
           !probe_name(x.declarator,b,scope,local==P::Limbs)||scope->directives)return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(v->alignment_request||v->is_constexpr!=(local==P::Radix)||v->constructor||
           v->asm_gpr||graph_.asm_label(v)||graph_.symbol_attributes(v))return false;
        const auto* a=x.initializer;
        if(local==P::Limbs) {
            const auto& suffix=x.declarator->suffixes[0];
            if(suffix.kind!=DeclaratorSuffixKind::Array||suffix.array_cv||suffix.array_star||suffix.array_static||
               !expansion_expr(env,suffix.bound,{K::OP_DIV,P::Capacity,"9"})||
               b->type->kind!=TypeKind::Array||!same_type(b->type->element,expansion_.word)||
               (env.concrete()&&b->type->bound!=env.bound/9)||!a||a->kind!=InitializerKind::Braced||
               !a->expression||a->expression->kind!=ExprKind::BracedInit||
               !static_cast<const BracedInitList*>(a->expression)->elements.empty())return false;
        }else {
            if(b->type->cv!=unsigned(immutable? kConst:0)||
               (word||wide?!same_type(b->type->unqualified,wide?expansion_.wide:expansion_.word):!int32(b->type)))return false;
            if(local==P::Factor) {
                if(a)return false;
            }else if(!a||a->kind!=InitializerKind::Assign||!a->arguments.empty()||a->array_copy||
                     !expansion_expr(env,a->expression,init))return false;
        }
        env.slot[unsigned(local)]=v;
        return true;
    }
    const CompoundItems* expansion_for(ExpansionFrame& env,const Stmt* s,bool forward) {
        using K=TokenKind;using P=Part;
        if(!s||s->kind!=StmtKind::For)return nullptr;
        const auto& loop=static_cast<const ForStmt&>(*s);
        if(loop.init_expression||!loop.condition||loop.condition->declaration)return nullptr;
        const auto* condition=loop.condition->expression;
        if(forward) {
            if(!expansion_local(env,loop.init_declaration,P::Forward,{"0"})||
               !expansion_expr(env,condition,{K::OP_LT,P::Forward,P::Used})||
               !expansion_expr(env,loop.iteration,{P::PreInc,P::Forward}))return nullptr;
        }else if(loop.iteration||!expansion_local(env,loop.init_declaration,P::Reverse,{P::Used})||
                 !expansion_expr(env,condition,{P::PostDec,P::Reverse}))return nullptr;
        return expansion_block(loop.body,3);
    }

    // Remove powers of two before conversion, split a possible 66-bit
    // significand at the checked word boundary and reduce to base 10^9.
    bool expansion_seed(ExpansionFrame& env,const CompoundItems& b) {
        using K=TokenKind;using P=Part;
        const auto* assertion=slot_declaration(b[0]);
        if(!assertion||assertion->kind!=DeclKind::StaticAssert)return false;
        const auto& a=static_cast<const StaticAssertDecl&>(*assertion);
        if(a.has_message||a.user_defined_message||!expansion_expr(env,a.condition,
               {K::OP_LOR,K::OP_EQ,P::Capacity,"792",K::OP_EQ,P::Capacity,"11520"}))return false;
        const auto* empty=expansion_if(env,b[1],{K::OP_LAND,P::Not,P::Mantissa,P::Not,P::High});
        if(!empty||empty->then_branch->kind!=StmtKind::Return||inert_return(empty->then_branch))return false;
        const auto* shift=expansion_if(env,b[2],{K::OP_LAND,K::OP_LT,P::Exponent,"0",P::Not,P::High});
        const auto* norm=shift?expansion_block(shift->then_branch,3):nullptr;
        if(!norm||!expansion_local(env,slot_declaration((*norm)[0]),P::Shift,{"0"}))return false;
        const auto* loop=expansion_while(env,(*norm)[1],
            {K::OP_LAND,K::OP_LT,P::Shift,P::Negate,P::Exponent,K::OP_EQ,K::OP_AMP,P::Mantissa,"1","0"});
        const auto* step=expansion_block(loop,2);
        if(!step||!expansion_expr(env,bit_stmt((*step)[0]),{K::OP_RSHIFTASS,P::Mantissa,"1"})||
           !expansion_expr(env,bit_stmt((*step)[1]),{P::PreInc,P::Shift})||
           !expansion_expr(env,bit_stmt((*norm)[2]),{K::OP_PLUSASS,P::Exponent,P::Shift}))return false;
        if(!expansion_local(env,slot_declaration(b[3]),P::Radix,{"1000000000"})||
           !expansion_local(env,slot_declaration(b[4]),P::Limbs,{})||
           !expansion_local(env,slot_declaration(b[5]),P::Used,{"0"}))return false;
        const auto* extra=expansion_if(env,b[6],{P::High});
        const auto* words=extra?expansion_block(extra->then_branch,5):nullptr;
        if(!words)return false;
        const auto* guard=expansion_if(env,(*words)[0],
            {K::OP_LOR,K::OP_NE,P::Capacity,"11520",K::OP_GT,P::High,"3"});
        if(!guard)return false;
        const auto* abort=bit_stmt(guard->then_branch);
        const auto* target=writer_selected(abort);
        const auto* trap=writer_call(abort,0,target);
        if(!env.concrete()) {
            const auto* n=trap?expected_id(trap->callee):nullptr;
            if(!plain_name(n)||n->qualified())return false;
            expansion_.trap_name=n->last().identifier;
        }
        if(!trap||trap->callee->kind!=ExprKind::Id||!unqualified_id(trap->callee,expansion_.trap_name))return false;
        if(env.concrete()) {
            if(!target||target->builtin!=BuiltinFunction::Trap||target->name!=expansion_.trap_name||
               (expansion_.trap&&target!=expansion_.trap)||trap->callee->facts->entity!=target)return false;
            expansion_.trap=target;
        }
        if(!expansion_local(env,slot_declaration((*words)[1]),P::Upper,
            {K::OP_BOR,K::OP_LSHIFT,P::ToWide,P::High,"32",K::OP_RSHIFT,P::Mantissa,"32"})||
           !expansion_local(env,slot_declaration((*words)[2]),P::Lower,
            {K::OP_BOR,K::OP_LSHIFT,K::OP_MOD,P::Upper,P::Radix,"32",P::ToWord,P::Mantissa})||
           !expansion_expr(env,bit_stmt((*words)[3]),{K::OP_ASS,P::Index,P::Limbs,P::PostInc,P::Used,
                P::ToWord,K::OP_MOD,P::Lower,P::Radix})||
           !expansion_expr(env,bit_stmt((*words)[4]),{K::OP_ASS,P::Mantissa,K::OP_PLUS,
                K::OP_LSHIFT,K::OP_DIV,P::Upper,P::Radix,"32",K::OP_DIV,P::Lower,P::Radix}))return false;
        const auto* peel=expansion_block(expansion_while(env,b[7],{P::Mantissa}),2);
        return peel&&expansion_expr(env,bit_stmt((*peel)[0]),
                   {K::OP_ASS,P::Index,P::Limbs,P::PostInc,P::Used,P::ToWord,K::OP_MOD,P::Mantissa,P::Radix})&&
               expansion_expr(env,bit_stmt((*peel)[1]),{K::OP_DIVASS,P::Mantissa,P::Radix});
    }

    bool expansion_scale(ExpansionFrame& env,const CompoundItems& b) {
        using K=TokenKind;using P=Part;
        if(!expansion_local(env,slot_declaration(b[8]),P::Decimals,
            {P::Select,K::OP_LT,P::Exponent,"0",P::Negate,P::Exponent,"0"}))return false;
        const auto* loop=expansion_block(expansion_while(env,b[9],{P::Exponent}),5);
        if(!loop||!expansion_local(env,slot_declaration((*loop)[0]),P::Factor,{}))return false;
        const auto* large=expansion_if(env,(*loop)[1],{K::OP_GE,P::Exponent,"29"},true);
        const auto* small=large?expansion_if(env,large->else_branch,{K::OP_GT,P::Exponent,"0"},true):nullptr;
        const auto* bulk=small?expansion_if(env,small->else_branch,
            {K::OP_LE,P::Exponent,P::Negate,"12"},true):nullptr;
        if(!bulk)return false;
        const auto* a=expansion_block(large->then_branch,2);
        const auto* u=expansion_block(small->then_branch,2);
        const auto* v=expansion_block(bulk->then_branch,2);
        const auto* rem=expansion_block(bulk->else_branch,2);
        if(!a||!u||!v||!rem||
           !expansion_expr(env,bit_stmt((*a)[0]),{K::OP_ASS,P::Factor,K::OP_LSHIFT,"1u","29"})||
           !expansion_expr(env,bit_stmt((*a)[1]),{K::OP_MINUSASS,P::Exponent,"29"})||
           !expansion_expr(env,bit_stmt((*u)[0]),{K::OP_ASS,P::Factor,K::OP_LSHIFT,"1u",P::Exponent})||
           !expansion_expr(env,bit_stmt((*u)[1]),{K::OP_ASS,P::Exponent,"0"})||
           !expansion_expr(env,bit_stmt((*v)[0]),{K::OP_ASS,P::Factor,"244140625"})||
           !expansion_expr(env,bit_stmt((*v)[1]),{K::OP_PLUSASS,P::Exponent,"12"})||
           !expansion_expr(env,bit_stmt((*rem)[0]),{K::OP_ASS,P::Factor,"1"}))return false;
        const auto* powers=expansion_block(expansion_while(env,(*rem)[1],{K::OP_LT,P::Exponent,"0"}),2);
        if(!powers||!expansion_expr(env,bit_stmt((*powers)[0]),{K::OP_STARASS,P::Factor,"5"})||
           !expansion_expr(env,bit_stmt((*powers)[1]),{P::PreInc,P::Exponent})||
           !expansion_local(env,slot_declaration((*loop)[2]),P::Carry,{"0"}))return false;
        const auto* limbs=expansion_for(env,(*loop)[3],true);
        if(!limbs||!expansion_local(env,slot_declaration((*limbs)[0]),P::Product,
            {K::OP_PLUS,K::OP_STAR,P::ToWide,P::Index,P::Limbs,P::Forward,P::Factor,P::Carry})||
           !expansion_expr(env,bit_stmt((*limbs)[1]),
            {K::OP_ASS,P::Index,P::Limbs,P::Forward,P::ToWord,K::OP_MOD,P::Product,P::Radix})||
           !expansion_expr(env,bit_stmt((*limbs)[2]),{K::OP_ASS,P::Carry,K::OP_DIV,P::Product,P::Radix}))return false;
        const auto* last=expansion_if(env,(*loop)[4],{P::Carry});
        return last&&expansion_expr(env,bit_stmt(last->then_branch),
            {K::OP_ASS,P::Index,P::Limbs,P::PostInc,P::Used,P::ToWord,P::Carry});
    }
    bool expansion_digits(ExpansionFrame& env,const CompoundItems& b) {
        using K=TokenKind;using P=Part;
        if(!expansion_local(env,slot_declaration(b[10]),P::Length,{"0"}))return false;
        const auto* loop=expansion_for(env,b[11],false);
        if(!loop||!expansion_local(env,slot_declaration((*loop)[0]),P::Chunk,{P::Index,P::Limbs,P::Reverse})||
           !expansion_local(env,slot_declaration((*loop)[0]),P::Divisor,{"100000000"}))return false;
        const auto* first=expansion_if(env,(*loop)[1],{P::Not,P::Length});
        const auto* trim=first?expansion_while(env,first->then_branch,{K::OP_LT,P::Chunk,P::Divisor}):nullptr;
        const auto* chars=expansion_block(expansion_while(env,(*loop)[2],{P::Divisor}),3);
        if(!trim||!chars||!expansion_expr(env,bit_stmt(trim),{K::OP_DIVASS,P::Divisor,"10"})||
           !expansion_expr(env,bit_stmt((*chars)[0]),{K::OP_ASS,P::Index,P::Text,P::PostInc,P::Length,
                P::ToChar,K::OP_PLUS,"'0'",K::OP_DIV,P::Chunk,P::Divisor})||
           !expansion_expr(env,bit_stmt((*chars)[1]),{K::OP_MODASS,P::Chunk,P::Divisor})||
           !expansion_expr(env,bit_stmt((*chars)[2]),{K::OP_DIVASS,P::Divisor,"10"})||
           !expansion_expr(env,bit_stmt(b[12]),{K::OP_ASS,P::Count,P::Length})||
           !expansion_expr(env,bit_stmt(b[13]),{K::OP_ASS,P::Point,K::OP_MINUS,P::Length,P::Decimals}))return false;
        const auto* call=bit_stmt(b[14]);
        const auto* target=writer_selected(call);
        const auto* end=writer_call(call,0,target);
        if(!end||end->callee->kind!=ExprKind::Member||env.concrete()!=bool(target))return false;
        const auto& m=static_cast<const MemberExpr&>(*end->callee);
        if(!decimal_.methods[0]||!expected_param_name(m.member,decimal_.methods[0]->name)||m.op!=K::OP_DOT||
           !writer_id(m.base,env.get(P::Output),env.concrete()))return false;
        if(env.concrete()) {
            const auto* layout=decimal_layout(env.buffer);
            if(!layout||target!=layout->methods[0]||m.facts->entity!=target||!decimal_trim(env.f,target))return false;
            expansion_.trim[env.index]=target;
        }
        return true;
    }

    bool expansion_header(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner,
                          TokenKind result=TokenKind::KW_VOID,bool observed=false) {
        if(!f||!tag_mode(owner)||f->owner!=owner||!f->name||owner->directives||d.attributes||d.specifiers.size!=2||
           !search_word(d.specifiers[0],TokenKind::KW_CONSTEXPR)||
           !search_word(d.specifiers[1],result)||!probe_name(d.declarator,d.declared,owner,true)||
           f->definition_location!=d.location+1||f->body!=&d.body||f->definition_demanded||
           (!observed&&(f->demand_node||f->odr_use_observations))||f->instantiated||f->primary||f->instantiation!=FactState::NotStarted||
           f->constraint_predicate||PatternOf(f)||ArgumentsOf(f)||!f->scope)return false;
        const auto& clause=d.declarator->suffixes[0];
        const auto* e=graph_.names.find(owner,f->name);
        return clause.kind==DeclaratorSuffixKind::Function&&clause.qualifiers.empty()&&clause.parameters==f->parameters&&
            e&&e->value==d.declared&&e->functions&&!e->functions->next&&e->functions->binding==d.declared;
    }
    bool decimal_signature(const FunctionEntity* f,unsigned statements) {
        return !(!f->defined||!f->is_inline||!f->is_constexpr||f->is_consteval||f->nothrow||f->noexcept_pending||
           f->is_static||f->is_operator||f->member||f->is_virtual||f->internal_linkage||f->c_linkage||
           f->overloadable||f->unavailable||f->always_inline||f->gnu_inline||f->used||f->contracts||
           f->deleted||f->noreturn||f->explicit_specialization||f->extern_instantiation||f->exception_spec||
           f->explicit_instantiation||!explicit_abi_supported(f)||!f->body||!f->body->body||f->body->reserved_call||
           f->body->try_block||f->body->ctor_initializer||f->body->body->items.size!=statements||
           !f->scope||f->scope->entity!=f||f->scope->kind!=ScopeKind::Function||f->scope->directives);
    }
    bool expansion_signature(ExpansionFrame& env,bool root) {
        using K=TokenKind;
        const auto* f=env.f;
        const auto* t=f->type;
        const auto* args=f->parameters;
        const unsigned arity=root?3:4;
        if(!decimal_signature(f,root?1u:15u)||
           !checked_type(t)||t->kind!=TypeKind::Function||t->cv||t->function_cv||t->variadic||
           !checked_type(t->element)||!IsVoid(t->element)||t->element->cv||t->param_count!=arity||!t->params||
           !checked_type(t->params[0])||t->params[0]->kind!=TypeKind::LValueReference||
           !t->params[0]->element||t->params[0]->element->cv||!same_type(t->params[1],expansion_.wide)||
           !int32(t->params[2])||t->params[2]->cv||(!root&&!same_type(t->params[3],expansion_.word))||
           !args||args->ellipsis||args->parameters.size!=arity||args->has_defaults==root||
           bool(f->default_arguments)==root)return false;
        const auto* c=ClassOf(t->params[0]->element);
        if(!c||!c->templ||c->templ->pattern!=decimal_.primary||c->templ->argument_count!=1||
           !c->templ->arguments||!c->templ->arguments[0]||(!root&&!decimal_form(c)))return false;
        env.buffer=c;
        if(env.concrete()) {
            const auto* cap=c->templ->arguments[0];
            const auto* alias=decimal_.aliases[env.index];
            if(!alias||!same_type(alias->type,c->type)||cap->kind!=TypeKind::Value||cap->bound!=env.bound||
               cap->entity||!same_type(cap->element,decimal_.size)||c->templ->dependent)return false;
        }else if(!value_parameter_identity(c->templ->arguments[0],HeadOf(f)->parameters[0]))return false;
        auto* b=f->scope->bindings;
        for(unsigned i=0;i<arity;++i) {
            const auto* a=args->parameters[i];
            if(!a||!b||!b->name||(!root&&b->name==env.capacity)||a->explicit_object||a->specifiers.size!=1||
               !exchange_parameter(f->scope,b,b->name,t->params[i]))return false;
            const auto* init=a->default_argument;
            if(i==3) {
                if(!init||init->kind!=InitializerKind::Assign||!init->arguments.empty()||
                   !expected_literal(init->expression,"0")||
                   (f->default_arguments[i]&&!expected_literal(f->default_arguments[i],"0")))return false;
            }else if(init||(f->default_arguments&&f->default_arguments[i]))return false;
            const auto& s=a->specifiers[0];
            if(i==0) {
                if(!cast_reference_declarator(a->declarator,K::OP_AMP,false,false)||
                   !expected_param_name(a->declarator->name,b->name)||s.kind!=DeclSpecKind::Name)return false;
                if(root) {
                    if(!expected_param_name(s.name,decimal_.aliases[env.index]->name))return false;
                }else {
                    const auto* n=s.name;
                    if(!n||n->components.size!=1||n->qualified()||n->global||n->typename_keyword||
                       !invoke_component(n->last(),1)||n->last().identifier!=decimal_.primary->name||
                       n->last().arguments[0].pack||n->last().arguments[0].type||
                       !unqualified_id(n->last().arguments[0].expression,env.capacity))return false;
                }
            }else if(!probe_name(a->declarator,b,f->scope,false)||
                     (i==2?!search_word(s,K::KW_INT):!view_named(s,i==1?expansion_.wide_name:expansion_.word_name)))
                return false;
            env.slot[i]=b->entity;
            b=b->next;
        }
        return !b;
    }
    bool expansion_body(ExpansionFrame& env) {
        if(!expansion_signature(env,false))return false;
        const auto& b=env.f->body->body->items;
        return expansion_seed(env,b)&&expansion_scale(env,b)&&expansion_digits(env,b);
    }

    bool expansion_word(const Scope* owner,const FunctionEntity* f,unsigned i,bool wide) {
        const auto* a=f->parameters->parameters[i];
        if(!a||a->specifiers.size!=1||a->specifiers[0].kind!=DeclSpecKind::Name)return false;
        const auto* n=a->specifiers[0].name;
        const auto* t=f->type->params[i];
        if(!plain_name(n)||n->qualified()||!checked_type(t)||t->cv||
           (wide?!wide_unsigned(t):(!scalar(t)||t->fundamental!=FundamentalType::UnsignedInt)))return false;
        const auto* id=n->last().identifier;
        const auto* e=graph_.names.find(owner,id);
        const auto* b=e?e->type:nullptr;
        if(!b||e->value||b->kind!=BindingKind::TypeAlias||!b->introduced_by_using||!b->entity||
           b->entity->kind!=EntityKind::Typedef||!same_type(b->type,t)||!same_type(b->entity->type,t)||
           !element_lookup(f->template_parameters,owner,id,n->location))return false;
        (wide?expansion_.wide:expansion_.word)=t;
        (wide?expansion_.wide_name:expansion_.word_name)=id;
        return true;
    }
    bool expansion_template(const TemplateDecl& t,const Scope* owner) {
        if(!decimal_.primary||!decimal_.aliases[1]||owner!=decimal_.primary->owner||expansion_.primary||
           !t.parameters||t.parameters->parameters.size!=1||TemplateConstraint(t)||
           !t.declaration||t.declaration->kind!=DeclKind::Function)return false;
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* f=function(d.declared);
        if(!expansion_header(d,f,owner)||!f->templated||!f->templ||f->templ->trailing_result||
           f->templ->definition_type||!f->template_parameters||f->scope->parent!=f->template_parameters||
           f->demands||f->last_demand||!f->type||f->type->kind!=TypeKind::Function||f->type->param_count!=4||
           !f->type->params||!f->parameters||f->parameters->parameters.size!=4)return false;
        const auto* h=HeadOf(f);
        const ConstraintPredicate* pred=nullptr;
        if(!sequence_head(t,h,owner,0,true,false,false)||!same_type(h->parameters[0]->value_type,decimal_.size)||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,pred)||pred||
           !expansion_word(owner,f,1,true)||!expansion_word(owner,f,3,false))return false;
        ExpansionFrame env{};
        env.f=f;
        env.capacity=h->parameters[0]->name;
        if(!expansion_body(env))return false;
        expansion_.primary=f;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool expansion_root(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner) {
        const auto* p=expansion_.primary;
        if(!p||expansion_.roots[1]||owner!=p->owner||!expansion_header(d,f,owner)||
           f->templated||f->scope->parent!=owner||f->definition_location<=p->definition_location)return false;
        const unsigned i=unsigned(expansion_.roots[0]!=nullptr);
        ExpansionFrame frame{};
        frame.f=f;
        frame.index=i;
        frame.capacity=HeadOf(p)->parameters[0]->name;
        frame.bound=i?11520:792;
        if(!expansion_signature(frame,true))return false;
        const auto* e=bit_stmt(f->body->body->items[0]);
        const auto* target=writer_selected(e);
        const auto* call=writer_call(e,3,target);
        if(!target||!call||target->primary!=p||!unqualified_id(call->callee,p->name)||
           call->callee->facts->entity!=target||target->owner!=owner||target->name!=p->name||
           target->definition_location!=p->definition_location||!target->instantiated||target->templated||
           target->instantiation!=FactState::Done||!target->definition_demanded||!target->demand_node||
           target->body==p->body||!ArgumentsOf(target)||!ArgumentsOf(target)[0]||
           ArgumentsOf(target)[0]!=frame.buffer->templ->arguments[0])return false;
        for(unsigned j=0;j<3;++j)
            if(!writer_id(call->arguments[j],frame.slot[j],true))return false;
        ExpansionFrame instance{};
        instance.f=target;
        instance.index=i;
        instance.bound=frame.bound;
        instance.capacity=frame.capacity;
        if(!expansion_body(instance))return false;
        expansion_.roots[i]=f;
        expansion_.instances[i]=target;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool expansion_instance(const SpecializationKey& k,const Entity* e) {
        const auto* p=expansion_.primary;
        if(!p||k.primary!=p)return true;
        if(!e||e->kind!=EntityKind::Function||k.count!=1||!k.arguments)return false;
        const auto* f=static_cast<const FunctionEntity*>(e);
        const unsigned i=unsigned(f==expansion_.instances[1]);
        if(f!=expansion_.instances[i]||(expansion_.keys&(1u<<i))||
           k.arguments[0]!=ArgumentsOf(f)[0])return false;
        expansion_.keys|=1u<<i;
        return true;
    }

    // The raw observer precedes demand deduplication. A second use from
    // the same caller must not disappear behind an already-seen entry.
    bool expansion_finish() {
        if(!expansion_.primary)return true;
        if(!expansion_.trap||expansion_.keys!=3)return false;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||uses->size()>budget_)return false;
        budget_-=uses->size();
        unsigned calls[2]{},traps[2]{},tails[2]{},extras[2]{};
        for(const auto& edge:*uses) {
            if(edge.caller==expansion_.primary||edge.target==expansion_.primary)return false;
            for(unsigned i=0;i<2;++i) {
                const auto* root=expansion_.roots[i];
                const auto* target=expansion_.instances[i];
                if(!root||!target||edge.target==root)return false;
                if(edge.target==target&&edge.caller!=root) {
                    // The midpoint calls have separate expression and demand
                    // checks even though the two uses share one target.
                    if(!render_observed(edge)&&(!edge.call||!edge.caller||
                       edge.caller!=rounding_.selected[i].shortest))return false;
                    ++extras[i];
                    continue;
                }
                if(edge.target==target||edge.caller==root) {
                    if(!edge.call||edge.target!=target||edge.caller!=root||++calls[i]!=1)return false;
                }
                if(edge.caller==target) {
                    if(!edge.call)return false;
                    if(edge.target==expansion_.trap)++traps[i];
                    else if(edge.target==expansion_.trim[i])++tails[i];
                    else return false;
                }
            }
        }
        for(unsigned i=0;i<2;++i) {
            const auto* root=expansion_.roots[i];
            const auto* target=expansion_.instances[i];
            const unsigned selected=render_calls(target)+(rounding_.selected[i].shortest?2u:0u);
            if(!root||!target||calls[i]!=1||traps[i]!=1||tails[i]!=1||extras[i]!=selected||
               target->odr_use_observations!=1+selected||
               root->odr_use_observations||root->definition_demanded||root->demand_node)return false;
            ViewSet direct,inside;
            direct.insert(target);
            inside.insert(expansion_.trap);
            inside.insert(expansion_.trim[i]);
            if(!view_demand_list(root->demands,direct,false)||!view_demand_list(target->demands,inside,false))return false;
            out_.dormant_decimal_methods.push_back(root);
            out_.dormant_decimal_methods.push_back(target);
        }
        return true;
    }
