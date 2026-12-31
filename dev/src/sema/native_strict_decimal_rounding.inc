// SPDX-License-Identifier: Apache-2.0
// Validate the conversion utilities even when no runtime operation needs
// them. A dormant body is not evidence that arbitrary inputs are safe.
    struct Rounding {
        const ClassEntity* binary=nullptr;
        const FunctionEntity* compare=nullptr;
        const FunctionEntity* shortest=nullptr;
        const FunctionEntity* length=nullptr;
        const EnumEntity* style=nullptr;
        const Expr* pattern=nullptr;
    } rounding_;
    const ClassEntity* fp_binary() const {return rounding_.binary;}
    const FunctionEntity* fp_shortest() const {return rounding_.shortest;}
    const FunctionEntity* fp_exp_length() const {return rounding_.length;}
    const EnumEntity* fp_style() const {return rounding_.style;}
    bool fp_length_pattern(const Expr* call) {
        if(!rounding_.length||rounding_.pattern||!call||call->kind!=ExprKind::Call||
           !call->facts||call->facts->entity!=rounding_.length)return false;
        rounding_.pattern=call;
        return true;
    }
    bool rounding_default(const Expr* e) {
        if(view_keyword(e,TokenKind::KW_TRUE))return true;
        return expansion_value(e,true)&&e->kind==ExprKind::KeywordLiteral&&
            static_cast<const KeywordLiteralExpr*>(e)->keyword==TokenKind::KW_TRUE&&
            search_type(e->facts->type,SearchType::Bool)&&!e->facts->entity&&
            (!e->facts->conversion||search_type(e->facts->conversion->result,SearchType::Bool));
    }
    bool rounding_root(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner) {
        using K=TokenKind;using P=Part;
        if(!expansion_.primary||expansion_.primary->owner!=owner||rounding_.length||
           !expansion_header(d,f,owner,K::KW_INT,true)||!decimal_signature(f,2)||f->templated||f->templ||
           f->template_parameters||f->scope->parent!=owner||f->demands||f->last_demand)return false;
        const auto* t=f->type;
        const auto* args=f->parameters;
        if(!checked_type(t)||t->kind!=TypeKind::Function||t->cv||t->function_cv||t->variadic||
           !checked_type(t->element)||!int32(t->element)||t->element->cv||t->param_count!=2||!t->params||
           !args||args->ellipsis||args->parameters.size!=2||!args->has_defaults||!f->default_arguments)return false;
        ExpansionFrame env{};
        env.f=f;
        env.typed=true;
        const auto* b=f->scope->bindings;
        for(unsigned i=0;i<2;++i) {
            const auto* a=args->parameters[i];
            if(!a||!b||!b->name||a->explicit_object||a->specifiers.size!=1||
               !exchange_parameter(f->scope,b,b->name,t->params[i])||
               !probe_name(a->declarator,b,f->scope,false)||
               !search_word(a->specifiers[0],i?K::KW_BOOL:K::KW_INT)||
               !search_type(b->type,i?SearchType::Bool:SearchType::Int))return false;
            const auto* init=a->default_argument;
            if(i) {
                if(!init||init->kind!=InitializerKind::Assign||init->array_copy||!init->arguments.empty()||
                   !rounding_default(init->expression)||
                   (f->default_arguments[i]&&!rounding_default(f->default_arguments[i])))return false;
            }else if(init||f->default_arguments[i])return false;
            env.slot[unsigned(i?P::Decimal:P::Value)]=b->entity;
            b=b->next;
        }
        const auto& body=f->body->body->items;
        if(b||!expansion_local(env,slot_declaration(body[0]),P::Magnitude,
               {P::Select,K::OP_LT,P::Value,"0",P::Negate,P::Value,P::Value})||
           !expansion_expr(env,inert_return(body[1]),{K::OP_PLUS,"2",
               P::Select,K::OP_GE,P::Magnitude,"1000","4",
               P::Select,K::OP_GE,P::Magnitude,"100","3",
               P::Select,K::OP_LOR,K::OP_GE,P::Magnitude,"10",P::Decimal,"2","1"}))return false;
        rounding_.length=f;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool rounding_finish() {
        const auto* f=rounding_.length;
        if(!f)return true;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||uses->size()>budget_)return false;
        budget_-=uses->size();
        const unsigned expected=unsigned(rounding_.pattern!=nullptr);
        unsigned count=0,roots=0;
        for(const auto& edge:*uses) {
            if(edge.caller==f)return false;
            if(edge.target==f&&(!edge.call||edge.caller||edge.expression!=rounding_.pattern||
                               ++count!=1))return false;
        }
        for(const auto* n=graph_.root_demands;n;n=n->next) {
            if(!budget_)return false;
            --budget_;
            if(n->function==f&&(!n->call||n!=f->demand_node||++roots!=1))return false;
        }
        if(count!=expected||roots!=expected||f->odr_use_observations!=expected||
           bool(f->demand_node)!=bool(expected))return false;
        out_.dormant_decimal_methods.push_back(f);
        return true;
    }
