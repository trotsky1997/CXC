// SPDX-License-Identifier: Apache-2.0
// Validate the member patterns before inspecting any concrete uses.
// Actual calls require independent reconciliation with the substituted
// members, semantic use log, demand graph and absence from lowering.
    struct ViewFrame {
        const FunctionEntity* fn;
        VA result;
        struct Local { const Identifier* name; VA kind; bool index; };
        Local locals[12]{};
        unsigned used=0,returns=0;
        bool add(const Identifier* id,VA kind,bool index=false) {
            if(!id||kind==VA::Bad||used>=12)return false;
            for(unsigned i=0;i<used;++i)if(locals[i].name==id)return false;
            locals[used++]={id,kind,index};
            return true;
        }
        const Local* local(const Identifier* id) const {
            for(unsigned i=0;i<used;++i)if(locals[i].name==id)return locals+i;
            return nullptr;
        }
    };
    bool view_class_width(const DeclSpecifier& spec) {
        return view_named(spec,views_.size_name)||view_named(spec,views_.width_name);
    }
    bool view_spec(VA kind,const Slice<DeclSpecifier>& types,unsigned start,const Declarator* d,bool result) {
        using K=TokenKind;
        if(!d||d->abstract||d->attributes||d->nested||d->pack!=PackPosition::None||
           d->c_nested_type_attributes||d->c_prototype_star||d->suffixes.size!=unsigned(result)||
           start>=types.size)return false;
        const auto& s=types[start];
        if(kind==VA::Pointer||kind==VA::Ref) {
            if(kind==VA::Ref&&types.size==start+1)return d->pointers.empty()&&view_named(s,views_.ref_name);
            if(d->pointers.size!=1)return false;
            const auto& pointer=d->pointers[0];
            return types.size==start+2&&search_word(s,K::KW_CONST)&&view_named(types[start+1],views_.unit->name)&&
                pointer.kind==(kind==VA::Ref?K::OP_AMP:K::OP_STAR)&&!pointer.atomic&&!pointer.alternative&&
                !pointer.class_name&&pointer.cv.empty();
        }
        if(types.size!=start+1)return false;
        if(kind==VA::Output||kind==VA::Element)return !result&&cast_reference_declarator(d,K::OP_AMP,false,false)&&
            view_named(s,kind==VA::Output?views_.primary->name:views_.unit->name);
        if(!d->pointers.empty())return false;
        if(kind==VA::Size)return view_class_width(s);
        if(kind==VA::Unit)return !result&&view_named(s,views_.unit->name);
        if(kind==VA::View)return view_named(s,views_.primary->name);
        return result&&((kind==VA::Void&&search_word(s,K::KW_VOID))||(kind==VA::Bool&&search_word(s,K::KW_BOOL))||
                        (kind==VA::Number&&search_word(s,K::KW_INT)));
    }
    bool view_method_type(const Binding* b,const FunctionEntity* f,const Declarator* d,bool peer,
                          const ClassEntity* range=nullptr,bool nested=false,bool ce=true,unsigned deferred=0,bool simple_default=false,bool trailing=false) {
        if(!f||!f->name||!b||!d||!binding_identity(b)||!same_type(b->type,f->type)||
           b->introduced_by_using||b->invisible!=peer||b->hidden||b->name!=f->name||f->c_linkage||f->explicit_object||
           f->is_virtual||f->is_consteval||f->implicit||f->destructor||f->templated!=nested||f->instantiated||
           f->primary||bool(f->templ)!=nested||f->explicit_instantiation||f->explicit_specialization||f->extern_instantiation||
           f->contracts||f->constraint_predicate||f->used||f->noreturn||f->naked||f->always_inline||f->gnu_inline||
           f->unavailable||f->overloadable||f->definition_demanded||f->demand_node||f->odr_use_observations||
           f->demands||f->last_demand||f->instantiation!=FactState::NotStarted||f->noexcept_pending!=bool(deferred)||
           f->unanalyzed_body||!f->defined||f->member==peer||graph_.asm_label(f)||graph_.symbol_attributes(f)||
           f->owner!=(range?range->scope:peer?views_.pattern->owner:views_.pattern->scope)||f->is_constexpr!=(ce&&!f->deleted)||
           f->inline_member==f->deleted||f->is_inline==f->deleted||!f->parameters||!d->name||
           d->suffixes.size!=1||d->attributes||d->abstract||d->nested||d->pack!=PackPosition::None)return false;
        const auto* t=f->type;
        const auto* params=f->parameters;
        const auto& clause=d->suffixes[0];
        const auto& q=clause.qualifiers;
        const bool cv=t->function_cv==kConst;
        if(t->kind!=TypeKind::Function||t->cv||t->variadic||t->param_count>5||
           (t->function_cv&&!cv)||(cv&&!f->has_implicit_object())||(t->param_count&&!t->params)||
           params->parameters.size!=t->param_count||params->ellipsis||params->c_prototype_star||
           clause.kind!=DeclaratorSuffixKind::Function||clause.parameters!=params||q.size!=unsigned(cv)+f->nothrow+unsigned(range&&f->defaulted&&!simple_default)+deferred+unsigned(trailing)||
           (cv&&(q[0].kind!=FunctionQualifierKind::Cv||q[0].token!=TokenKind::KW_CONST))||
           (f->nothrow&&(q[cv].kind!=FunctionQualifierKind::Noexcept||q[cv].has_operand||q[cv].noexcept_operand)))
            return false;
        const auto* scope=range?range->scope:views_.pattern->scope;
        if(!peer) {
            if(b->declared_in!=scope)return false;
            const auto* slot=graph_.names.find(scope,f->name);
            bool found=false;
            for(auto* p=slot?slot->functions:nullptr;p;p=p->next) {
                if(!step(d->location))return false;
                if(p->binding==b)found=true;
            }
            if(!found)return false;
        }
        if(f->defaulted||f->deleted)return !f->scope&&!f->body&&f->constructor;
        return f->scope&&f->scope->kind==ScopeKind::Function&&f->scope->entity==f&&
            f->scope->parent==(nested?f->template_parameters:scope)&&!f->scope->directives&&f->body&&f->body->body&&
            !f->body->try_block&&!f->body->reserved_call;
    }
    bool view_parameters(ViewFrame& frame) {
        const auto* f=frame.fn;
        const auto* t=f->type;
        const auto* b=f->scope->bindings;
        for(unsigned i=0;i<t->param_count;++i) {
            const auto* p=f->parameters->parameters[i];
            const auto type=view_type(t->params[i]);
            const auto* shadow=b&&b->name?graph_.names.find(views_.pattern->scope,b->name):nullptr;
            if(!b||!b->name||!p||p->explicit_object||!view_spec(type,p->specifiers,0,p->declarator,false)||
               !expected_param_name(p->declarator->name,b->name)||!exchange_parameter(f->scope,b,b->name,t->params[i])||
               b->name==views_.unit->name||b->name==views_.primary->name||b->name==views_.policy_name||
               (shadow&&!shadow->functions)||!frame.add(b->name,type))return false;
            if(const auto* init=p->default_argument) {
                if(type!=VA::Size||init->kind!=InitializerKind::Assign||!init->arguments.empty()||
                   (!iterator_literal(init->expression,"0")&&!iterator_id(init->expression,views_.invalid)))return false;
            }
            b=b->next;
        }
        return !b;
    }
    bool view_constructor(const SpecialMemberDecl& d,unsigned slot) {
        const auto* f=function(d.declared);
        const auto* x=d.declarator;
        if(d.attributes||!view_method_type(d.declared,f,x,false)||!f->constructor||f->is_static||
           d.declared->access!=Access::Public||d.name!=x->name||!expected_param_name(d.name,views_.primary->name)||
           !x->pointers.empty()||d.specifiers.size!=unsigned(slot!=3)||
           (slot!=3&&!search_word(d.specifiers[0],TokenKind::KW_CONSTEXPR))||
           f->type->param_count!=(slot==0?0u:slot==1?2u:1u)||f->type->function_cv||f->parameters->has_defaults||
           f->defaulted!=(slot==0)||f->deleted!=(slot==3)||f->nothrow==(slot==3)||
           view_type(f->type->element)!=VA::Void)return false;
        if(!slot||slot==3) {
            const auto* init=d.initializer;
            if(!init||init->kind!=(slot?InitializerKind::Delete:InitializerKind::Default)||init->expression||
               !init->arguments.empty()||d.body.ctor_initializer||d.body.try_block||d.body.body)return false;
            if(!slot)return true;
            const auto* p=f->parameters->parameters[0];
            const auto* nil=p&&p->specifiers.size==1&&p->specifiers[0].kind==DeclSpecKind::Decltype?
                p->specifiers[0].operand:nullptr;
            return nil&&nil->kind==ExprKind::KeywordLiteral&&nil->facts&&!nil->facts->entity&&
                static_cast<const KeywordLiteralExpr*>(nil)->keyword==TokenKind::KW_NULLPTR&&
                nil->facts->category==ValueCategory::PRValue&&same_type(nil->facts->type,f->type->params[0])&&
                !p->default_argument&&!p->explicit_object&&selector_empty_declarator(p->declarator)&&
                p->specifiers.size==1&&p->specifiers[0].kind==DeclSpecKind::Decltype&&
                view_type(f->type->params[0])==VA::Null;
        }
        ViewFrame frame{f,VA::Void};
        const auto* init=d.body.ctor_initializer;
        if(!view_parameters(frame)||d.initializer||!d.definition||f->body!=&d.body||!init||
           init->initializers.size!=2||frame.locals[0].kind!=VA::Pointer||
           (slot==1&&frame.locals[1].kind!=VA::Size)||d.body.body->items.size!=unsigned(slot==1))return false;
        for(unsigned i=0;i<2;++i) {
            const auto& init_value=init->initializers[i];
            if(init_value.pack||init_value.braced||init_value.list||init_value.arguments.size!=1||
               !expected_param_name(init_value.name,(i?views_.count:views_.pointer)->name))return false;
            const auto* value=init_value.arguments[0];
            if(!i||slot==1) {
                if(!iterator_id(value,frame.locals[i].name))return false;
            }else if(!value||value->kind!=ExprKind::Call||view_expr(frame,value,0)!=VA::Size)return false;
        }
        return slot==2||view_statement(frame,d.body.body,0);
    }
    bool view_function(const FunctionDecl& d,bool private_member,unsigned friend_op) {
        using K=TokenKind;
        const auto* f=function(d.declared);
        const auto* a=d.declarator;
        if(d.attributes||!view_method_type(d.declared,f,a,friend_op!=0)||f->constructor||f->defaulted||f->deleted||
           f->body!=&d.body||f->definition_location!=d.location+1||d.body.ctor_initializer||
           d.declared->access!=(private_member?Access::Private:Access::Public))return false;
        const auto* t=f->type;
        const auto result=view_type(t->element);
        const auto& specs=d.specifiers;
        const unsigned first=f->is_static||friend_op?1:0;
        if(specs.size<first+2||!search_word(specs[first],K::KW_CONSTEXPR)||
           (first&&!search_word(specs[0],friend_op?K::KW_FRIEND:K::KW_STATIC))||
           !view_spec(result,specs,first+1,a,true)||a->name->qualified()||a->name->components.size!=1)return false;
        if(f->is_operator) {
            const auto& id=a->name->last();
            if(id.kind!=NameComponentKind::Operator||id.op!=f->operator_token||id.alternative||id.template_keyword||
               id.has_arguments||!f->nothrow||f->is_static)return false;
            if(friend_op) {
                constexpr K operators[]={K::OP_EQ,K::OP_LT,K::OP_GT,K::OP_LE,K::OP_GE};
                if(friend_op>5||id.op!=operators[friend_op-1]||result!=VA::Bool||t->param_count!=2||
                   d.body.body->items.size!=1||
                   !iterator_binary(inert_return(d.body.body->items[0]),id.op)||
                   view_type(t->params[0])!=VA::View||view_type(t->params[1])!=VA::View)return false;
            }else if(id.op!=K::OP_LSQUARE||t->function_cv!=kConst||result!=VA::Ref||
                     t->param_count!=1||view_type(t->params[0])!=VA::Size)return false;
        }else if(friend_op||!expected_param_name(a->name,f->name))return false;
        ViewFrame frame{f,result};
        return view_parameters(frame)&&view_statement(frame,d.body.body,0)&&
            (result==VA::Void?frame.returns==0:frame.returns!=0);
    }
#include "sema/native_strict_view_expressions.inc"
