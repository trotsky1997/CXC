// SPDX-License-Identifier: Apache-2.0
// Exact storage, default initializers, dependent limits, policy aliases
// and signatures. This checks declarations, not the safety of a future
// pointer value or of a subsequent element access.
    enum class VA {Bad, Void, Null, View, Size, Unit, Pointer, Output, Element, Ref, Bool, Number};
    VA view_type(const Type* t) {
        using F=FundamentalType;
        if(!checked_type(t)||t->cv||t->target!=target_model::Target::Linux)return VA::Bad;
        if(t->kind==TypeKind::Fundamental) {
            if(t->fundamental==F::Bool)return VA::Bool;
            if(t->fundamental==F::Void)return VA::Void;
            if(t->fundamental==F::NullptrT)return VA::Null;
            if(t->fundamental==F::Int)return VA::Number;
            if(wide_unsigned(t))return VA::Size;
        }
        if(same_type(t,views_.unit->type))return VA::Unit;
        if(same_type(t,views_.pattern->type))return VA::View;
        if(unit_pointer(t,views_.unit->type))return VA::Pointer;
        if(t->kind==TypeKind::LValueReference&&checked_type(t->element)) {
            const auto* item=t->element;
            if(same_type(item,views_.pattern->type))return VA::Output;
            if(same_type(item,views_.unit->type))return VA::Element;
            if(item->cv==kConst&&same_type(item->unqualified,views_.unit->type))return VA::Ref;
        }
        return VA::Bad;
    }
    static bool view_keyword(const Expr* e,TokenKind k) {
        return e&&!e->facts&&e->kind==ExprKind::KeywordLiteral&&static_cast<const KeywordLiteralExpr*>(e)->keyword==k;
    }
    static bool view_named(const DeclSpecifier& spec,const Identifier* id) {
        return spec.kind==DeclSpecKind::Name&&expected_param_name(spec.name,id);
    }
    bool view_width(const DeclSpecifier& spec,const Type* t,bool offset=false) {
        const auto* n=spec.kind==DeclSpecKind::Name?spec.name:nullptr;
        if(!plain_name(n)||n->qualified()||n->typename_keyword)return false;
        const auto* slot=graph_.names.find(views_.primary->owner,n->last().identifier);
        const auto* b=slot?slot->type:nullptr;
        if(!b||slot->functions||slot->value||b->kind!=BindingKind::TypeAlias||!b->introduced_by_using||
           b->hidden||b->invisible||!binding_identity(b)||!same_type(t,b->type)||t->cv)return false;
        if(offset)return wide_signed(t);
        if(!wide_unsigned(t))return false;
        if(views_.width_name)return views_.width_name==b->name&&same_type(views_.width,t);
        views_.width_name=b->name;
        views_.width=t;
        return true;
    }
    bool view_storage(const Decl* d,const DataMember* member,unsigned role) {
        using K=TokenKind;
        if(!d||d->kind!=DeclKind::Simple)return false;
        const auto& s=static_cast<const SimpleDecl&>(*d);
        if(s.attributes||s.decomposition||s.declarators.size!=1||s.specifiers.size!=(role==0?2u:role==1?1u:3u))
            return false;
        const auto& x=s.declarators[0];
        const auto* b=x.declared;
        const auto* block=views_.pattern->scope;
        const auto* a=x.declarator;
        const auto* init=x.initializer;
        if(!b||!binding_identity(b)||b->kind!=BindingKind::Variable||!b->entity||b->entity->kind!=EntityKind::Variable||
           !b->name||b->declared_in!=block||b->hidden||b->invisible||b->introduced_by_using||
           b->access!=(role==2?Access::Public:Access::Private)||!a||!expected_param_name(a->name,b->name)||
           !init||init->kind!=InitializerKind::Assign||!init->arguments.empty()||!init->expression)return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        const auto* e=graph_.names.find(block,b->name);
        if(!e||e->value!=b||e->type||e->functions||v->owner!=block||v->name!=b->name||
           !same_type(b->type,v->type)||v->is_static!=(role==2)||v->is_constexpr!=(role==2)||v->is_constinit||
           v->is_mutable||v->is_thread_local||v->bit_field||v->constructor||v->alignment_request||
           v->is_extern||v->structured_binding)return false;
        if(role==2) {
            if(!search_scalar_declarator(a)||!search_word(s.specifiers[0],K::KW_STATIC)||
               !search_word(s.specifiers[1],K::KW_CONSTEXPR)||b->type->cv!=kConst||
               !view_width(s.specifiers[2],b->type->unqualified)||!iterator_id(init->expression,views_.no_match))
                return false;
            views_.invalid=b->name;
            return true;
        }
        if(!member||member->variable!=v||member->access!=Access::Private||member->bit_field||member->packed||
           member->overlapping||member->offset||member->ordinal!=role)return false;
        if(!role) {
            if(!search_word(s.specifiers[0],K::KW_CONST)||!view_named(s.specifiers[1],views_.unit->name)||
               !cast_reference_declarator(a,K::OP_STAR,false,false)||view_type(b->type)!=VA::Pointer||
               !view_keyword(init->expression,K::KW_NULLPTR))return false;
            views_.pointer=b;
        }else {
            if(member->next||!search_scalar_declarator(a)||!view_width(s.specifiers[0],b->type)||
               !iterator_literal(init->expression,"0"))return false;
            views_.count=b;
        }
        return true;
    }
    bool view_constants(const Decl* d) {
        using K=TokenKind;
        if(!d||d->kind!=DeclKind::Simple)return false;
        const auto& s=static_cast<const SimpleDecl&>(*d);
        if(s.attributes||s.decomposition||!s.declarators.empty()||s.specifiers.size!=1||
           s.specifiers[0].kind!=DeclSpecKind::Enum)return false;
        const auto* spec=s.specifiers[0].enum_specifier;
        if(!spec||spec->attributes||spec->name||!spec->has_body||spec->scoped||spec->enumerators.size!=2||
           !expected_param_name(invocation_name(spec->underlying),views_.width_name))return false;
        const EnumEntity* en=nullptr;
        for(unsigned i=0;i<2;++i) {
            const auto& value=spec->enumerators[i];
            const auto* block=views_.pattern->scope;
            const auto* e=value.name?graph_.names.find(block,value.name):nullptr;
            const auto* b=e?e->value:nullptr;
            // The unscoped enum injects public enumerator bindings at
            // this private lexical point, before the public separator.
            if(!b||e->type||e->functions||b->kind!=BindingKind::Enumerator||b->declared_in!=block||
               !b->entity||b->entity->kind!=EntityKind::Enumerator||b->access!=Access::Public||
               !binding_identity(b)||b->name!=value.name)return false;
            const auto* v=static_cast<const EnumeratorEntity*>(b->entity);
            if(!v->enumeration||v->owner!=block||v->argument||v->extended_value||v->name!=value.name||
               (en&&en!=v->enumeration))return false;
            en=v->enumeration;
            if(!en->defined||en->scoped||!en->fixed||en->definition!=spec||en->owner!=block||
               !same_type(en->underlying,views_.width)||!same_type(en->type,v->type))return false;
            const auto* arg=value.value;
            if(!i) {
                const auto* div=iterator_binary(arg,K::OP_DIV);
                if(!div||!div->right||div->right->facts||div->right->kind!=ExprKind::Sizeof||!v->value_dependent)return false;
                const auto& sz=static_cast<const SizeofExpr&>(*div->right);
                if(sz.operand||!expected_param_name(invocation_name(sz.type),views_.unit->name))return false;
                arg=div->left;
                views_.limit=v->name;
            }else views_.no_match=v->name;
            if(!arg||arg->kind!=ExprKind::Cast||arg->facts)return false;
            const auto& cast=static_cast<const CastExpr&>(*arg);
            if(cast.cast!=K::KW_STATIC_CAST||!expected_param_name(invocation_name(cast.type),views_.width_name)||
               !cast.operand||cast.operand->facts)return false;
            if(!i) {
                if(!iterator_literal(cast.operand,"9223372036854775807L"))return false;
            }else {
                if(cast.operand->kind!=ExprKind::Unary)return false;
                const auto& minus=static_cast<const UnaryExpr&>(*cast.operand);
                if(minus.op!=K::OP_MINUS||minus.alternative||!iterator_literal(minus.operand,"1"))return false;
            }
        }
        return true;
    }
    bool view_member_alias(const Decl* d,unsigned i) {
        using K=TokenKind;
        const auto* b=unit_alias(d,views_.pattern);
        if(!b||!checked_type(b->type))return false;
        const auto* type=static_cast<const AliasDecl*>(d)->type;
        const auto* n=invocation_name(type);
        if(i==0) {
            if(!view_policy(n,views_.unit->name)||!same_type(b->type,views_.dependent->type))return false;
            views_.policy_name=b->name;
            return true;
        }
        if(i==1) {
            if(!n||!n->typename_keyword||n->global||n->components.size!=2||
               !invoke_component(n->components[0],0)||n->components[0].identifier!=views_.policy_name||
               !invoke_component(n->last(),0)||n->last().identifier!=units_.family->scope->bindings->name||
               b->type->kind!=TypeKind::TemplateParameter||!b->type->entity||
               b->type->entity->kind!=EntityKind::TemplateParameter)return false;
            const auto* param=static_cast<const TemplateParameterEntity*>(b->type->entity);
            return param->name==n->last().identifier&&!param->non_type&&!param->expression&&
                same_type(param->qualifier,views_.dependent->type);
        }
        if(i>=8) {
            if(type->specifiers.size!=1||!selector_empty_declarator(type->declarator)||
               !view_width(type->specifiers[0],b->type,i==9))return false;
            if(i==8)views_.size_name=b->name;
            return true;
        }
        const bool ref=i==4||i==5;
        if(i==5)views_.ref_name=b->name;
        return type->specifiers.size==2&&search_word(type->specifiers[0],K::KW_CONST)&&
            view_named(type->specifiers[1],views_.unit->name)&&
            cast_reference_declarator(type->declarator,ref?K::OP_AMP:K::OP_STAR,true,false)&&
            view_type(b->type)==(ref?VA::Ref:VA::Pointer);
    }
#include "sema/native_strict_view_methods.inc"
    bool view_members(const ClassSpecifier& w) {
        const auto* fields=views_.pattern->members;
        if(!fields||!view_storage(w.members[0],fields,0)||!view_storage(w.members[1],fields->next,1)||
           !view_constants(w.members[2])||!w.members[6]||w.members[6]->kind!=DeclKind::Access||
           static_cast<const AccessDecl*>(w.members[6])->access!=TokenKind::KW_PUBLIC)return false;
        for(unsigned i=0;i<10;++i)
            if(!view_member_alias(w.members[7+i],i))return false;
        if(!view_storage(w.members[17],nullptr,2))return false;
        for(unsigned i=3;i<w.members.size;++i) {
            if(i>=6&&i<18)continue;
            const auto* d=w.members[i];
            if(!d||!step(d->location))return false;
            if(i>=18&&i<22) {
                if(d->kind!=DeclKind::SpecialMember||
                   !view_constructor(static_cast<const SpecialMemberDecl&>(*d),i-18))return false;
            }else if(d->kind!=DeclKind::Function||
                     !view_function(static_cast<const FunctionDecl&>(*d),i<6,
                                    i+5>=w.members.size?i+6-w.members.size:0))return false;
        }
        return views_.failure!=nullptr;
    }
