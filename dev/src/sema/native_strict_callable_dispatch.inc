// SPDX-License-Identifier: Apache-2.0
// An unevaluated callable can occur in a type operand, including an
// expression which never reaches the demand list. Reconcile every key
// with its originating class declaration. No runtime call is granted.
    struct CallableSet {
        const ClassEntity* primary[2]={};
        const ClassEntity* transparent[2]={};
        const Scope* owner=nullptr;
        const FunctionEntity* invoke=nullptr;
        const ClassEntity* reference=nullptr;
        const Identifier* field=nullptr;
        const FunctionEntity* getter=nullptr;
        const ClassEntity* results[2]={};
        const FunctionEntity* makers[2]={};
        unsigned claims=0;
    } callable_;
#include "sema/native_strict_callable_compare.inc"
#include "sema/native_strict_callable_forward.inc"
#include "sema/native_strict_callable_reference.inc"
#include "sema/native_strict_callable_factory.inc"
    bool callable_class(const ClassEntity* c) const {
        if(!c)return false;
        const auto* primary=c->templ&&c->templ->pattern?c->templ->pattern:c;
        return primary==callable_.reference||primary==callable_.primary[0]||primary==callable_.primary[1];
    }
    bool callable_instance(const SpecializationKey& k,const Entity* e) {
        if(!callable_.owner)return true;
        if(k.primary==callable_.reference) {
            const unsigned i=unsigned(e!=callable_.results[0]);
            const auto* form=callable_.results[i];
            const unsigned mask=4u<<i;
            if(!form||form!=e||k.count!=1||k.arguments!=form->templ->arguments||!(callable_.claims&mask))return false;
            callable_.claims^=mask;
            return true;
        }
        for(unsigned i=0;i<2;++i) {
            const auto* c=callable_.transparent[i];
            if(k.primary!=callable_.primary[i]&&e!=c)continue;
            if(!c||e!=c||k.primary!=callable_.primary[i]||k.count!=1||
               k.arguments!=c->templ->arguments||!(callable_.claims&(1u<<i)))return false;
            callable_.claims^=1u<<i;
            return true;
        }
        return true;
    }
    bool callable_finish() {
        if(callable_.reference&&!callable_reconcile())return false;
        if(callable_.invoke) {
            const auto* f=callable_.invoke;
            const auto* e=graph_.names.find(f->owner,f->name);
            if(!e||e->type||e->tag||!e->functions||e->functions->next||function(e->functions->binding)!=f||
               e->functions->binding->introduced_by_using||e->functions->binding->ordinal!=f->definition_ordinal)return false;
        }
        for(unsigned i=0;i<2;++i)
            if(bool(callable_.primary[i])!=bool(callable_.transparent[i]))return false;
        return true;
    }
    bool callable_declaration(const TemplateDecl& t,const Scope* owner) {
        if(!tag_mode(owner)||!t.declaration||!t.parameters||t.kind!=DeclKind::Template||
           TemplateConstraint(t)||(callable_.owner&&owner!=callable_.owner))return false;
        if(t.declaration->kind==DeclKind::Class) {
            const auto& d=static_cast<const ClassDecl&>(*t.declaration);
            if(d.specifier.kind!=DeclSpecKind::Class||!d.specifier.class_specifier)return false;
            const auto& w=*d.specifier.class_specifier;
            if(t.parameters->parameters.empty())return callable_transparent(t,owner,w);
            if(w.key==TokenKind::KW_CLASS)return callable_reference(t,owner,w);
            return callable_compare(t,owner,w);
        }
        if(t.declaration->kind!=DeclKind::Function)return false;
        if(callable_.reference&&t.parameters->parameters.size==1)return callable_factory(t,owner);
        return t.parameters->parameters.size==2&&callable_invoke(t,owner);
    }
