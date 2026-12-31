// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "sema/analyzer.h"
#include "sema/semantic_graph.h"
#include "sema/entity_records.h"
#include "sema/expression_facts.h"
#include "syntax/ast.h"

namespace sema::strict_range {
using namespace syntax;
// A genuine language descriptor primary. Never complete a specialization,
// create a backing array, extend a lifetime or authorize an emitted call.
template<class Source,class Audit>
class ListDeclarations {
    Source& s;
    struct View {
        const ClassEntity* cls=nullptr;
        const Binding* pointer=nullptr;
        const Binding* count=nullptr;
        const Binding* width=nullptr;
        const Binding* iterator=nullptr;
        const FunctionEntity* size=nullptr;
        const FunctionEntity* first=nullptr;
        const FunctionEntity* last=nullptr;
    } view_;
    static bool token(const DeclSpecifier& x,TokenKind k) {
        return x.kind==DeclSpecKind::Keyword&&x.keyword==k&&!x.operand;
    }
    static bool named(const DeclSpecifier& x,const Identifier* id) {
        return x.kind==DeclSpecKind::Name&&Source::expected_param_name(x.name,id);
    }
    bool immutable(const Type* type,const Type* t,TypeKind k) {
        return s.checked_type(type)&&type->kind==k&&!type->cv&&s.checked_type(type->element)&&
            type->element->cv==kConst&&s.same_type(type->element->unqualified,t);
    }
    bool count_type(const ClassEntity* c,const DeclSpecifier& written,const Type* t) {
        if(written.kind!=DeclSpecKind::Name||!Source::plain_name(written.name)||written.name->qualified()||
           !s.checked_type(t)||t->kind!=TypeKind::Fundamental||t->cv||
           t->fundamental!=FundamentalType::UnsignedLongInt||t->target!=target_model::Target::Linux||
           FundamentalTypeSize(t->fundamental,t->target)!=8)return false;
        const auto* id=written.name->last().identifier;
        if(s.graph_.names.find(c->scope,id)||s.graph_.names.find(c->scope->parent,id))return false;
        const auto* entry=s.graph_.names.find(c->owner,id);
        const auto* b=entry&&!entry->value?entry->type:nullptr;
        if(!b||b->declared_in!=c->owner||b->kind!=BindingKind::TypeAlias||b->aligned_alias||
           !b->entity||b->entity->kind!=EntityKind::Typedef||!s.same_type(b->type,b->entity->type)||
           !s.same_type(b->type,t))return false;
        if(!b->introduced_by_using)return b->entity->owner==c->owner;
        const auto* global=s.graph_.names.find(s.graph_.global,id);
        const auto* original=global&&!global->value?global->type:nullptr;
        return original&&original->entity==b->entity&&original->declared_in==s.graph_.global&&
            original->kind==BindingKind::TypeAlias&&!original->aligned_alias&&s.same_type(original->type,t);
    }
    bool field(View& v,const Decl& decl,unsigned index) {
        if(decl.kind!=DeclKind::Simple)return false;
        const auto& d=static_cast<const SimpleDecl&>(decl);
        const auto* c=v.cls;
        const auto* m=index?c->last_member:c->members;
        if(!m||m->ordinal!=index||m->access!=Access::Private||m->bit_field||m->packed||m->overlapping||
           !m->variable||m->variable->kind!=EntityKind::Variable||d.attributes||d.decomposition||
           d.declarators.size!=1||d.specifiers.size!=(index?1u:2u))return false;
        const auto& x=d.declarators[0];const auto* b=x.declared;
        const auto* item=static_cast<const VariableEntity*>(m->variable);
        const auto* e=item->name?s.graph_.names.find(c->scope,item->name):nullptr;
        if(!b||b->kind!=BindingKind::Variable||!e||e->value!=b||b->entity!=item||b->name!=item->name||
           b->access!=Access::Private||b->declared_in!=c->scope||b->hidden||b->invisible||b->introduced_by_using||
           !s.binding_identity(b)||item->owner!=c->scope||!item->member||item->is_static||item->is_mutable||
           item->member_initializer||item->alignment_request||item->data_member!=m||x.initializer)return false;
        if(index) {
            if(!s.probe_name(x.declarator,b,c->scope,false)||!count_type(c,d.specifiers[0],item->type))return false;
            v.count=b;return true;
        }
        const auto* p=c->templ->head->parameters[0];
        if(!token(d.specifiers[0],TokenKind::KW_CONST)||!named(d.specifiers[1],p->name)||
           !s.cast_reference_declarator(x.declarator,TokenKind::OP_STAR,false,false)||
           x.declarator->name->last().identifier!=item->name||!immutable(item->type,p->type,TypeKind::Pointer))return false;
        v.pointer=b;return true;
    }
    bool alias(View& v,const Decl& decl,unsigned index) {
        if(decl.kind!=DeclKind::Alias)return false;
        const auto& a=static_cast<const AliasDecl&>(decl);
        const auto* c=v.cls;const auto* p=c->templ->head->parameters[0];
        const auto* b=a.declared;const auto* t=a.type;
        const auto* entry=a.name?s.graph_.names.find(c->scope,a.name):nullptr;
        if(!t||a.attributes||!entry||entry->type!=b||!b||b->name!=a.name||b->access!=Access::Public||
           b->kind!=BindingKind::TypeAlias||b->aligned_alias||b->introduced_by_using||b->declared_in!=c->scope||
           !b->entity||b->entity->kind!=EntityKind::Typedef||b->entity->owner!=c->scope||
           !s.same_type(b->type,b->entity->type))return false;
        if(!index)return s.selector_member(c,a,p);
        if(index==3) {
            if(t->specifiers.size!=1||!s.selector_empty_declarator(t->declarator)||
               !count_type(c,t->specifiers[0],b->type)||!s.same_type(b->type,v.count->type))return false;
            v.width=b;return true;
        }
        const bool ptr=index>3;
        if(t->specifiers.size!=2||!token(t->specifiers[0],TokenKind::KW_CONST)||!named(t->specifiers[1],p->name)||
           !s.cast_reference_declarator(t->declarator,ptr?TokenKind::OP_STAR:TokenKind::OP_AMP,true,false)||
           !immutable(b->type,p->type,ptr?TypeKind::Pointer:TypeKind::LValueReference))return false;
        if(index==5)v.iterator=b;
        return true;
    }
    bool qualifier(const Declarator* fn,const FunctionEntity* f,bool cv) {
        if(!fn||fn->suffixes.size!=1||fn->nested||fn->attributes||fn->abstract||
           fn->c_prototype_star||fn->c_nested_type_attributes||fn->pack!=PackPosition::None)return false;
        const auto& suffix=fn->suffixes[0];
        const auto* params=suffix.parameters;
        if(suffix.kind!=DeclaratorSuffixKind::Function||!params||params!=f->parameters||
           params->has_defaults||params->ellipsis||params->parameters.size!=f->type->param_count||
           suffix.qualifiers.size!=(cv?2u:1u))return false;
        const auto& first=suffix.qualifiers[0];
        if(cv&&(first.kind!=FunctionQualifierKind::Cv||first.token!=TokenKind::KW_CONST))return false;
        const auto& nt=suffix.qualifiers[cv?1:0];
        return nt.kind==FunctionQualifierKind::Noexcept&&!nt.noexcept_operand&&!nt.has_operand;
    }
    bool signature(const FunctionEntity* f) {
        const auto* t=f->type;
        const auto* sig=f->signature;
        // A nontemplate member's redeclaration signature erases the
        // return. Noexcept is checked on the definition, not inferred
        // from the overload key.
        if(!s.checked_type(t)||!s.checked_type(sig)||t->kind!=TypeKind::Function||sig->kind!=TypeKind::Function||
           t->target!=target_model::Target::Linux||sig->target!=t->target||sig->cv||sig->variadic||
           sig->param_count!=t->param_count||sig->function_cv!=t->function_cv||sig->ref!=t->ref||
           (f->templated?!s.same_type(sig->element,t->element):!IsVoid(sig->element)))return false;
        if(t->param_count>2||(t->param_count&&(!t->params||!sig->params)))return false;
        for(unsigned i=0;i<t->param_count;++i)if(!s.same_type(sig->params[i],t->params[i]))return false;
        return true;
    }
    bool method(const ClassEntity* c,const Binding* b,const FunctionEntity* f,const FunctionBody& body,
                const Declarator* fn,uint32_t loc,bool ctor) {
        if(!s.inert_record_member(c,b,f,loc,false,true)||f->constructor!=ctor||f->templated||!f->member||
           f->is_operator||f->constraint_predicate||f->contracts||f->default_arguments||f->explicit_object||
           f->template_parameters||f->is_static||s.graph_.throw_specification(f)||!signature(f))
            return false;
        const auto* t=f->type;
        const auto* scope=f->scope;
        const auto* block=scope?scope->children:nullptr;
        if(t->kind!=TypeKind::Function||t->cv||t->variadic||t->param_count||t->function_cv!=(ctor?0:kConst)||
           t->target!=target_model::Target::Linux||!qualifier(fn,f,!ctor)||!fn->pointers.empty()||
           !scope||scope->kind!=ScopeKind::Function||scope->parent!=c->scope||scope->entity!=f||scope->bindings||
           !block||block->kind!=ScopeKind::Block||block->parent!=scope||block->bindings||block->children||
           block->next_sibling||f->body!=&body||!body.body||body.try_block||body.reserved_call||
           bool(body.ctor_initializer)!=ctor||body.body->items.size!=unsigned(!ctor)||body.body->selection_init||
           body.body->function_body_syntax!=(ctor?0:kOrdinaryReturn))return false;
        const auto* entry=s.graph_.names.find(c->scope,f->name);
        return entry&&entry->functions&&entry->functions->binding==b&&!entry->functions->next;
    }
    bool constructor(const View& v,const Decl& d) {
        if(d.kind!=DeclKind::SpecialMember)return false;
        const auto& ctor=static_cast<const SpecialMemberDecl&>(d);
        const auto* f=s.function(ctor.declared);
        if(!method(v.cls,ctor.declared,f,ctor.body,ctor.declarator,d.location,true)||
           !IsVoid(f->type->element)||ctor.attributes||!ctor.definition||ctor.initializer||
           ctor.specifiers.size!=1||!token(ctor.specifiers[0],TokenKind::KW_CONSTEXPR)||
           ctor.declarator->name!=ctor.name||!s.expected_param_name(ctor.name,v.cls->name))return false;
        const auto& items=ctor.body.ctor_initializer->initializers;
        if(items.size!=2)return false;
        for(unsigned i=0;i<2;++i) {
            const auto& x=items[i];
            if(x.braced||x.pack||x.list||x.arguments.size!=1||
               !s.expected_param_name(x.name,(i?v.count:v.pointer)->name))return false;
            const auto* arg=x.arguments[0];
            if(i) {
                if(!s.iterator_literal(arg,"0"))return false;
            } else if(!arg||arg->facts||arg->kind!=ExprKind::KeywordLiteral||
                      static_cast<const KeywordLiteralExpr*>(arg)->keyword!=TokenKind::KW_NULLPTR)return false;
        }
        return true;
    }
    bool empty(const View& v,const Expr* e) {
        const auto* cmp=s.iterator_binary(e,TokenKind::OP_EQ);
        return cmp&&s.iterator_id(cmp->left,v.count->name)&&s.iterator_literal(cmp->right,"0");
    }
    bool accessor(View& v,const Decl& decl,unsigned index) {
        if(decl.kind!=DeclKind::Function)return false;
        const auto& d=static_cast<const FunctionDecl&>(decl);
        const auto* f=s.function(d.declared);
        if(!method(v.cls,d.declared,f,d.body,d.declarator,d.location,false)||
           d.attributes||!s.probe_name(d.declarator,d.declared,v.cls->scope,true)||d.specifiers.size!=2||
           !token(d.specifiers[0],TokenKind::KW_CONSTEXPR))return false;
        const auto* t=f->type->element;
        const auto& spec=d.specifiers[1];
        const auto* value=s.inert_return(d.body.body->items[0]);
        if(!value||value->facts||!s.checked_type(t)||t->cv)return false;
        if(index==0) {
            v.size=f;
            return named(spec,v.width->name)&&s.same_type(t,v.width->type)&&s.iterator_id(value,v.count->name);
        }
        if(index==1)return token(spec,TokenKind::KW_BOOL)&&t->kind==TypeKind::Fundamental&&
            t->fundamental==FundamentalType::Bool&&empty(v,value);
        if(!named(spec,v.iterator->name)||!s.same_type(t,v.iterator->type)||!s.same_type(t,v.pointer->type))return false;
        if(index==2)v.first=f;
        if(index!=3)return s.iterator_id(value,v.pointer->name);
        if(value->kind!=ExprKind::Conditional)return false;
        v.last=f;
        const auto& cond=static_cast<const ConditionalExpr&>(*value);
        const auto* sum=s.iterator_binary(cond.else_expr,TokenKind::OP_PLUS);
        return sum&&empty(v,cond.condition)&&s.iterator_id(cond.then_expr,v.pointer->name)&&
            s.iterator_id(sum->left,v.pointer->name)&&s.iterator_id(sum->right,v.count->name);
    }
    bool descriptor(const TemplateDecl& t,const Scope* owner) {
        const auto& decl=static_cast<const ClassDecl&>(*t.declaration);
        const auto* w=decl.specifier.kind==DeclSpecKind::Class?decl.specifier.class_specifier:nullptr;
        if(view_.cls||!w||w->members.size!=15||w->key!=TokenKind::KW_CLASS)return false;
        const auto* c=s.inert_record_primary(t,owner,w,1,false,TokenKind::KW_CLASS);
        if(!c||!s.isolated_at(owner,c->templ->definition_ordinal)||!Audit::descriptor(s.analyzer_,c)||!c->user_declared_constructor||c->empty||!c->not_aggregate||
           c->member_count!=2||!c->members||c->members->next!=c->last_member||!c->last_member||
           c->last_member->next)return false;
        View v{c};const auto& m=w->members;
        for(const auto* d:m)if(!d||!s.step(d->location))return false;
        if(!field(v,*m[0],0)||!field(v,*m[1],1)||m[2]->kind!=DeclKind::Access||
           static_cast<const AccessDecl*>(m[2])->access!=TokenKind::KW_PUBLIC)return false;
        for(unsigned i=0;i<6;++i)if(!alias(v,*m[i+3],i))return false;
        if(!constructor(v,*m[9]))return false;
        for(unsigned i=0;i<5;++i)if(!accessor(v,*m[i+10],i))return false;
        if(!s.inert_class_templates_.insert(c).second)return false;
        view_=v;
        ++s.out_.lookup_identity_checks;
        return true;
    }
    bool access(const Expr* e,const Binding* arg,const FunctionEntity* op) {
        if(!e||e->kind!=ExprKind::Call||e->facts)return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        if(!call.arguments.empty()||!call.callee||call.callee->kind!=ExprKind::Member||call.callee->facts)return false;
        const auto& member=static_cast<const MemberExpr&>(*call.callee);
        return member.op==TokenKind::OP_DOT&&s.iterator_id(member.base,arg->name)&&s.expected_param_name(member.member,op->name);
    }
    bool wrapper(const FunctionDecl& d,const FunctionEntity* f,const TemplateParameterEntity* p,const Binding* arg) {
        const auto* fn=d.declarator;
        if(f->owner!=view_.cls->owner||!f->exception_spec||!f->nothrow||!qualifier(fn,f,false)||
           !immutable(f->type->element,p->type,TypeKind::Pointer)||
           !s.cast_reference_declarator(fn,TokenKind::OP_STAR,false,true)||d.specifiers.size!=3||
           !token(d.specifiers[1],TokenKind::KW_CONST)||!named(d.specifiers[2],p->name)||
           d.body.body->items.size!=1)return false;
        const auto* op=f->name==view_.first->name?view_.first:f->name==view_.last->name?view_.last:nullptr;
        return op&&access(s.inert_return(d.body.body->items[0]),arg,op);
    }
    const Expr* operand(const Expr* e,TokenKind op) {
        const auto* u=e&&e->kind==ExprKind::Unary&&!e->facts?static_cast<const UnaryExpr*>(e):nullptr;
        return u&&u->op==op&&!u->alternative?u->operand:nullptr;
    }
    bool reduction(const FunctionDecl& d,const FunctionEntity* f,const TemplateParameterEntity* p,const Binding* arg,const Scope* scope) {
        const auto& items=d.body.body->items;
        const bool compare=arg->next!=nullptr;
        if(f->exception_spec||f->nothrow||!s.same_type(f->type,f->signature)||
           !s.same_type(f->type->element,p->type)||d.specifiers.size!=2||!named(d.specifiers[1],p->name)||
           !s.iterator_name(d.declarator,true)||d.declarator->suffixes[0].kind!=DeclaratorSuffixKind::Function||
           !d.declarator->suffixes[0].qualifiers.empty()||items.size!=(compare?2u:1u))return false;
        const auto* value=s.inert_return(items[compare?1:0]);
        if(compare) {
            const auto* guard=s.inert_branch(items[0]);
            if(!guard||!access(operand(guard->condition.expression,TokenKind::OP_LNOT),arg,view_.size)||
               !s.iterator_trap(guard->then_branch,scope,f->definition_ordinal))return false;
            value=operand(value,TokenKind::OP_STAR);
        }
        if(!value||value->kind!=ExprKind::Call||value->facts)return false;
        const auto* call=static_cast<const CallExpr*>(value);
        const auto& args=call->arguments;
        if(!compare)return args.size==2&&s.iterator_id(args[0],arg->name)&&s.range_.default_extremum(f,call);
        return args.size==3&&access(args[0],arg,view_.first)&&access(args[1],arg,view_.last)&&
            s.iterator_id(args[2],arg->next->name)&&s.range_.extremum(f,call);
    }
    bool descriptor_name(const Name* n,const FunctionEntity* f) {
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier)return false;
        if(n->components.size==1)return f->owner==view_.cls->owner;
        if(n->components.size!=2)return false;
        const auto* prefix=n->components[0].identifier;
        if(!prefix||s.invoke_namespace(s.graph_.global,n->components[0],f->definition_ordinal)!=view_.cls->owner)return false;
        for(const auto* scope=f->scope;scope!=s.graph_.global;scope=scope->parent)
            if(!s.isolated_at(scope,f->definition_ordinal)||!s.step(n->location)||s.graph_.names.find(scope,prefix))return false;
        return true;
    }
    bool observe(const TemplateDecl& t,const Scope* owner) {
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        const auto* b=d.declared;const auto* f=s.function(b);
        if(!f||f->owner!=owner||!s.isolated_at(owner,f->definition_ordinal)||!f->name||!f->is_constexpr||f->is_consteval||!f->templated||f->member||
           f->instantiated||f->primary||PatternOf(f)||ArgumentsOf(f)||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->instantiation!=FactState::NotStarted||
           !f->defined||f->unanalyzed_body||f->definition_location!=d.location+1||!f->inline_member||!f->is_inline||
           f->deleted||f->used||f->definition_demanded||f->demand_node||f->demands||f->last_demand||f->contracts||
           f->default_arguments||f->constraint_predicate||f->is_operator||f->is_static||f->explicit_object||
           f->noexcept_pending||s.graph_.throw_specification(f)||f->internal_linkage||f->c_linkage||
           f->builtin!=BuiltinFunction::None||!s.explicit_abi_supported(f)||b->kind!=BindingKind::Function||
           b->name!=f->name||b->declared_in!=owner||b->introduced_by_using||b->invisible||b->hidden||
           !s.same_type(b->type,f->type)||!signature(f))return false;
        const auto* ty=f->type;const auto* h=HeadOf(f);const auto* fn=d.declarator;
        if(!h||!h->parameters||h->count!=t.parameters->parameters.size||h->count>2||!h->count||
           h->trailing_pack!=h->count||!f->template_parameters||f->template_parameters->parent!=owner||
           !f->scope||f->scope->kind!=ScopeKind::Function||f->scope->parent!=f->template_parameters||f->scope->entity!=f||
           f->templ->trailing_result||f->templ->definition_type||ty->kind!=TypeKind::Function||ty->cv||ty->function_cv||
           ty->target!=target_model::Target::Linux||ty->variadic||ty->param_count!=h->count||!ty->params||
           !fn||!s.expected_param_name(fn->name,f->name)||fn->suffixes.size!=1||
           !f->parameters||f->parameters!=fn->suffixes[0].parameters||f->parameters->has_defaults||
           f->parameters->ellipsis||f->parameters->parameters.size!=h->count||d.attributes||d.specifiers.empty()||
           !token(d.specifiers[0],TokenKind::KW_CONSTEXPR)||f->body!=&d.body||d.body.try_block||
           d.body.ctor_initializer||d.body.reserved_call||!d.body.body||d.body.body->selection_init)return false;
        const auto* block=f->scope->children;
        if(!block||block->next_sibling||block->kind!=ScopeKind::Block||block->parent!=f->scope||
           block->bindings||block->directives)return false;
        const auto* scope=block;
        if(h->count==2) {
            for(unsigned i=0;i<2;++i) {
                const auto* sub=scope->children;
                if(!sub||sub->parent!=scope||sub->kind!=ScopeKind::Block||
                   sub->directives||sub->bindings||sub->next_sibling)return false;
                scope=sub;
            }
        }
        if(scope->children)return false;
        const auto* p=h->parameters[0];const auto* arg=f->scope->bindings;
        const auto* form=s.invocation_instance(ty->params[0],1);
        if(!form||form->templ->pattern!=view_.cls||!form->templ->primary_arguments||
           form->templ->definition||form->templ->definition_state!=FactState::NotStarted||
           !p||!s.same_type(form->templ->arguments[0],p->type))return false;
        const ConstraintPredicate* predicate=nullptr;
        if(!Audit::constraint(s.analyzer_,f,predicate)||predicate)return false;
        const auto* a=arg;
        for(unsigned i=0;i<h->count;++i) {
            const auto* q=h->parameters[i];const auto* actual=f->parameters->parameters[i];
            if(!q||q->owner!=f->template_parameters||!s.selector_type_head(t.parameters->parameters[i],q,
               f->template_parameters,i,false,h->defaults?h->defaults[i]:nullptr,h->default_values?h->default_values[i]:nullptr)||
               !a||!actual||actual->explicit_object||actual->default_argument||actual->specifiers.size!=1||
               !s.probe_name(actual->declarator,a,f->scope,false)||!s.exchange_parameter(f->scope,a,a->name,ty->params[i])||
               !a->dependent)return false;
            if(!i) {
                const auto& spec=actual->specifiers[0];
                const auto* name=spec.kind==DeclSpecKind::Name?spec.name:nullptr;
                if(!descriptor_name(name,f)||
                   !s.invoke_component(name->last(),1)||name->last().identifier!=view_.cls->name||
                   !s.selector_written_type_arg(name->last().arguments[0],p->name)||
                   s.graph_.names.find(f->template_parameters,view_.cls->name)||
                   (!s.record_formations_.contains(form)&&form->templ->specialization_location!=name->last().location))
                    return false;
            }else if(!named(actual->specifiers[0],q->name)||!s.same_type(q->type,ty->params[i]))return false;
            a=a->next;
        }
        if(a)return false;
        const auto* entry=s.graph_.names.find(owner,f->name);bool seen=false;
        for(const auto* node=entry?entry->functions:nullptr;node;node=node->next) {
            if(!s.step(d.location))return false;
            if(s.function(node->binding)!=f)continue;
            if(seen||node->binding!=b)return false;
            seen=true;
        }
        if(!seen||!(f->exception_spec?h->count==1&&wrapper(d,f,p,arg):reduction(d,f,p,arg,scope)))return false;
        auto [it,first]=s.record_formations_.emplace(form,0);
        if(!first&&++it->second>=UINT8_MAX)return false;
        if(!s.range_.register_view(f))return false;
        ++s.out_.lookup_identity_checks;
        return true;
    }
public:
    explicit ListDeclarations(Source& source):s(source) {}
    bool declaration(const TemplateDecl& t,const Scope* owner) {
        if(!owner||owner->kind!=ScopeKind::Namespace||!t.parameters||TemplateConstraint(t)||
           t.kind!=DeclKind::Template||!t.declaration||s.summaries_||s.unexpected_enrolled_||
           s.expected_provider_witness_||s.allocation_role_||s.analyzer_.c_source())return false;
        if(t.declaration->kind==DeclKind::Class)return descriptor(t,owner);
        return view_.cls&&t.declaration->kind==DeclKind::Function&&
            t.parameters->parameters.size<=2&&s.step(t.location)&&observe(t,owner);
    }
};
}
