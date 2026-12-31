// SPDX-License-Identifier: Apache-2.0
// Validate the conversion utilities even when no runtime operation needs
// them. A dormant body is not evidence that arbitrary inputs are safe.
    struct Rounding {
        const ClassEntity* binary=nullptr;
        const FunctionEntity* compare=nullptr;
        const ClassEntity* sample=nullptr;
        const FunctionEntity* shortest=nullptr;
        const FunctionEntity* length=nullptr;
        const EnumEntity* style=nullptr;
        const Expr* pattern=nullptr;
        struct Pair {
            const FunctionEntity* compare=nullptr;
            const FunctionEntity* shortest=nullptr;
            const Expr* compare_calls[2]{};
            const Expr* expand_calls[2]{};
            const Expr* methods[2]{};
            unsigned keys=0;
        } selected[2];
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
    bool rounding_edges(unsigned index,const std::vector<Analyzer::NativeFunctionUse>& uses) {
        const auto& pair=rounding_.selected[index];
        const auto* f=pair.shortest;
        const auto* cmp=pair.compare;
        if(!f)return !cmp&&!pair.keys;
        const auto* expand=expansion_.instances[index];
        if(!cmp||!expand||!rounding_.sample||!decimal_.aliases[index]||pair.keys!=3||
           cmp->odr_use_observations!=2||cmp->demands||cmp->last_demand||!cmp->demand_node||
           !f->odr_use_observations||f->odr_use_observations!=render_calls(f))return false;
        const auto* exact=ClassOf(decimal_.aliases[index]->type);
        if(!exact||!exact->default_constructor||!rounding_.sample->default_constructor)return false;
        std::vector<Analyzer::NativeFunctionUse> pending;
        ViewSet wanted;
        for(unsigned j=0;j<2;++j) {
            const auto* method=writer_selected(pair.methods[j]);
            if(!pair.compare_calls[j]||!pair.expand_calls[j]||!method)return false;
            pending.push_back({f,cmp,true,pair.compare_calls[j]});
            pending.push_back({f,expand,true,pair.expand_calls[j]});
            pending.push_back({f,method,true,pair.methods[j]});
            pending.push_back({f,exact->default_constructor,true,nullptr});
        }
        pending.push_back({f,rounding_.sample->default_constructor,true,nullptr});
        for(const auto& item:pending)wanted.insert(item.target);
        if(wanted.size()!=6||!view_demand_list(f->demands,wanted,false))return false;
        unsigned incoming=0;
        for(const auto& edge:uses) {
            if(!step(UINT32_MAX)||edge.caller==cmp)return false;
            if(edge.target==f) {
                if(!render_observed(edge))return false;
                ++incoming;
            }
            if(edge.caller!=f) {
                if(edge.target==cmp)return false;
                continue;
            }
            bool hit=false;
            for(auto& item:pending) {
                if(!step(UINT32_MAX))return false;
                if(!render_same(item,edge))continue;
                item=pending.back();
                pending.pop_back();
                hit=true;
                break;
            }
            if(!hit)return false;
        }
        if(!pending.empty()||incoming!=f->odr_use_observations)return false;
        out_.dormant_decimal_methods.push_back(f);
        out_.dormant_decimal_methods.push_back(cmp);
        return true;
    }
    bool rounding_finish() {
        const auto* f=rounding_.length;
        if(!f)return !rounding_.selected[0].shortest&&!rounding_.selected[1].shortest;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||uses->size()>budget_)return false;
        budget_-=uses->size();
        for(unsigned i=0;i<2;++i)if(!rounding_edges(i,*uses))return false;
        const unsigned expected=unsigned(rounding_.pattern!=nullptr);
        const unsigned selected=render_calls(f);
        unsigned count=0,roots=0,extras=0;
        for(const auto& edge:*uses) {
            if(edge.caller==f)return false;
            if(edge.target!=f)continue;
            if(render_observed(edge)){++extras;continue;}
            if(!edge.call||edge.caller||edge.expression!=rounding_.pattern||++count!=1)return false;
        }
        for(const auto* n=graph_.root_demands;n;n=n->next) {
            if(!budget_)return false;
            --budget_;
            if(n->function==f&&(!n->call||(!selected&&n!=f->demand_node)||++roots!=1))return false;
            for(const auto& pair:rounding_.selected)
                if(pair.shortest&&(n->function==pair.shortest||n->function==pair.compare))return false;
        }
        if(count!=expected||roots!=expected||selected!=extras||f->odr_use_observations!=expected+selected||
           bool(f->demand_node)!=bool(expected+selected))return false;
        out_.dormant_decimal_methods.push_back(f);
        return true;
    }
    bool rounding_ref(ExpansionFrame& env,const Binding* b,const Type* t,
                      const ParameterDeclaration* a,bool sample) {
        using K=TokenKind;
        if(!a||a->specifiers.size!=2||!search_word(a->specifiers[0],K::KW_CONST)||
           a->specifiers[1].kind!=DeclSpecKind::Name||
           !cast_reference_declarator(a->declarator,K::OP_AMP,false,false)||
           !expected_param_name(a->declarator->name,b->name)||t->kind!=TypeKind::LValueReference||t->cv||
           !t->element||t->element->cv!=kConst||!checked_type(t->element))return false;
        const auto* c=ClassOf(t->element);
        const auto* n=a->specifiers[1].name;
        if(!n||n->components.size!=1||n->global||n->typename_keyword||n->dependent_qualifier||
           !invoke_component(n->last(),1)||n->last().identifier!=decimal_.primary->name||
           !element_lookup(env.f->scope,decimal_.primary->owner,decimal_.primary->name,n->location)||
           !decimal_metadata(c))return false;
        // The fixed first parameter of compare is copied verbatim from
        // the primary signature. Only the dependent parameter is formed
        // again by substitution. Both local sample declarations below
        // still issue a real request when each body is instantiated.
        if(sample&&env.concrete()) {
            if(!rounding_.sample||c!=rounding_.sample||!rounding_.compare||
               !same_type(t,rounding_.compare->type->params[0]))return false;
        }else if(!decimal_form(c))return false;
        const auto& arg=n->last().arguments[0];
        const auto* value=c->templ->arguments[0];
        if(sample) {
            if(arg.pack||arg.type||!expected_literal(arg.expression,"21")||c->templ->dependent||value->bound!=21||
               (rounding_.sample&&c!=rounding_.sample))return false;
            rounding_.sample=c;
            env.sample=c;
        }else {
            if(!sequence_value(arg,env.capacity,false))return false;
            if(env.concrete()) {
                if(c->templ->dependent||value->bound!=env.bound||!same_type(c->type,decimal_.aliases[env.index]->type))
                    return false;
            }else if(!c->templ->dependent||!value_parameter_identity(value,HeadOf(env.f)->parameters[0]))return false;
            env.buffer=c;
        }
        env.slot[unsigned(sample?Part::Sample:Part::Output)]=b->entity;
        return true;
    }
    bool rounding_compare(ExpansionFrame& env) {
        using K=TokenKind;using P=Part;
        const auto& body=env.f->body->body->items;
        const auto* point=expansion_if(env,body[0],{K::OP_NE,P::SamplePoint,P::Point});
        if(!point||!expansion_expr(env,inert_return(point->then_branch),{K::OP_MINUS,P::SamplePoint,P::Point})||
           !body[1]||body[1]->kind!=StmtKind::For)return false;
        const auto& loop=static_cast<const ForStmt&>(*body[1]);
        if(loop.init_expression||!loop.condition||loop.condition->declaration||
           !expansion_local(env,loop.init_declaration,P::Forward,{"0"})||
           !expansion_expr(env,loop.condition->expression,{K::OP_LAND,K::OP_LT,P::Forward,P::SampleCount,
                           K::OP_LT,P::Forward,P::Count})||
           !expansion_expr(env,loop.iteration,{P::PreInc,P::Forward}))return false;
        const auto* different=expansion_if(env,loop.body,
            {K::OP_NE,P::Index,P::SampleText,P::Forward,P::Index,P::Text,P::Forward});
        return different&&expansion_expr(env,inert_return(different->then_branch),
            {K::OP_MINUS,P::Index,P::SampleText,P::Forward,P::Index,P::Text,P::Forward})&&
            expansion_expr(env,inert_return(body[2]),{K::OP_MINUS,P::SampleCount,P::Count});
    }
    // The not-yet-analyzed primary must not silently redirect a lookup
    // into a nested block. All named roles in these two algorithms have
    // distinct identifiers. Only the digit fields may reuse local names.
    bool rounding_bindings(const ExpansionFrame& env) {
        for(unsigned i=0;i<unsigned(Part::Slots);++i) {
            const auto* x=env.slot[i];
            if(!x)continue;
            if(!x->name||x->name==env.capacity||x->name==decimal_.primary->name||
               x->name==expansion_.primary->name||x->name==env.f->name||
               (rounding_.compare&&x->name==rounding_.compare->name))return false;
            for(unsigned j=0;j<i;++j)if(env.slot[j]&&x->name==env.slot[j]->name)return false;
        }
        return env.capacity!=expansion_.primary->name&&env.capacity!=decimal_.primary->name&&
            (!rounding_.compare||env.capacity!=rounding_.compare->name);
    }
    bool rounding_body(ExpansionFrame& env,bool shortest) {
        const unsigned count=shortest?5:2;
        const auto* f=env.f;
        const auto* t=f->type;
        const auto* args=f->parameters;
        if(!decimal_signature(f,shortest?9:3)||!checked_type(t)||t->kind!=TypeKind::Function||t->cv||t->function_cv||
           t->variadic||!checked_type(t->element)||!int32(t->element)||t->element->cv||
           t->param_count!=count||!t->params||!args||args->ellipsis||args->parameters.size!=count||
           args->has_defaults||f->default_arguments)return false;
        const auto* b=f->scope->bindings;
        for(unsigned i=0;i<count;++i) {
            const auto* a=args->parameters[i];
            if(!a||!b||!b->name||a->explicit_object||a->default_argument||b->name==env.capacity||
               !checked_type(t->params[i])||!exchange_parameter(f->scope,b,b->name,t->params[i])||
               ((!shortest||i==0)?!rounding_ref(env,b,t->params[i],a,!shortest&&i==0):
                 !rounding_scalar(env,b,a,i)))return false;
            b=b->next;
        }
        if(b||!(shortest?rounding_shortest(env):rounding_compare(env))||!rounding_bindings(env))return false;
        return true;
    }
    bool rounding_template(const TemplateDecl& t,const Scope* owner) {
        if(!expansion_.primary||expansion_.primary->owner!=owner||rounding_.shortest||
           !t.parameters||t.parameters->parameters.size!=1||TemplateConstraint(t)||
           !t.declaration||t.declaration->kind!=DeclKind::Function)return false;
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* f=function(d.declared);
        if(!expansion_header(d,f,owner,TokenKind::KW_INT)||!f->templated||!f->templ||f->templ->trailing_result||
           f->templ->definition_type||!f->template_parameters||f->scope->parent!=f->template_parameters||
           f->demands||f->last_demand)return false;
        const auto* h=HeadOf(f);
        const ConstraintPredicate* pred=nullptr;
        if(!sequence_head(t,h,owner,0,true,false,false)||!same_type(h->parameters[0]->value_type,decimal_.size)||
           !NativeStrictTemplateAudit::constraint(analyzer_,f,pred)||pred)return false;
        ExpansionFrame env{};
        env.f=f;
        env.capacity=h->parameters[0]->name;
        if(!rounding_body(env,rounding_.compare!=nullptr))return false;
        if(rounding_.compare)rounding_.shortest=f;
        else rounding_.compare=f;
        ++out_.lookup_identity_checks;
        return true;
    }
    // Find the two real converter instantiations from the pre-deduplication
    // observer. This registers the bodies only. The selected callers and
    // their demand lists must close independently at the end of the unit.
    bool rounding_prepare() {
        if(!rounding_.compare)return true;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||uses->size()>budget_)return false;
        budget_-=uses->size();
        for(const auto& edge:*uses) {
            const auto* f=edge.target;
            if(!f||!f->primary)continue;
            const auto* p=f->primary;
            if(p!=rounding_.compare&&p!=rounding_.shortest)continue;
            const auto* args=ArgumentsOf(f);
            if(!edge.call||!edge.caller||!edge.expression||!args||!args[0]||!checked_type(args[0])||
               args[0]->kind!=TypeKind::Value||args[0]->entity||!same_type(args[0]->element,decimal_.size)||
               (args[0]->bound!=792&&args[0]->bound!=11520)||f->member||f->templated||!f->instantiated||
               f->instantiation!=FactState::Done||!f->definition_demanded||!f->demand_node||
               !f->odr_use_observations||f->odr_use_observations==UINT8_MAX||f->owner!=p->owner||
               f->name!=p->name||f->definition_location!=p->definition_location||
               f->body==p->body||!f->body||!f->body->body||f->body->body==p->body->body||
               f->scope==p->scope||f->constraint_predicate||PatternOf(f))return false;
            auto& pair=rounding_.selected[unsigned(args[0]->bound==11520)];
            auto& saved=p==rounding_.shortest?pair.shortest:pair.compare;
            if(saved&&saved!=f)return false;
            saved=f;
        }
        for(unsigned i=0;i<2;++i) {
            const auto& pair=rounding_.selected[i];
            if(!pair.compare&&!pair.shortest)continue;
            if(!pair.compare||!pair.shortest||!expansion_.instances[i]||
               !rounding_.sample||!decimal_.aliases[i])return false;
            for(const auto* f:{pair.compare,pair.shortest}) {
                ExpansionFrame frame{};
                frame.f=f;
                frame.index=i;
                frame.capacity=HeadOf(f->primary)->parameters[0]->name;
                frame.bound=i?11520:792;
                if(ArgumentsOf(f)[0]!=ArgumentsOf(expansion_.instances[i])[0]||
                   !rounding_body(frame,f==pair.shortest))return false;
            }
        }
        return true;
    }
    bool rounding_instance(const SpecializationKey& key,const Entity* e) {
        if(!key.primary||(key.primary!=rounding_.compare&&key.primary!=rounding_.shortest))return true;
        if(!e||e->kind!=EntityKind::Function||!key.arguments||key.count!=1)return false;
        const auto* f=static_cast<const FunctionEntity*>(e);
        if(key.primary!=f->primary||!ArgumentsOf(f)||key.arguments[0]!=ArgumentsOf(f)[0])return false;
        for(auto& pair:rounding_.selected) {
            const unsigned bit=f==pair.compare?1u:f==pair.shortest?2u:0;
            if(!bit)continue;
            if(pair.keys&bit)return false;
            pair.keys|=bit;
            return true;
        }
        return false;
    }
    const InitDeclarator* rounding_local(ExpansionFrame& env,const Stmt* s,Part local,unsigned second=0) {
        using P=Part;
        const auto* decl=slot_declaration(s);
        if(!decl||decl->kind!=DeclKind::Simple||env.get(local))return nullptr;
        const auto& d=static_cast<const SimpleDecl&>(*decl);
        const bool pair=local==P::Lower||local==P::Upper;
        const bool object=pair||local==P::Sample;
        const bool word=local==P::Shift||local==P::High;
        if(d.attributes||d.decomposition||d.declarators.size!=1u+pair||second>pair||
           d.specifiers.size!=1u+word||(word&&!search_word(d.specifiers[0],TokenKind::KW_CONST)))return nullptr;
        const auto& x=d.declarators[second];
        const auto* b=x.declared;
        const auto* scope=b?b->declared_in:nullptr;
        const auto* slot=scope&&b->name?graph_.names.find(scope,b->name):nullptr;
        if(!scope||!slot||slot->value!=b||slot->type||scope->kind!=ScopeKind::Block||scope->directives||
           !enclosing_scope(env.f->scope,scope)||b->kind!=BindingKind::Variable||!b->entity||
           b->entity->kind!=EntityKind::Variable||b->entity->owner!=scope||b->entity->name!=b->name||
           !automatic(b->entity)||!same_type(b->type,b->entity->type)||!checked_type(b->type)||
           !probe_name(x.declarator,b,scope,false))return nullptr;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* a=x.initializer;
        const auto& spec=d.specifiers[word?1:0];
        if(v->alignment_request||v->is_constexpr||(v->constructor&&(!object||!env.concrete()))||v->asm_gpr||graph_.asm_label(v)||
           graph_.symbol_attributes(v)||b->type->cv!=unsigned(word?kConst:0))return nullptr;
        if(object) {
            if(spec.kind!=DeclSpecKind::Name)return nullptr;
            const auto* n=spec.name;
            const auto* c=ClassOf(b->type);
            if(a||!n||n->components.size!=1||n->global||n->typename_keyword||
               n->dependent_qualifier||!invoke_component(n->last(),1)||n->last().identifier!=decimal_.primary->name||
               !element_lookup(scope,decimal_.primary->owner,decimal_.primary->name,n->location)||
               !c||c!=(pair?env.buffer:rounding_.sample)||!same_type(c->type,b->type))return nullptr;
            const auto& arg=n->last().arguments[0];
            if((pair?!sequence_value(arg,env.capacity):arg.pack||arg.type||!expected_literal(arg.expression,"21"))||
               (!second&&!decimal_form(c)))return nullptr;
            if(env.concrete()&&(v->constructor!=c->default_constructor||!decimal_construct(env.f,c)))return nullptr;
            if(!pair)env.sample=c;
        }else {
            if(!a||a->kind!=InitializerKind::Assign||!a->expression||!a->arguments.empty()||a->array_copy)return nullptr;
            if(word) {
                const bool wide=local==P::Shift;
                if(!view_named(spec,wide?expansion_.wide_name:expansion_.word_name)||
                   !same_type(b->type->unqualified,wide?expansion_.wide:expansion_.word))return nullptr;
            }else if(!search_word(spec,local==P::Inside?TokenKind::KW_INT:TokenKind::KW_BOOL)||
                     !search_type(b->type,local==P::Inside?SearchType::Int:SearchType::Bool))return nullptr;
        }
        env.slot[unsigned(local)]=v;
        return &x;
    }
    bool rounding_method(const ExpansionFrame& env,const Expr* e,bool cut) {
        using P=Part;
        const auto* target=writer_selected(e);
        const auto* call=writer_call(e,cut?2:1,target);
        if(!call||call->callee->kind!=ExprKind::Member)return false;
        const auto& m=static_cast<const MemberExpr&>(*call->callee);
        const auto* p=decimal_.methods[cut?2:1];
        const unsigned slot=unsigned(cut);
        if(env.concrete()) {
            auto& entry=rounding_.selected[env.index].methods[slot];
            const auto* layout=decimal_layout(cut?env.sample:env.buffer);
            if(!layout||entry||!target||m.facts->entity!=target||target!=layout->methods[1+slot]||
               !same_type(e->facts->type,target->type->element)||!decimal_call(env.f,target,1+slot))return false;
            entry=e;
        }else if(target)return false;
        return p&&expected_param_name(m.member,p->name)&&m.op==TokenKind::OP_DOT&&
            writer_id(m.base,env.get(cut?P::Sample:P::Output),env.concrete())&&
            expansion_expr(env,call->arguments[0],{P::Forward})&&
            (!cut||expansion_expr(env,call->arguments[1],{P::Raised}));
    }
    const CallExpr* rounding_call(const ExpansionFrame& env,const Expr* e,const FunctionEntity* pattern,unsigned count) {
        const auto* target=writer_selected(e);
        const auto* call=writer_call(e,count,target);
        if(!call||!pattern||!unqualified_id(call->callee,pattern->name)||
           !element_lookup(env.f->scope,pattern->owner,pattern->name,call->location))return nullptr;
        if(!env.concrete())return target?nullptr:call;
        auto& pair=rounding_.selected[env.index];
        const bool cmp=pattern==rounding_.compare;
        if(!target||target->primary!=pattern||call->callee->facts->entity!=target||
           target!=(cmp?pair.compare:expansion_.instances[env.index])||
           !same_type(e->facts->type,target->type->element))return nullptr;
        auto* calls=cmp?pair.compare_calls:pair.expand_calls;
        if(calls[1])return nullptr;
        calls[unsigned(calls[0]!=nullptr)]=e;
        return call;
    }
    bool rounding_argument(const ExpansionFrame& env,const CallExpr* call,unsigned i,Part name) {
        const auto* e=call->arguments[i];
        if(!env.concrete())return expansion_expr(env,e,{name});
        const auto* target=writer_selected(call);
        if(!target||!target->type->params||target->type->param_count<=i||!writer_id(e,env.get(name),true))return false;
        const auto* cv=e->facts->conversion;
        const auto* t=target->type->params[i];
        if(!cv||cv->form!=ConversionForm::Reference||cv->temporary||cv->ambiguous||
           cv->constructor||cv->argument||cv->after||!same_type(cv->target,t)||t->kind!=TypeKind::LValueReference||
           !same_type(t->element->unqualified,env.get(name)->type))return false;
        return true;
    }
    bool rounding_midpoint(const ExpansionFrame& env,const Stmt* s,bool upper) {
        using K=TokenKind;using P=Part;
        const auto* call=rounding_call(env,bit_stmt(s),expansion_.primary,4);
        if(!call)return false;
        const auto& a=call->arguments;
        return rounding_argument(env,call,0,upper?P::Upper:P::Lower)&&
            expansion_expr(env,a[2],{K::OP_MINUS,P::Exponent,"2"})&&
            (upper?(expansion_expr(env,a[1],{K::OP_PLUS,P::Shift,"2"})&&expansion_expr(env,a[3],{P::High})):
                   (expansion_expr(env,a[1],{K::OP_MINUS,P::Shift,P::Select,P::Close,"1","2"})&&
                    expansion_expr(env,a[3],{K::OP_MINUS,P::High,K::OP_EQ,P::Shift,"0"})));
    }
    bool rounding_interval(const ExpansionFrame& env,const Expr* e) {
        using P=Part;
        if(!expansion_value(e,env.concrete())||e->kind!=ExprKind::Conditional)return false;
        const auto& q=static_cast<const ConditionalExpr&>(*e);
        if(!expansion_expr(env,q.condition,{P::Raised})||!expansion_value(q.then_expr,env.concrete())||
           q.then_expr->kind!=ExprKind::Unary)return false;
        const auto& neg=static_cast<const UnaryExpr&>(*q.then_expr);
        if(neg.alternative||neg.op!=TokenKind::OP_MINUS)return false;
        const auto* high=rounding_call(env,neg.operand,rounding_.compare,2);
        const auto* low=rounding_call(env,q.else_expr,rounding_.compare,2);
        return high&&low&&rounding_argument(env,high,0,P::Sample)&&rounding_argument(env,low,0,P::Sample)&&
            rounding_argument(env,high,1,P::Upper)&&rounding_argument(env,low,1,P::Lower);
    }
    const ForStmt* rounding_loop(ExpansionFrame& env,const Stmt* s,Part index,ExpansionRule test) {
        if(!s||s->kind!=StmtKind::For)return nullptr;
        const auto& loop=static_cast<const ForStmt&>(*s);
        if(loop.init_expression||!loop.condition||loop.condition->declaration||
           !expansion_local(env,loop.init_declaration,index,{index==Part::Forward?"1":"0"})||
           !expansion_expr(env,loop.condition->expression,test)||
           !expansion_expr(env,loop.iteration,{Part::PreInc,index}))return nullptr;
        return &loop;
    }
    bool rounding_candidates(ExpansionFrame& env,const Stmt* s) {
        using K=TokenKind;using P=Part;
        const auto* digits=rounding_loop(env,s,P::Forward,
            {K::OP_LAND,K::OP_LT,P::Forward,P::Count,K::OP_LE,P::Forward,P::Limit});
        const auto* body=digits?expansion_block(digits->body,2):nullptr;
        const auto* up=body?rounding_local(env,(*body)[0],P::RoundUp):nullptr;
        if(!up||!rounding_method(env,up->initializer->expression,false))return false;
        const auto* choices=rounding_loop(env,(*body)[1],P::Alternative,{K::OP_LT,P::Alternative,"2"});
        const auto* items=choices?expansion_block(choices->body,7):nullptr;
        const auto* raised=items?rounding_local(env,(*items)[0],P::Raised):nullptr;
        if(!raised||!expansion_expr(env,raised->initializer->expression,{K::OP_NE,P::RoundUp,P::ToBool,P::Alternative})||
           !rounding_local(env,(*items)[1],P::Sample)||
           !expansion_expr(env,bit_stmt((*items)[2]),{K::OP_ASS,P::SamplePoint,P::Point}))return false;
        const auto* copy=rounding_loop(env,(*items)[3],P::CopyIndex,{K::OP_LT,P::CopyIndex,P::Forward});
        if(!copy||!expansion_expr(env,bit_stmt(copy->body),
                {K::OP_ASS,P::Index,P::SampleText,P::CopyIndex,P::Index,P::Text,P::CopyIndex})||
           !rounding_method(env,bit_stmt((*items)[4]),true))return false;
        const auto* inside=rounding_local(env,(*items)[5],P::Inside);
        const auto* found=expansion_if(env,(*items)[6],
            {K::OP_LOR,K::OP_GT,P::Inside,"0",K::OP_LAND,P::Not,P::Inside,P::Even});
        return inside&&found&&rounding_interval(env,inside->initializer->expression)&&
            expansion_expr(env,inert_return(found->then_branch),{P::Select,P::Raised,P::Negate,P::Forward,P::Forward});
    }
    bool rounding_shortest(ExpansionFrame& env) {
        using K=TokenKind;using P=Part;
        const auto& b=env.f->body->body->items;
        const auto* small=expansion_if(env,b[0],{K::OP_EQ,P::Count,"1"});
        if(!small||!expansion_expr(env,inert_return(small->then_branch),{"1"})||
           !rounding_local(env,b[1],P::Lower)||!rounding_local(env,b[1],P::Upper,1))return false;
        const auto* low=rounding_local(env,b[2],P::Shift);
        const auto* high=rounding_local(env,b[3],P::High);
        const auto* even=rounding_local(env,b[6],P::Even);
        return low&&high&&even&&
            expansion_expr(env,low->initializer->expression,{K::OP_LSHIFT,P::Mantissa,"2"})&&
            expansion_expr(env,high->initializer->expression,{P::ToWord,K::OP_RSHIFT,P::Mantissa,"62"})&&
            rounding_midpoint(env,b[4],false)&&rounding_midpoint(env,b[5],true)&&
            expansion_expr(env,even->initializer->expression,{K::OP_EQ,K::OP_AMP,P::Mantissa,"1","0"})&&
            rounding_candidates(env,b[7])&&expansion_expr(env,inert_return(b[8]),{P::Count});
    }
    bool rounding_scalar(ExpansionFrame& env,const Binding* b,const ParameterDeclaration* a,unsigned i) {
        using K=TokenKind;using P=Part;
        if(i<1||i>4||a->specifiers.size!=1||!probe_name(a->declarator,b,env.f->scope,false))return false;
        const auto& spec=a->specifiers[0];
        if(i==1) {
            if(!view_named(spec,expansion_.wide_name)||!same_type(b->type,expansion_.wide))return false;
        }else if(!search_word(spec,i==3?K::KW_BOOL:K::KW_INT)||
                 !search_type(b->type,i==3?SearchType::Bool:SearchType::Int))return false;
        const Part slots[]={P::Output,P::Mantissa,P::Exponent,P::Close,P::Limit};
        env.slot[unsigned(slots[i])]=b->entity;
        return true;
    }
