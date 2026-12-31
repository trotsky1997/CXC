// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "sema/semantic_unit.h"
#include "sema/expression_facts.h"
#include "sema/conversions.h"
#include "sema/function_records.h"
#include "sema/template_records.h"
#include "sema/editor_walk.h"
#include "sema/native_expected_projection_plan.h"
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <utility>

namespace sema {
inline constexpr size_t kNativeExpectedSiteLimit=128;
template<class T> struct NativeExpectedRefObservation {
    T target=0,result=0;
    uint32_t form=0,rank=0;
    bool temporary=false,rvalue=false,initialization=false;
};
template<class E,class T,class P> struct NativeExpectedReturnSite {
    P point{};
    E expected_class=0,expected_primary=0,outer_ctor=0,outer_pattern=0,unexpected_class=0,
        unexpected_ctor=0,unexpected_pattern=0,guide=0,selected_guide=0,enumerator=0,dynamic=0;
    T value_type=0,error_type=0,operand_type=0,result_type=0;
    uint32_t category=0;
    bool error=false,initialization=false,constructor_body=false;
    const char* constructor_failure=nullptr;
    E storage_member=0,tag_member=0,active_member=0,source_parameter=0,selected_getter=0,record_copy=0;
    T active_type=0;
    uint32_t init_count=0,tag_bits=0;
    NativeExpectedRefObservation<T> result_argument,error_argument;
    // Requested source-only provider prerequisite, independent of the
    // previous Return/constructor observation; no ABI or lifetime admission.
    E provider=0,provider_parameter=0,inner_field=0,inner_parameter=0,inner_copy=0,
        expected_destructor=0,storage_destructor=0,record_destructor=0,unexpected_destructor=0;
    uint32_t provider_statement_count=0,inner_init_count=0,destructor_count=0;
    bool provider_attempted=false,provider_verified=false;
    const char* provider_failure=nullptr;
    const syntax::ValueStmt* provider_return=nullptr;
    const syntax::Expr* provider_enum=nullptr;
    const syntax::Expr* provider_dynamic=nullptr;
};
template<class E,class T,class P> struct NativeExpectedCallerSite {
    P point{};
    E caller=0,destination=0,callee=0,expected_class=0,tag=0,storage=0,boolean_getter=0,active_getter=0,
        active_member=0,leaf0=0,leaf1=0;
    T result_type=0;
    uint32_t read_count=0,guard_bit=0;
    bool verified=false,boolean_receiver_ref=false;
    const syntax::Expr* read_expressions[2]={}; // actual graph-local, not JSON
    const syntax::Expr* lexical_initializer=nullptr;
    const Scope* lexical_scope=nullptr;
    E lexical_dtors[3]={};
    unsigned lexical_ordinal=0;
    const char* failure=nullptr;
};

// One actual source-identity kernel. All matching uses real semantic
// pointers; the adapter only maps output fields after a match. Strict
// keeps pointers and never consumes a JSON identity or external report.
template<class Mapper,class E,class T,class P> class NativeExpectedSourceObserver {
public:
    using ExpectedReturnSite=NativeExpectedReturnSite<E,T,P>;
    using ExpectedCallerSite=NativeExpectedCallerSite<E,T,P>;
    using RefObservation=NativeExpectedRefObservation<T>;
    NativeExpectedSourceObserver(Mapper& mapper,const SemanticGraph* graph):mapper_(mapper),graph_(graph){}
    const std::vector<ExpectedReturnSite>& return_sites()const{return return_sites_;}
    const std::vector<ExpectedCallerSite>& caller_sites()const{return caller_sites_;}
    bool truncated()const{return expected_truncated_;}
    // Only the requested typed observer enrolls actual written function
    // bindings; the previous Strict diagnostic and ordinary caller plan do
    // not consume this new observation. Register direct Returns, including
    // those in a body with an extra statement, so failure is observable.
    void observe_provider_function(const FunctionEntity* fn) {
        if(!graph_||failed()||!fn||fn->member||!fn->defined||!fn->body||!fn->body->body||
           !fn->type||!fn->type->canonical||!fn->scope)return;
        const auto* cls=ClassOf(fn->type->canonical->element);
        const ExpectedPrimaryConstraintObservation* pair[2]={};
        if(!expected_pair(cls,pair))return;
        const auto& items=fn->body->body->items;
        if(items.size>kNativeExpectedSiteLimit){expected_truncated_=true;return;}
        for(const auto* item:items)if(item&&item->kind==syntax::StmtKind::Return) {
            const auto* stmt=static_cast<const syntax::ValueStmt*>(item);
            auto found=provider_functions_.find(stmt);
            if(found!=provider_functions_.end()){if(found->second!=fn)found->second=nullptr;continue;}
            if(provider_functions_.size()>=kNativeExpectedSiteLimit){expected_truncated_=true;return;}
            provider_functions_.emplace(stmt,fn);
        }
    }
    void observe_return(const syntax::ValueStmt& stmt) {
        if(!graph_||failed()||!stmt.value||!stmt.value->facts)return;
        const auto* e=stmt.value;const auto* f=e->facts;const auto* c=f->conversion;
        if(!c||!f->type||!c->constructor||!c->argument||c->after||c->ambiguous||
           c->form!=ConversionForm::Standard||!same(c->target,c->result))return;
        const auto* cls=ClassOf(c->target);
        const ExpectedPrimaryConstraintObservation* pair[2]={};
        if(!expected_pair(cls,pair))return;
        const auto* owner=cls->templ->pattern;const auto* outer=c->constructor;
        const auto* old=member_pattern(outer,cls,pair[0]->pattern,pair[0]->copy);
        if(!old||!outer->type||!outer->type->canonical||outer->type->canonical->param_count!=1)return;
        const auto* arg_type=outer->type->canonical->params[0];
        if(!reference_argument(c->argument,arg_type,f->type))return;
        ExpectedReturnSite row;
        row.error=!same(f->type,pair[0]->argument);
        const UnexpectedConstraintObservation* error_owner=nullptr;
        const UnexpectedGuideObservations::Selected* selected=nullptr;
        const FunctionEntity* inner=nullptr;const FunctionEntity* inner_pattern=nullptr;
        const Entity* enum_value=nullptr;const Entity* dynamic=nullptr;
        const syntax::Expr* enum_expr=nullptr;const syntax::Expr* dynamic_expr=e;
        const Conversion* error_ref=nullptr;
        if(row.error) {
            const auto* uc=ClassOf(f->type);
            if(!uc||e->kind!=syntax::ExprKind::FunctionalCast||f->category!=ValueCategory::PRValue||
               !f->entity||f->entity->kind!=EntityKind::Function)return;
            for(const auto& x:graph_->unexpected_constraint_observations.rows()) {
                if(x.owner!=uc||!same(x.argument,pair[1]->argument)||!x.complete_suffix||
                   x.consumed!=1||x.consumed_member!=x.selected||x.prior_demands||x.prior_storage_read||
                   x.new_demands!=x.consumed||!x.pattern||!x.copy)continue;
                if(error_owner)return;error_owner=&x;
            }
            if(!error_owner)return;
            inner=static_cast<const FunctionEntity*>(f->entity);
            inner_pattern=member_pattern(inner,uc,error_owner->pattern,error_owner->copy);
            if(!inner_pattern||!inner->type||!inner->type->canonical||inner->type->canonical->param_count!=1)return;
            const auto& cast=static_cast<const syntax::FunctionalCastExpr&>(*e);
            if(cast.braced||cast.aggregate||cast.arguments.size!=1)return;
            const auto* arg=cast.arguments[0];
            if(!arg||arg->kind!=syntax::ExprKind::FunctionalCast||!arg->facts||
               arg->facts->category!=ValueCategory::PRValue||!same(arg->facts->type,pair[1]->argument))return;
            error_ref=arg->facts->conversion;
            if(!reference_argument(error_ref,inner->type->canonical->params[0],arg->facts->type))return;
            const auto& tmp=static_cast<const syntax::FunctionalCastExpr&>(*arg);
            const auto* list=tmp.braced;
            if(!list||tmp.aggregate||list->elements.size!=2||list->designators||list->has_c_designators||
               list->union_member)return;
            const auto* en=list->elements[0];const auto* ix=list->elements[1];
            const auto* record=ClassOf(pair[1]->argument);
            if(!record||!record->members||!record->members->next||!en||!ix||!en->facts||!ix->facts||
               !same(en->facts->type,record->members->variable->type)||
               !same(ix->facts->type,record->members->next->variable->type)||
               !en->facts->entity||en->facts->entity->kind!=EntityKind::Enumerator||
               !ix->facts->entity||(ix->facts->entity->kind!=EntityKind::Parameter&&ix->facts->entity->kind!=EntityKind::Variable))return;
            enum_value=en->facts->entity;dynamic=ix->facts->entity;enum_expr=en;dynamic_expr=ix;
            selected=graph_->unexpected_guide_observations.selection(arg);
            const auto* written=selected?graph_->unexpected_guide_observations.declaration(selected->declared):nullptr;
            if(!selected||!written||selected->argument!=arg||selected->location!=e->location||
               selected->owner!=uc->templ->pattern||written->owner!=selected->owner||
               !same(selected->result,f->type))return;
            row.unexpected_class=entity(uc);row.unexpected_ctor=entity(inner);row.unexpected_pattern=entity(inner_pattern);
            row.guide=entity(selected->declared);row.selected_guide=entity(selected->selected);
            row.enumerator=entity(enum_value);row.error_argument=ref(error_ref);
        }else {
            if(e->kind!=syntax::ExprKind::Id||!f->entity||f->entity->kind!=EntityKind::Parameter||
               f->category!=ValueCategory::XValue)return;
            dynamic=f->entity;
        }
        if(return_sites_.size()>=kNativeExpectedSiteLimit){expected_truncated_=true;return;}
        if(!loc(stmt.location,row.point))return;
        row.expected_class=entity(cls);row.expected_primary=entity(owner);
        row.value_type=type(pair[0]->argument);row.error_type=type(pair[1]->argument);
        row.operand_type=type(f->type);row.result_type=type(c->result);
        row.outer_ctor=entity(outer);row.outer_pattern=entity(old);row.dynamic=entity(dynamic);
        row.category=static_cast<uint32_t>(f->category);row.initialization=c->initialization;row.result_argument=ref(c->argument);
        observe_constructor_body(row,cls,outer,pair,error_owner);
        const auto provider=provider_functions_.find(&stmt);
        if(provider!=provider_functions_.end())
            observe_provider_body(row,stmt,provider->second,cls,pair,error_owner,inner,inner_pattern,
                enum_value,dynamic,enum_expr,dynamic_expr);
        return_sites_.push_back(std::move(row));
    }
    static bool same(const Type* a,const Type* b){return a&&b&&a->canonical&&a->canonical==b->canonical;}
    static bool u64(const Type* t){return t&&t->kind==TypeKind::Fundamental&&!t->cv&&
        t->target==target_model::Target::Linux&&t->fundamental==FundamentalType::UnsignedLongInt&&
        FundamentalTypeSize(t->fundamental,t->target)==8;}
    bool expected_pair(const ClassEntity* cls,const ExpectedPrimaryConstraintObservation* (&pair)[2]) {
        if(!graph_||!cls||!cls->templ||!cls->templ->pattern||!cls->complete||cls->member_count!=2)return false;
        // Only actual already-observed selected expected constraints; no
        // query/instantiation and no guessed type from spelling.
        if(graph_->expected_primary_constraint_observations.rows().size()>kNativeExpectedSiteLimit){expected_truncated_=true;return false;}
        for(const auto& x:graph_->expected_primary_constraint_observations.rows()) {
            if(x.owner!=cls||x.ordinal>1||!x.pattern||!x.copy||!x.selected||!x.complete_suffix||
               x.consumed!=1||x.consumed_member!=x.selected||x.prior_demands||x.prior_storage_read)continue;
            if(pair[x.ordinal])return false;pair[x.ordinal]=&x;
        }
        if(!pair[0]||!pair[1]||!u64(pair[0]->argument)||pair[0]->pattern!=pair[1]->pattern||pair[0]->copy!=pair[1]->copy)return false;
        const auto* e=ClassOf(pair[1]->argument);
        if(!e||!e->complete||e->key==TokenKind::KW_UNION||e->member_count!=2||!e->members||!e->members->next||
           !e->members->variable||!e->members->next->variable||!u64(e->members->next->variable->type))return false;
        const auto* enum_type=e->members->variable->type;
        const auto* en=enum_type&&enum_type->kind==TypeKind::Enum&&enum_type->entity&&enum_type->entity->kind==EntityKind::Enum?
            static_cast<const EnumEntity*>(enum_type->entity):nullptr;
        return en&&en->defined&&en->scoped&&en->fixed&&en->underlying&&
            en->underlying->fundamental==FundamentalType::UnsignedChar;
    }
    static const FunctionEntity* member_pattern(const FunctionEntity* f,const ClassEntity* cls,
        const syntax::ClassSpecifier* original,const syntax::ClassSpecifier* copy) {
        if(!f||!cls||!f->constructor||!f->defined||!f->instantiated||f->owner!=cls->scope||
           !original||!copy||original->members.size!=copy->members.size)return nullptr;
        const auto* p=PatternOf(f);
        if(!p)return nullptr;
        const auto member=[](const syntax::Decl* d)->const Entity* {
            if(!d||d->kind!=syntax::DeclKind::SpecialMember)return nullptr;
            const auto* b=static_cast<const syntax::SpecialMemberDecl*>(d)->declared;
            return b?b->entity:nullptr;
        };
        for(uint32_t i=0;i<copy->members.size;++i)
            if(member(copy->members[i])==f&&member(original->members[i])==p)return p;
        return nullptr;
    }
    static bool reference_argument(const Conversion* c,const Type* ref,const Type* source) {
        return c&&ref&&ref->kind==TypeKind::LValueReference&&ref->element&&ref->element->cv==kConst&&
            source&&source->unqualified&&same(ref->element->unqualified,source->unqualified)&&
            c->form==ConversionForm::Reference&&!c->ambiguous&&!c->constructor&&!c->argument&&!c->after&&
            same(c->target,ref)&&same(c->result,ref->element);
    }
    static bool lexical_ref(const Conversion* c,const Type* ref,const Type* source) {
        return reference_argument(c,ref,source)&&c->rank==ConversionRank::Exact&&
            !c->temporary&&!c->rvalue_reference&&c->first==LvalueTransform::None&&c->second==ValueConversion::None;
    }
    static const VariableEntity* actual_member(const DataMember* m,const ClassEntity* owner,uint32_t ordinal,Access access) {
        if(!m||!m->variable||m->variable->kind!=EntityKind::Variable||m->ordinal!=ordinal||
           m->access!=access||m->bit_field||m->packed||m->overlapping)return nullptr;
        const auto* v=static_cast<const VariableEntity*>(m->variable);
        return v->owner==owner->scope&&v->member&&!v->is_static&&!v->is_mutable&&!v->member_initializer&&v->data_member==m?v:nullptr;
    }
    static const FunctionEntity* declared_member_function(const syntax::Decl* d) {
        if(!d||d->kind!=syntax::DeclKind::Function)return nullptr;
        const auto* b=static_cast<const syntax::FunctionDecl*>(d)->declared;
        return b&&b->entity&&b->entity->kind==EntityKind::Function?static_cast<const FunctionEntity*>(b->entity):nullptr;
    }
    // Separate source-only observation. No body is admitted or changed;
    // an unproved body leaves the prior actual Return row intact.
    void observe_constructor_body(ExpectedReturnSite& row,const ClassEntity* cls,const FunctionEntity* outer,
        const ExpectedPrimaryConstraintObservation* const (&pair)[2],const UnexpectedConstraintObservation* error_owner) {
        row.constructor_failure="constructor-shape";
        if(!cls||!outer||!outer->is_constexpr||!outer->nothrow||!outer->inline_member||outer->is_explicit||
           outer->is_virtual||outer->deleted||outer->delegation||outer->temporary_reference_initializer||
           !outer->scope||!outer->body||!outer->body->body||outer->body->try_block||
           !outer->body->body->items.empty()||!outer->body->ctor_initializer||
           outer->body->ctor_initializer->initializers.size!=2||outer->init_count!=2||!outer->inits)return;
        row.constructor_failure="storage-shape";
        const auto* storage=cls->members;const auto* tag=storage?storage->next:nullptr;
        if(!storage||!tag||tag->next||cls->last_member!=tag||cls->bases||cls->base_count)return;
        const auto* sv=actual_member(storage,cls,0,Access::Private);
        const auto* tv=actual_member(tag,cls,1,Access::Private);
        if(!sv||!tv||!sv->type||!tv->type||tv->type->kind!=TypeKind::Fundamental||tv->type->cv||
           tv->type->fundamental!=FundamentalType::Bool)return;
        const auto* uc=ClassOf(sv->type);
        if(!uc||!uc->complete||uc->key!=TokenKind::KW_UNION||uc->bases||uc->base_count||uc->member_count!=2||
           !uc->members||!uc->members->next||uc->members->next->next)return;
        const auto* val=actual_member(uc->members,uc,0,Access::Public);
        const auto* err=actual_member(uc->members->next,uc,1,Access::Public);
        if(!val||!err||!same(val->type,pair[0]->argument)||!same(err->type,pair[1]->argument))return;
        const auto* active=row.error?uc->members->next:uc->members;
        const auto* active_v=row.error?err:val;
        const auto& si=outer->inits[0];const auto& ti=outer->inits[1];
        const auto& written=outer->body->ctor_initializer->initializers;
        const auto direct=[&](const SubobjectInit& i,const DataMember* m,const syntax::MemInitializer& w){
            return i.member==m&&!i.base&&!i.default_initializer&&!i.forwards&&i.designated&&!i.inner_count&&
                !i.inner&&!i.constructor&&!i.parameter_copy&&i.mem_initializer==&w&&!w.pack;
        };
        if(!direct(si,storage,written[0])||!direct(ti,tag,written[1])||!written[0].braced||!written[0].list||
           written[1].braced||written[1].arguments.size!=1||written[1].list)return;
        const auto* list=written[0].list;
        if(list->union_member!=active||list->elements.size!=1||list->has_c_designators||list->result_source||
           !list->facts||!same(list->facts->type,sv->type))return;
        const auto* e=list->elements[0];const auto* bit=written[1].arguments[0];
        row.constructor_failure="tag-value";
        if(!bit||bit->kind!=syntax::ExprKind::KeywordLiteral||!bit->facts||!same(bit->facts->type,tv->type)||
           bit->facts->category!=ValueCategory::PRValue||
           static_cast<const syntax::KeywordLiteralExpr*>(bit)->keyword!=(row.error?TokenKind::KW_FALSE:TokenKind::KW_TRUE)||
           bit->facts->value!=uint64_t(!row.error))return;
        const auto* ft=outer->type?outer->type->canonical:nullptr;
        if(!ft||ft->param_count!=1||!e||!e->facts)return;
        const auto* ef=e->facts;const auto* cv=ef->conversion;
        const Entity* parameter=nullptr;const FunctionEntity* getter=nullptr;const FunctionEntity* copy=nullptr;
        if(row.error) {
            row.constructor_failure="error-getter";
            if(!error_owner||!error_owner->owner||!error_owner->pattern||!error_owner->copy||
               error_owner->pattern->members.size!=6||error_owner->copy->members.size!=6)return;
            const auto* error_class=error_owner->owner;
            const auto* parent=actual_member(error_class->members,error_class,0,Access::Private);
            if(!parent||error_class->member_count!=1||!same(parent->type,active_v->type))return;
            getter=declared_member_function(error_owner->copy->members[4]);
            const auto* old=declared_member_function(error_owner->pattern->members[4]);
            const auto* gt=getter&&getter->type?getter->type->canonical:nullptr;
            if(!getter||!old||PatternOf(getter)!=old||getter->owner!=error_class->scope||
               !getter->defined||!getter->instantiated||!getter->is_constexpr||!getter->nothrow||
               getter->is_virtual||getter->deleted||!gt||gt->param_count||gt->function_cv!=kConst||
               gt->ref!=RefQualifier::LValue||!getter->body||!getter->body->body||
               getter->body->try_block||getter->body->ctor_initializer||getter->body->body->items.size!=1)return;
            const auto* gr=getter->body->body->items[0];
            const auto* ge=gr&&gr->kind==syntax::StmtKind::Return?static_cast<const syntax::ValueStmt*>(gr)->value:nullptr;
            if(!ge||!ge->facts||ge->facts->entity!=parent||ge->facts->category!=ValueCategory::LValue||
               !lexical_ref(ge->facts->conversion,gt->element,ge->facts->type))return;
            if(e->kind!=syntax::ExprKind::Call||ef->entity!=getter||!(ef->flags&kDirectCall)||
               ef->category!=ValueCategory::LValue||!ef->type||ef->type->cv!=kConst||
               !same(ef->type->unqualified,active_v->type))return;
            const auto& call=static_cast<const syntax::CallExpr&>(*e);
            if(!call.arguments.empty()||!call.callee||call.callee->kind!=syntax::ExprKind::Member||
               !call.callee->facts||call.callee->facts->entity!=getter)return;
            const auto& member=static_cast<const syntax::MemberExpr&>(*call.callee);
            const auto* receiver=member.base;
            const auto* rc=call.callee->facts->conversion;
            if(member.op!=TokenKind::OP_DOT||!receiver||receiver->kind!=syntax::ExprKind::Id||!receiver->facts||
               receiver->facts->category!=ValueCategory::LValue||!rc||
               !lexical_ref(rc,ft->params[0],receiver->facts->type))return;
            parameter=receiver->facts->entity;
            row.constructor_failure="record-copy";
            const auto* record=ClassOf(active_v->type);
            copy=cv?cv->constructor:nullptr;
            if(!record||!cv||cv->form!=ConversionForm::Standard||!cv->initialization||cv->ambiguous||cv->after||
               !same(cv->target,active_v->type)||!same(cv->result,active_v->type)||
               !copy||copy->owner!=record->scope||!copy->constructor||copy->copy_kind!=CopyKind::CopyConstructor||
               !copy->trivial||copy->deleted||!copy->type||copy->type->canonical->param_count!=1||
               !lexical_ref(cv->argument,copy->type->canonical->params[0],ef->type))return;
        }else {
            row.constructor_failure="value-read";
            if(e->kind!=syntax::ExprKind::Id||ef->category!=ValueCategory::LValue||!ef->type||ef->type->cv!=kConst||
               !same(ef->type->unqualified,active_v->type)||!cv||cv->form!=ConversionForm::Standard||
               cv->constructor||cv->argument||cv->after||cv->ambiguous||
               cv->first!=LvalueTransform::LvalueToRvalue||cv->second!=ValueConversion::None||
               !same(cv->target,active_v->type)||!same(cv->result,active_v->type))return;
            parameter=ef->entity;
        }
        row.constructor_failure="lexical-parameter";
        if(!parameter||parameter->kind!=EntityKind::Parameter||parameter->owner!=outer->scope||
           !same(parameter->type,ft->params[0]))return;
        row.constructor_failure=nullptr;row.constructor_body=true;
        row.storage_member=entity(sv);row.tag_member=entity(tv);row.active_member=entity(active_v);
        row.active_type=type(active_v->type);row.source_parameter=entity(parameter);
        row.selected_getter=entity(getter);row.record_copy=entity(copy);row.init_count=outer->init_count;row.tag_bits=uint32_t(!row.error);
    }
    // Actual destructor entry only: completion has already installed the
    // class's implicit/defaulted facts. No lookup/instantiation is requested.
    static const FunctionEntity* trivial_destructor(const ClassEntity* cls) {
        const auto* d=cls?cls->destructor:nullptr;
        return cls&&cls->complete&&d&&d->owner==cls->scope&&d->destructor&&d->defined&&d->trivial&&
            !d->deleted&&!d->is_virtual&&d->nothrow?d:nullptr;
    }
    void observe_provider_body(ExpectedReturnSite& row,const syntax::ValueStmt& stmt,const FunctionEntity* fn,
        const ClassEntity* cls,const ExpectedPrimaryConstraintObservation* const (&pair)[2],
        const UnexpectedConstraintObservation* error_owner,const FunctionEntity* inner,const FunctionEntity* inner_pattern,
        const Entity* enum_value,const Entity* dynamic,const syntax::Expr* en,const syntax::Expr* value) {
        row.provider_attempted=true;row.provider_failure="provider-owner";
        if(!fn)return;
        row.provider=entity(fn);
        const auto* ft=fn->type?fn->type->canonical:nullptr;
        if(!fn->defined||fn->member||fn->templated||fn->constructor||fn->destructor||fn->deleted||
           !fn->scope||!ft||ft->kind!=TypeKind::Function||ft->variadic||ft->param_count!=1||
           !same(ft->element,cls->type)||!u64(ft->params[0])||!fn->body||!fn->body->body||
           fn->body->try_block||fn->body->ctor_initializer)return;
        const auto& items=fn->body->body->items;
        row.provider_statement_count=items.size;
        row.provider_failure="provider-lexical-body";
        if(items.size!=1||items[0]!=&stmt)return;
        row.provider_failure="provider-parameter";
        if(!dynamic||dynamic->kind!=EntityKind::Parameter||dynamic->owner!=fn->scope||!dynamic->name||
           !same(dynamic->type,ft->params[0])||!value||value->kind!=syntax::ExprKind::Id||!value->facts||
           value->facts->entity!=dynamic||!fn->parameters||fn->parameters->ellipsis||
           fn->parameters->parameters.size!=1)return;
        const auto* written=fn->parameters->parameters[0];
        const auto* name=written&&!written->default_argument?syntax::NameOfDeclarator(written->declarator):nullptr;
        const auto* binding=graph_->names.find(fn->scope,dynamic->name);
        if(!name||name->global||name->components.size!=1||name->last().kind!=syntax::NameComponentKind::Identifier||
           name->last().identifier!=dynamic->name||!binding||!binding->value||binding->value->entity!=dynamic||
           binding->value->declared_in!=fn->scope||!same(binding->value->type,ft->params[0]))return;
        row.provider_parameter=entity(dynamic);
        if(!row.constructor_body){row.provider_failure="provider-outer-constructor";return;}
        // Checked outer/union and record destruction is independent of the
        // active branch and the returned object's external destination.
        row.provider_failure="provider-destruction";
        const auto* storage=actual_member(cls->members,cls,0,Access::Private);
        const auto* u=storage?ClassOf(storage->type):nullptr;
        const auto* record=ClassOf(pair[1]->argument);
        const auto* ed=trivial_destructor(cls);const auto* sd=trivial_destructor(u);
        const auto* rd=trivial_destructor(record);
        if(!ed||!sd||!rd)return;
        row.expected_destructor=entity(ed);row.storage_destructor=entity(sd);row.record_destructor=entity(rd);
        row.destructor_count=3;
        if(row.error) {
            row.provider_failure="provider-enumerator";
            const auto* field0=record?actual_member(record->members,record,0,Access::Public):nullptr;
            const auto* field1=record&&record->members?actual_member(record->members->next,record,1,Access::Public):nullptr;
            const auto* enumerator=enum_value&&enum_value->kind==EntityKind::Enumerator?
                static_cast<const EnumeratorEntity*>(enum_value):nullptr;
            const auto* et=field0?field0->type:nullptr;
            const auto* enum_cls=et&&et->kind==TypeKind::Enum&&et->entity&&et->entity->kind==EntityKind::Enum?
                static_cast<const EnumEntity*>(et->entity):nullptr;
            if(!field1||!u64(field1->type)||!enum_cls||!enumerator||enumerator->enumeration!=enum_cls||
               enumerator->value_dependent||enumerator->extended_value||!same(enumerator->type,et)||
               !en||en->kind!=syntax::ExprKind::Id||!en->facts||en->facts->entity!=enumerator||
               en->facts->category!=ValueCategory::PRValue||!same(en->facts->type,et)||
               en->facts->value!=enumerator->value.bits||en->facts->value>255||
               !scalar_read(value->facts,field1->type))return;
            row.provider_failure="provider-unexpected-constructor";
            const auto* uc=error_owner?error_owner->owner:nullptr;
            const auto* ud=trivial_destructor(uc);
            if(!ud||!uc||uc->key!=TokenKind::KW_CLASS||uc->bases||uc->base_count||uc->dynamic||
               uc->member_count!=1||!uc->members||uc->members->next||
               !error_owner->pattern||!error_owner->copy||error_owner->pattern->members.size!=6||
               error_owner->copy->members.size!=6||!inner||!inner_pattern||
               member_pattern(inner,uc,error_owner->pattern,error_owner->copy)!=inner_pattern||
               !inner->is_explicit||!inner->is_constexpr||!inner->nothrow||!inner->inline_member||
               inner->is_virtual||inner->deleted||inner->delegation||inner->temporary_reference_initializer||
               !inner->scope||!inner->body||!inner->body->body||inner->body->try_block||
               !inner->body->body->items.empty()||!inner->body->ctor_initializer||
               inner->body->ctor_initializer->initializers.size!=1||inner->init_count!=1||!inner->inits)return;
            const auto* parent=actual_member(uc->members,uc,0,Access::Private);
            const auto bound_field=[](const syntax::Decl* d)->const Entity* {
                if(!d||d->kind!=syntax::DeclKind::Simple)return nullptr;
                const auto& s=static_cast<const syntax::SimpleDecl&>(*d);
                return s.declarators.size==1&&s.declarators[0].declared?s.declarators[0].declared->entity:nullptr;
            };
            const auto* primary=uc->templ?uc->templ->pattern:nullptr;
            const auto* head=primary&&primary->templ?primary->templ->head:nullptr;
            const auto* original=bound_field(error_owner->pattern->members[1]);
            if(!parent||!primary||!head||head->count!=1||!head->parameters||!original||
               original->kind!=EntityKind::Variable||original->owner!=primary->scope||
               !same(original->type,head->parameters[0]->type)||original->name!=parent->name||
               bound_field(error_owner->copy->members[1])!=parent)return;
            const auto* ct=inner->type?inner->type->canonical:nullptr;
            const auto& sub=inner->inits[0];const auto* mi=sub.mem_initializer;const auto* copy=sub.constructor;
            if(!parent||!same(parent->type,pair[1]->argument)||!ct||ct->variadic||ct->param_count!=1||
               sub.member!=uc->members||sub.base||sub.default_initializer||sub.forwards||!sub.designated||sub.inner_count||
               !mi||mi!=&inner->body->ctor_initializer->initializers[0]||mi->braced||mi->pack||mi->arguments.size!=1||
               !copy||copy->owner!=record->scope||!copy->constructor||copy->copy_kind!=CopyKind::CopyConstructor||
               !copy->trivial||copy->deleted||!copy->type||!copy->type->canonical||
               copy->type->canonical->param_count!=1||!same(ct->params[0],copy->type->canonical->params[0]))return;
            const auto* param=mi->arguments[0];const auto* f=param?param->facts:nullptr;
            const auto* pe=f?f->entity:nullptr;
            if(!param||param->kind!=syntax::ExprKind::Id||!pe||pe->kind!=EntityKind::Parameter||
               pe->owner!=inner->scope||!same(pe->type,ct->params[0])||f->category!=ValueCategory::LValue||
               !lexical_ref(f->conversion,copy->type->canonical->params[0],f->type))return;
            row.inner_field=entity(parent);row.inner_parameter=entity(pe);row.inner_copy=entity(copy);
            row.inner_init_count=1;row.unexpected_destructor=entity(ud);row.destructor_count=4;
        }
        row.provider_failure=nullptr;row.provider_verified=true;
        row.provider_return=&stmt;row.provider_enum=en;row.provider_dynamic=value;
    }
    static bool bool_type(const Type* t) {
        return t&&t->kind==TypeKind::Fundamental&&!t->cv&&t->fundamental==FundamentalType::Bool;
    }
    static bool scalar_read(const ExprFacts* f,const Type* target) {
        const auto* c=f?f->conversion:nullptr;
        return f&&f->category==ValueCategory::LValue&&f->type&&f->type->unqualified&&
            same(f->type->unqualified,target)&&c&&c->form==ConversionForm::Standard&&c->rank==ConversionRank::Exact&&
            !c->constructor&&!c->argument&&!c->after&&!c->ambiguous&&c->first==LvalueTransform::LvalueToRvalue&&
            c->second==ValueConversion::None&&same(c->target,target)&&same(c->result,target);
    }
    static bool simple_bool(const syntax::Expr* e) {
        return e&&e->facts&&bool_type(e->facts->type)&&e->facts->category==ValueCategory::PRValue&&
            !(e->facts->flags&(kOperatorCall|kUserConverted));
    }
    static const FunctionEntity* body_method(const FunctionEntity* f,const ClassEntity* cls,
        const ExpectedPrimaryConstraintObservation* pair) {
        if(!f||!pair||!cls||f->owner!=cls->scope||!f->member||f->is_static||f->constructor||
           !f->defined||!f->instantiated||!f->is_constexpr||!f->nothrow||f->is_virtual||f->deleted||
           !f->body||!f->body->body||f->body->try_block||f->body->ctor_initializer)return nullptr;
        const auto* p=PatternOf(f);const auto* ft=f->type?f->type->canonical:nullptr;
        if(!p||!ft||ft->param_count||ft->function_cv!=kConst||ft->variadic)return nullptr;
        const auto member=[](const syntax::Decl* d)->const Entity* {
            if(!d)return nullptr;
            const Binding* b=nullptr;
            if(d->kind==syntax::DeclKind::Function)b=static_cast<const syntax::FunctionDecl*>(d)->declared;
            else if(d->kind==syntax::DeclKind::SpecialMember)b=static_cast<const syntax::SpecialMemberDecl*>(d)->declared;
            return b?b->entity:nullptr;
        };
        if(!pair->pattern||!pair->copy||pair->pattern->members.size!=pair->copy->members.size)return nullptr;
        for(uint32_t i=0;i<pair->copy->members.size;++i)
            if(member(pair->copy->members[i])==f&&member(pair->pattern->members[i])==p)return f;
        return nullptr;
    }
    static bool bool_method(const FunctionEntity* f,const ClassEntity* cls,
        const ExpectedPrimaryConstraintObservation* pair,const VariableEntity* tag) {
        if(!body_method(f,cls,pair)||!bool_type(f->type->canonical->element)||
           f->body->body->items.size!=1)return false;
        const auto* r=f->body->body->items[0];
        const auto* e=r&&r->kind==syntax::StmtKind::Return?static_cast<const syntax::ValueStmt*>(r)->value:nullptr;
        return e&&e->kind==syntax::ExprKind::Id&&e->facts&&e->facts->entity==tag&&scalar_read(e->facts,tag->type);
    }
    static bool active_method(const FunctionEntity* f,const ClassEntity* cls,
        const ExpectedPrimaryConstraintObservation* pair,const VariableEntity* tag,
        const VariableEntity* storage,const VariableEntity* active,bool error) {
        if(!body_method(f,cls,pair)||f->type->canonical->ref!=RefQualifier::LValue||
           f->body->body->items.size!=2)return false;
        const auto& items=f->body->body->items;
        if(!items[0]||items[0]->kind!=syntax::StmtKind::If||!items[1]||items[1]->kind!=syntax::StmtKind::Return)return false;
        const auto& guard=static_cast<const syntax::IfStmt&>(*items[0]);
        if(guard.condition.declaration||guard.is_constexpr||guard.consteval_kind!=syntax::IfStmt::Consteval::None||
           guard.else_branch||!guard.then_branch||guard.then_branch->kind!=syntax::StmtKind::Expression)return false;
        const auto* g=guard.condition.expression;
        if(!error) {
            if(!g||g->kind!=syntax::ExprKind::Unary||!simple_bool(g)||
               static_cast<const syntax::UnaryExpr*>(g)->op!=TokenKind::OP_LNOT)return false;
            g=static_cast<const syntax::UnaryExpr*>(g)->operand;
        }
        if(!g||g->kind!=syntax::ExprKind::Id||!g->facts||g->facts->entity!=tag||!scalar_read(g->facts,tag->type))return false;
        const auto* tr=static_cast<const syntax::ExpressionStmt*>(guard.then_branch)->expression;
        if(!tr||tr->kind!=syntax::ExprKind::Call||!tr->facts||!(tr->facts->flags&kDirectCall)||
           !tr->facts->entity||tr->facts->entity->kind!=EntityKind::Function||
           static_cast<const FunctionEntity*>(tr->facts->entity)->builtin!=BuiltinFunction::Trap||
           !static_cast<const syntax::CallExpr*>(tr)->arguments.empty())return false;
        const auto* re=static_cast<const syntax::ValueStmt*>(items[1])->value;
        if(!re||re->kind!=syntax::ExprKind::Member||!re->facts||re->facts->entity!=active||
           re->facts->category!=ValueCategory::LValue||!lexical_ref(re->facts->conversion,f->type->canonical->element,re->facts->type))return false;
        const auto& m=static_cast<const syntax::MemberExpr&>(*re);
        return m.op==TokenKind::OP_DOT&&m.base&&m.base->kind==syntax::ExprKind::Id&&
            m.base->facts&&m.base->facts->entity==storage;
    }
    static bool caller_ref(const ExprFacts* f,const VariableEntity* owner) {
        const auto* c=f?f->conversion:nullptr;
        return f&&f->entity==owner&&f->category==ValueCategory::LValue&&c&&lexical_ref(c,c->target,f->type);
    }
    static bool literal_i32_return(const syntax::Stmt* s) {
        const auto* e=s&&s->kind==syntax::StmtKind::Return?static_cast<const syntax::ValueStmt*>(s)->value:nullptr;
        return e&&e->kind==syntax::ExprKind::Literal&&e->facts&&e->facts->type&&
            e->facts->type->kind==TypeKind::Fundamental&&e->facts->type->fundamental==FundamentalType::Int&&
            e->facts->category==ValueCategory::PRValue;
    }
    static const syntax::BinaryExpr* compare(const syntax::Expr* e) {
        if(!simple_bool(e)||e->kind!=syntax::ExprKind::Binary)return nullptr;
        const auto* b=static_cast<const syntax::BinaryExpr*>(e);
        return b->op==TokenKind::OP_NE||b->op==TokenKind::OP_EQ?b:nullptr;
    }
    static bool or_terms(const syntax::Expr* e,const syntax::Expr* (&terms)[3],uint32_t& count,uint32_t depth=0) {
        if(!e||depth>2)return false;
        if(e->kind==syntax::ExprKind::Binary&&static_cast<const syntax::BinaryExpr*>(e)->op==TokenKind::OP_LOR) {
            if(!simple_bool(e))return false;
            const auto& b=static_cast<const syntax::BinaryExpr&>(*e);
            return or_terms(b.left,terms,count,depth+1)&&or_terms(b.right,terms,count,depth+1);
        }
        if(count==3)return false;terms[count++]=e;return true;
    }
    // One bounded full lexical root: each new immutable result owner is
    // immediately checked by a short-circuit guard/early return; no other
    // statement or later use is enrolled. No provider result is assumed.
    void observe_expected_caller(const FunctionEntity* fn) {
        if(!graph_||graph_->expected_primary_constraint_observations.rows().empty()||failed()||!fn||fn->member||!fn->defined||!fn->scope||!fn->body||
           !fn->body->body||fn->body->try_block||fn->body->ctor_initializer)return;
        const auto* ft=fn->type?fn->type->canonical:nullptr;
        if(!ft||ft->param_count||ft->variadic||!ft->element||ft->element->kind!=TypeKind::Fundamental||
           ft->element->cv||ft->element->fundamental!=FundamentalType::Int)return;
        const auto& items=fn->body->body->items;
        if(items.size<3||items.size>17||items.size%2==0||!literal_i32_return(items[items.size-1]))return;
        if(!observed_caller_functions_.insert(fn).second)return;
        // First collect every exact lexical call destination, otherwise
        // no complete bounded root is observed.
        struct Candidate {const VariableEntity* owner;const syntax::Expr* call;const FunctionEntity* callee;
            const ClassEntity* cls;const ExpectedPrimaryConstraintObservation* pair[2];const syntax::Stmt* next;uint32_t location;};
        Candidate sites[8]={};uint32_t n=0;
        for(uint32_t i=0;i+1<items.size;i+=2) {
            const auto* s=items[i];
            if(!s||s->kind!=syntax::StmtKind::Declaration)return;
            const auto* decl=static_cast<const syntax::DeclarationStmt*>(s)->declaration;
            if(!decl||decl->kind!=syntax::DeclKind::Simple)return;
            const auto& sd=static_cast<const syntax::SimpleDecl&>(*decl);
            if(sd.attributes||sd.decomposition||sd.declarators.size!=1)return;
            const auto& init=sd.declarators[0];
            const auto* v=init.declared&&init.declared->entity&&init.declared->entity->kind==EntityKind::Variable?
                static_cast<const VariableEntity*>(init.declared->entity):nullptr;
            const auto* e=init.initializer&&init.initializer->kind==syntax::InitializerKind::Assign?init.initializer->expression:nullptr;
            if(!v||!v->type||v->type->cv!=kConst||v->constructor||v->is_static||v->is_extern||v->is_thread_local||
               !v->owner||v->owner->kind!=ScopeKind::Block||v->owner->parent!=fn->scope||!v->owner->guarded||
               v->owner->entity||v->owner->selection_init||init.declared->declared_in!=v->owner||
               !e||e->kind!=syntax::ExprKind::Call||!e->facts||e->facts->category!=ValueCategory::PRValue||
               !(e->facts->flags&kDirectCall)||!e->facts->entity||e->facts->entity->kind!=EntityKind::Function||
               !same(e->facts->type,v->type->unqualified))return;
            const auto* cls=ClassOf(v->type);const auto* callee=static_cast<const FunctionEntity*>(e->facts->entity);
            auto& site=sites[n];if(!expected_pair(cls,site.pair)||!callee->type||!callee->type->canonical||
               !same(callee->type->canonical->element,e->facts->type)||callee->type->canonical->param_count!=1||
               !same(callee->type->canonical->params[0],site.pair[0]->argument))return;
            const auto& call=static_cast<const syntax::CallExpr&>(*e);
            const auto* arg=call.arguments.size==1?call.arguments[0]:nullptr;
            if(!arg||arg->kind!=syntax::ExprKind::Literal||!arg->facts||arg->facts->category!=ValueCategory::PRValue||
               !same(arg->facts->type,site.pair[0]->argument))return;
            for(uint32_t j=0;j<n;++j)if(sites[j].owner==v)return;
            site.owner=v;site.call=e;site.callee=callee;site.cls=cls;site.next=items[i+1];site.location=s->location;++n;
        }
        for(uint32_t i=0;i<n;++i) {
            if(caller_sites_.size()>=kNativeExpectedSiteLimit){expected_truncated_=true;return;}
            const auto& site=sites[i];ExpectedCallerSite row;
            if(!loc(site.location,row.point))continue;
            row.caller=entity(fn);row.destination=entity(site.owner);row.callee=entity(site.callee);
            row.expected_class=entity(site.cls);row.result_type=type(site.call->facts->type);
            observe_caller_guard(row,site.owner,site.cls,site.pair,site.next);
            // Optional lexical prerequisite only: use actual already
            // completed destructor identities without requesting lookup.
            if(row.verified&&site.owner->owner==sites[0].owner->owner) {
                const auto* storage=actual_member(site.cls->members,site.cls,0,Access::Private);
                const auto* ed=trivial_destructor(site.cls);
                const auto* sd=trivial_destructor(storage?ClassOf(storage->type):nullptr);
                const auto* rd=trivial_destructor(ClassOf(site.pair[1]->argument));
                if(ed&&sd&&rd) {
                    row.lexical_initializer=site.call;row.lexical_scope=site.owner->owner;
                    row.lexical_dtors[0]=entity(ed);row.lexical_dtors[1]=entity(sd);row.lexical_dtors[2]=entity(rd);
                    row.lexical_ordinal=i;
                }
            }
            caller_sites_.push_back(std::move(row));
        }
    }
    void observe_caller_guard(ExpectedCallerSite& row,const VariableEntity* owner,const ClassEntity* cls,
        const ExpectedPrimaryConstraintObservation* const (&pair)[2],const syntax::Stmt* next) {
        row.failure="guard-shape";
        if(!next||next->kind!=syntax::StmtKind::If)return;
        const auto& branch=static_cast<const syntax::IfStmt&>(*next);
        if(branch.condition.declaration||branch.is_constexpr||branch.consteval_kind!=syntax::IfStmt::Consteval::None||
           branch.else_branch||!literal_i32_return(branch.then_branch)||
           static_cast<const syntax::ValueStmt*>(branch.then_branch)->value->facts->value==0)return;
        const syntax::Expr* terms[3]={};uint32_t count=0;
        if(!or_terms(branch.condition.expression,terms,count)||count<2)return;
        const auto* b=terms[0];bool success=false;
        if(b&&b->kind==syntax::ExprKind::Unary&&static_cast<const syntax::UnaryExpr*>(b)->op==TokenKind::OP_LNOT) {
            if(!simple_bool(b))return;
            success=true;b=static_cast<const syntax::UnaryExpr*>(b)->operand;
        }
        row.failure="guard-origin";
        const auto* f=b?b->facts:nullptr;
        if(!b||b->kind!=syntax::ExprKind::Id||!f||!(f->flags&kUserConverted)||!(f->flags&kDirectCall)||
           !bool_type(f->type)||!f->original||f->original->entity!=owner||f->original->category!=ValueCategory::LValue||
           !same(f->original->type,owner->type)||!f->entity||f->entity->kind!=EntityKind::Function)return;
        // Contextual conversion retains original operand facts, but does
        // not necessarily store the selected object-reference sequence.
        // Report its presence; never invent a missing conversion record.
        if(f->original->conversion) {
            if(!caller_ref(f->original,owner))return;
            row.boolean_receiver_ref=true;
        }
        const auto* getter=static_cast<const FunctionEntity*>(f->entity);
        const auto* storage_m=cls->members;const auto* tag_m=storage_m?storage_m->next:nullptr;
        const auto* storage=actual_member(storage_m,cls,0,Access::Private);
        const auto* tag=actual_member(tag_m,cls,1,Access::Private);
        if(!storage||!tag||!bool_type(tag->type)||!bool_method(getter,cls,pair[0],tag))return;
        const auto* u=ClassOf(storage->type);
        if(!u||u->key!=TokenKind::KW_UNION||u->member_count!=2||!u->members||!u->members->next)return;
        const auto* active=actual_member(success?u->members:u->members->next,u,success?0:1,Access::Public);
        if(!active||!same(active->type,pair[success?0:1]->argument))return;
        row.failure="active-access";
        const FunctionEntity* selected=nullptr;const VariableEntity* leaves[2]={};
        const syntax::Expr* reads[2]={};
        if(success) {
            if(count!=2)return;
            const auto* cmp=compare(terms[1]);const auto* e=cmp?cmp->left:nullptr;
            if(!e||e->kind!=syntax::ExprKind::Unary||!e->facts||!(e->facts->flags&kOperatorCall)||!(e->facts->flags&kDirectCall)||
               !e->facts->entity||e->facts->entity->kind!=EntityKind::Function||!scalar_read(e->facts,active->type))return;
            const auto& deref=static_cast<const syntax::UnaryExpr&>(*e);
            if(deref.op!=TokenKind::OP_STAR||!deref.operand||deref.operand->kind!=syntax::ExprKind::Id||
               !caller_ref(deref.operand->facts,owner)||!cmp->right||cmp->right->kind!=syntax::ExprKind::Literal||
               !cmp->right->facts||!same(cmp->right->facts->type,active->type))return;
            selected=static_cast<const FunctionEntity*>(e->facts->entity);reads[0]=e;
        }else {
            if(count!=3)return;
            const auto* rec=ClassOf(active->type);if(!rec||!rec->members||!rec->members->next)return;
            for(uint32_t i=0;i<2;++i) {
                const auto* field=actual_member(i?rec->members->next:rec->members,rec,i,Access::Public);
                const auto* cmp=compare(terms[i+1]);const auto* e=cmp?cmp->left:nullptr;
                if(!field||!e||e->kind!=syntax::ExprKind::Member||!e->facts||e->facts->entity!=field||
                   !scalar_read(e->facts,field->type)||!cmp->right||!cmp->right->facts||!same(cmp->right->facts->type,field->type))return;
                if(i?cmp->right->kind!=syntax::ExprKind::Literal:
                   (!cmp->right->facts->entity||cmp->right->facts->entity->kind!=EntityKind::Enumerator))return;
                const auto& leaf=static_cast<const syntax::MemberExpr&>(*e);
                const auto* ce=leaf.base;
                if(leaf.op!=TokenKind::OP_DOT||!ce||ce->kind!=syntax::ExprKind::Call||!ce->facts||
                   !(ce->facts->flags&kDirectCall)||ce->facts->category!=ValueCategory::LValue||
                   !ce->facts->entity||ce->facts->entity->kind!=EntityKind::Function||!ce->facts->type||
                   !same(ce->facts->type->unqualified,active->type))return;
                const auto& call=static_cast<const syntax::CallExpr&>(*ce);
                const auto* cf=call.callee;
                if(!call.arguments.empty()||!cf||cf->kind!=syntax::ExprKind::Member||!cf->facts||cf->facts->entity!=ce->facts->entity)return;
                const auto& member=static_cast<const syntax::MemberExpr&>(*cf);
                const auto* re=member.base;const auto* rc=cf->facts->conversion;
                if(member.op!=TokenKind::OP_DOT||!re||re->kind!=syntax::ExprKind::Id||!re->facts||
                   re->facts->entity!=owner||!rc||!lexical_ref(rc,rc->target,re->facts->type))return;
                const auto* method=static_cast<const FunctionEntity*>(ce->facts->entity);
                if(selected&&selected!=method)return;selected=method;leaves[i]=field;reads[i]=e;
            }
        }
        row.failure="accessor-body";
        if(!selected||!active_method(selected,cls,pair[0],tag,storage,active,!success))return;
        row.failure=nullptr;row.verified=true;row.guard_bit=success?1:0;row.read_count=success?1:2;
        row.tag=entity(tag);row.storage=entity(storage);row.boolean_getter=entity(getter);
        row.active_getter=entity(selected);row.active_member=entity(active);row.leaf0=entity(leaves[0]);row.leaf1=entity(leaves[1]);
        row.read_expressions[0]=reads[0];row.read_expressions[1]=reads[1];
    }
    RefObservation ref(const Conversion* c) {
        return {type(c->target),type(c->result),static_cast<uint32_t>(c->form),static_cast<uint32_t>(c->rank),
            c->temporary,c->rvalue_reference,c->initialization};
    }

private:
    E entity(const Entity* e){return mapper_.entity(e);}
    T type(const Type* t){return mapper_.type(t);}
    bool loc(uint32_t at,P& p){return mapper_.loc(at,p);}
    bool failed()const{return mapper_.failed();}
    Mapper& mapper_;
    const SemanticGraph* graph_;
    bool expected_truncated_=false;
    std::vector<ExpectedReturnSite> return_sites_;
    std::vector<ExpectedCallerSite> caller_sites_;
    std::unordered_set<const FunctionEntity*> observed_caller_functions_;
    std::unordered_map<const syntax::ValueStmt*,const FunctionEntity*> provider_functions_;
};

// Actual Strict source observer: pointer rows stay local to this graph.
// No new lookup, specialization, mutation, or type/layout request.
class NativeExpectedPointerVisitor final : public EditorWalkVisitor {
public:
    NativeExpectedPointerVisitor(const SemanticGraph& graph,uint32_t builtin_begin,uint32_t builtin_end,
            bool caller_only=false,bool provider_only=false)
        :observer_(*this,&graph),builtin_begin_(builtin_begin),builtin_end_(builtin_end),
         caller_only_(caller_only),provider_only_(provider_only){}
    const Entity* entity(const Entity* e){return e;}
    const Type* type(const Type* t){return t?t->canonical:nullptr;}
    bool failed()const{return false;}
    bool loc(uint32_t at,uint32_t& p){
        if(at==UINT32_MAX||(builtin_begin_!=builtin_end_&&at>=builtin_begin_&&at<builtin_end_))return false;
        p=at;return true;
    }
    void return_statement(const syntax::ValueStmt& s)override{if(!caller_only_)observer_.observe_return(s);}
    void binding(const Binding& b,uint32_t)override{
        if(b.entity&&b.entity->kind==EntityKind::Function) {
            const auto* fn=static_cast<const FunctionEntity*>(b.entity);
            if(provider_only_)observer_.observe_provider_function(fn);
            else observer_.observe_expected_caller(fn);
        }
    }
    const auto& returns()const{return observer_.return_sites();}
    const auto& callers()const{return observer_.caller_sites();}
    bool truncated()const{return observer_.truncated();}
private:
    NativeExpectedSourceObserver<NativeExpectedPointerVisitor,const Entity*,const Type*,uint32_t> observer_;
    uint32_t builtin_begin_,builtin_end_;
    bool caller_only_,provider_only_;
};

// Ordinary-only whole bounded local caller plan. All guard/body facts
// were verified by the same actual source kernel. Advance the normal
// object layout request only for the one complete verified owner graph;
// all actual offsets and storage checks still depend on completed layout.
template<class LayoutRequest>
bool BuildNativeExpectedProjectionPlan(const syntax::TranslationUnit& tree,const SemanticGraph& graph,
        uint32_t builtin_begin,uint32_t builtin_end,NativeExpectedProjectionPlan& out,
        NativeExpectedProjectionDiagnostic& diagnostic,LayoutRequest&& request_layout) {
    using Reason=NativeExpectedProjectionRejection;
    const auto reject=[&](Reason r){diagnostic.reason=r;return false;};
    const auto layout_reject=[&](Reason r,const ClassEntity* p){
        if(p) {
            diagnostic.layout_present=1;diagnostic.layout_complete=uint32_t(p->complete);
            diagnostic.layout_state=uint32_t(p->layout);
            diagnostic.layout_known=uint32_t(p->layout==FactState::Done);
            if(diagnostic.layout_known){diagnostic.size=p->size;diagnostic.align=p->alignment;}
        }
        return reject(r);
    };
    const auto field_reject=[&](Reason r,const Entity* e,const ClassEntity* p){
        if(e&&e->kind==EntityKind::Variable&&p&&p->layout==FactState::Done) {
            const auto* f=static_cast<const VariableEntity*>(e)->data_member;
            if(f){diagnostic.field_known=1;diagnostic.field_ordinal=f->ordinal;diagnostic.field_offset_bits=f->offset;}
        }
        return reject(r);
    };
    if(graph.expected_primary_constraint_observations.rows().empty())return reject(Reason::NoConstraints);
    NativeExpectedPointerVisitor observer(graph,builtin_begin,builtin_end,true);
    const auto walked=WalkEditorFacts(tree,observer,{131072});
    const auto& rows=observer.callers();
    diagnostic.rows=static_cast<uint32_t>(rows.size());
    for(const auto& row:rows)if(row.verified)++diagnostic.verified;
    if(!walked.complete)return reject(Reason::WalkIncomplete);
    if(observer.truncated())return reject(Reason::Truncated);
    if(rows.size()!=4)return reject(Reason::RowCount);
    const auto class_layout=[](const ClassEntity* p,uint64_t size,bool is_union) {
        return p&&p->complete&&p->layout==FactState::Done&&p->size==size&&p->alignment==8&&
            (p->key==TokenKind::KW_UNION)==is_union&&!p->bases&&!p->base_count&&!p->dynamic&&
            !p->packed&&!p->pack&&!p->may_alias&&!p->contains_volatile;
    };
    const auto field=[](const Entity* e,const ClassEntity* owner,uint32_t ordinal,uint64_t offset)->const VariableEntity* {
        if(!e||e->kind!=EntityKind::Variable||!owner||e->owner!=owner->scope)return nullptr;
        const auto* v=static_cast<const VariableEntity*>(e);const auto* f=v->data_member;
        return v->member&&!v->is_static&&!v->is_mutable&&!v->alignment_request&&v->type&&!v->type->cv&&
            !v->type->is_reference()&&f&&f->variable==v&&f->ordinal==ordinal&&f->offset==offset*8&&
            !f->bit_field&&!f->packed&&!f->overlapping?v:nullptr;
    };
    const Entity* caller=rows[0].caller;unsigned n=0,values=0,errors=0;
    // Preflight the already materialized complete bounded object graph
    // before making any normal layout demand. The full post-layout check
    // below is unchanged, including every exact field offset and read.
    const auto* first=rows[0].expected_class;
    const auto* candidate=first&&first->kind==EntityKind::Class?static_cast<const ClassEntity*>(first):nullptr;
    if(candidate&&candidate->layout==FactState::NotStarted) {
        const auto shape=[](const ClassEntity* p,bool is_union) {
            return p&&p->complete&&p->layout!=FactState::InProgress&&p->type&&ClassOf(p->type)==p&&
                (p->key==TokenKind::KW_UNION)==is_union&&!p->anonymous&&!p->bases&&!p->base_count&&!p->dynamic&&
                !p->packed&&!p->pack&&!p->may_alias&&!p->alignment_request&&p->member_count==2&&
                p->members&&p->members->next&&p->last_member==p->members->next&&!p->last_member->next;
        };
        // All fields must already exist and be exactly those two concrete
        // field bindings. No offsets are read while layout is NotStarted.
        const auto member=[](const Entity* e,const ClassEntity* p,unsigned i)->const VariableEntity* {
            if(!e||e->kind!=EntityKind::Variable||!p||!p->scope||e->owner!=p->scope||i>1)return nullptr;
            const auto* v=static_cast<const VariableEntity*>(e);const auto* f=v->data_member;
            const auto* declared=i?p->members->next:p->members;
            return v->member&&!v->is_static&&!v->is_mutable&&!v->alignment_request&&v->type&&!v->type->cv&&
                !v->type->is_reference()&&f&&f==declared&&f->variable==v&&f->ordinal==i&&
                !f->bit_field&&!f->packed&&!f->overlapping?v:nullptr;
        };
        using Observer=NativeExpectedSourceObserver<NativeExpectedPointerVisitor,const Entity*,const Type*,uint32_t>;
        if(!shape(candidate,false)||!caller||caller->kind!=EntityKind::Function)
            return reject(Reason::LayoutPrerequisite);
        const auto* storage=member(rows[0].storage,candidate,0);const auto* tag=member(rows[0].tag,candidate,1);
        const auto* u=storage?ClassOf(storage->type):nullptr;
        if(!tag||!Observer::bool_type(tag->type)||!shape(u,true)||u==candidate)
            return reject(Reason::LayoutPrerequisite);
        const auto* value=member(u->members->variable,u,0);const auto* er=member(u->members->next->variable,u,1);
        const auto* rec=er?ClassOf(er->type):nullptr;
        if(!value||!Observer::u64(value->type)||!shape(rec,false)||rec==candidate||rec==u)
            return reject(Reason::LayoutPrerequisite);
        const auto* leaf0=member(rec->members->variable,rec,0);
        const auto* leaf1=member(rec->members->next->variable,rec,1);
        const auto* en=leaf0&&leaf0->type->kind==TypeKind::Enum&&leaf0->type->entity&&leaf0->type->entity->kind==EntityKind::Enum?
            static_cast<const EnumEntity*>(leaf0->type->entity):nullptr;
        if(!en||!en->defined||!en->scoped||!en->fixed||!en->underlying||
           en->underlying->kind!=TypeKind::Fundamental||en->underlying->cv||
           en->underlying->fundamental!=FundamentalType::UnsignedChar||!leaf1||!Observer::u64(leaf1->type))
            return reject(Reason::LayoutPrerequisite);
        const VariableEntity* owner=nullptr;unsigned value_rows=0,error_rows=0;
        for(const auto& row:rows) {
            if(!row.verified||row.caller!=caller||row.expected_class!=candidate||row.storage!=storage||row.tag!=tag||
               !row.destination||row.destination->kind!=EntityKind::Variable||
               !row.callee||row.callee->kind!=EntityKind::Function||static_cast<const FunctionEntity*>(row.callee)->defined||
               !row.active_getter||row.active_getter->kind!=EntityKind::Function)
                return reject(Reason::LayoutPrerequisite);
            const auto* v=static_cast<const VariableEntity*>(row.destination);
            if(!v->type||v->type->cv!=kConst||ClassOf(v->type)!=candidate)return reject(Reason::LayoutPrerequisite);
            if(!owner)owner=v;
            if(row.guard_bit==1&&row.active_member==value&&row.read_count==1&&!row.leaf0&&!row.leaf1&&
               row.read_expressions[0]&&!row.read_expressions[1])++value_rows;
            else if(row.guard_bit==0&&row.active_member==er&&row.read_count==2&&row.leaf0==leaf0&&row.leaf1==leaf1&&
                    row.read_expressions[0]&&row.read_expressions[1])++error_rows;
            else return reject(Reason::LayoutPrerequisite);
        }
        if(!owner||value_rows!=2||error_rows!=2)return reject(Reason::LayoutPrerequisite);
        uint64_t size=0,alignment=0;
        if(!request_layout(owner->type,size,alignment)||candidate->layout!=FactState::Done||size!=24||alignment!=8)
            return layout_reject(Reason::LayoutRequest,candidate);
    }
    NativeExpectedProjectionPlan plan;
    for(const auto& row:rows) {
        ++diagnostic.row;
        if(!row.verified||!caller||row.caller!=caller||caller->kind!=EntityKind::Function||
           !row.destination||row.destination->kind!=EntityKind::Variable||
           !row.callee||row.callee->kind!=EntityKind::Function||
           !row.active_getter||row.active_getter->kind!=EntityKind::Function||
           !row.expected_class||row.expected_class->kind!=EntityKind::Class)return reject(Reason::RowIdentity);
        const auto* fn=static_cast<const FunctionEntity*>(caller);
        const auto* callee=static_cast<const FunctionEntity*>(row.callee);
        const auto* getter=static_cast<const FunctionEntity*>(row.active_getter);
        const auto* dest=static_cast<const VariableEntity*>(row.destination);
        const auto* cls=static_cast<const ClassEntity*>(row.expected_class);
        if(callee->defined||!dest->type||dest->type->cv!=kConst||ClassOf(dest->type)!=cls)
            return reject(Reason::DestinationIdentity);
        if(!class_layout(cls,24,false))return layout_reject(Reason::OwnerLayout,cls);
        const auto* storage=field(row.storage,cls,0,0);
        const auto* tag=field(row.tag,cls,1,16);
        const auto* u=storage?ClassOf(storage->type):nullptr;
        if(!tag)return field_reject(Reason::TagField,row.tag,cls);
        if(!storage)return field_reject(Reason::StorageField,row.storage,cls);
        if(!class_layout(u,16,true))return layout_reject(Reason::UnionLayout,u);
        const auto* active=field(row.active_member,u,row.guard_bit?0:1,0);
        if(!active)return field_reject(Reason::ActiveField,row.active_member,u);
        if(row.guard_bit>1||row.read_count!=(row.guard_bit?1u:2u))return reject(Reason::GuardShape);
        const auto* rec=row.guard_bit?nullptr:ClassOf(active->type);
        if(row.guard_bit){++values;if(row.leaf0||row.leaf1||row.read_expressions[1])return reject(Reason::UnexpectedValueLeaves);}
        else {++errors;if(!class_layout(rec,16,false))return layout_reject(Reason::ErrorLayout,rec);}
        for(unsigned i=0;i<row.read_count;++i) {
            const auto* nested=row.guard_bit?nullptr:field(i?row.leaf1:row.leaf0,rec,i,i*8);
            const auto* e=row.read_expressions[i];
            if(!row.guard_bit&&!nested)return field_reject(Reason::NestedField,i?row.leaf1:row.leaf0,rec);
            if(!e||!e->facts||n>=plan.reads.size()||
               !NativeExpectedSourceObserver<NativeExpectedPointerVisitor,const Entity*,const Type*,uint32_t>::scalar_read(e->facts,nested?nested->type:active->type))return reject(Reason::ReadIdentity);
            for(unsigned j=0;j<n;++j)if(plan.reads[j].leaf==e)return reject(Reason::DuplicateRead);
            // Retain the existing verified contextual conversion identity
            // for optional Program observations, not a new lowering guard.
            const auto* boolean=row.boolean_getter&&row.boolean_getter->kind==EntityKind::Function?
                static_cast<const FunctionEntity*>(row.boolean_getter):nullptr;
            plan.reads[n++]={e,fn,dest,callee,getter,storage,active,nested,boolean,tag,row.guard_bit};
            auto& planned=plan.reads[n-1];
            if(row.lexical_initializer&&row.lexical_scope&&row.lexical_dtors[0]&&row.lexical_dtors[1]&&row.lexical_dtors[2]&&
                row.lexical_dtors[0]->kind==EntityKind::Function&&row.lexical_dtors[1]->kind==EntityKind::Function&&
                row.lexical_dtors[2]->kind==EntityKind::Function) {
                planned.lexical_initializer=row.lexical_initializer;planned.lexical_scope=row.lexical_scope;
                for(unsigned k=0;k<3;++k)planned.lexical_dtors[k]=static_cast<const FunctionEntity*>(row.lexical_dtors[k]);
                planned.lexical_ordinal=row.lexical_ordinal;
            }
        }
    }
    if(n!=plan.reads.size()||values!=2||errors!=2)return reject(Reason::TotalCount);
    out=plan;return true;
}

// Ordinary-only exactly three genuine source-verified providers. The
// existing complete layout of the actual types is required; no new
// semantic demand or type completion is introduced by this plan.
inline bool BuildNativeExpectedProviderPlan(const syntax::TranslationUnit& tree,const SemanticGraph& graph,
    uint32_t builtin_begin,uint32_t builtin_end,NativeExpectedProviderPlan& out) {
    if(graph.expected_primary_constraint_observations.rows().empty()||
       !graph.unexpected_guide_observations.selection_count())return false;
    NativeExpectedPointerVisitor observer(graph,builtin_begin,builtin_end,false,true);
    const auto walked=WalkEditorFacts(tree,observer,{131072});
    const auto& rows=observer.returns();
    if(!walked.complete||observer.truncated()||rows.size()!=3)return false;
    const auto cls=[](const Entity* e)->const ClassEntity* {
        return e&&e->kind==EntityKind::Class?static_cast<const ClassEntity*>(e):nullptr;
    };
    const auto fn=[](const Entity* e)->const FunctionEntity* {
        return e&&e->kind==EntityKind::Function?static_cast<const FunctionEntity*>(e):nullptr;
    };
    const auto layout=[](const ClassEntity* p,uint64_t size,bool is_union) {
        return p&&p->complete&&p->layout==FactState::Done&&p->size==size&&p->alignment==8&&
            (p->key==TokenKind::KW_UNION)==is_union&&!p->bases&&!p->base_count&&!p->dynamic&&
            !p->packed&&!p->pack&&!p->may_alias&&!p->contains_volatile;
    };
    const auto field=[](const Entity* e,const ClassEntity* owner,uint32_t ordinal,uint64_t offset)->const VariableEntity* {
        if(!e||e->kind!=EntityKind::Variable||!owner||e->owner!=owner->scope)return nullptr;
        const auto* v=static_cast<const VariableEntity*>(e);const auto* f=v->data_member;
        return v->member&&!v->is_static&&!v->is_mutable&&!v->alignment_request&&v->type&&!v->type->cv&&
            !v->type->is_reference()&&f&&f->variable==v&&f->ordinal==ordinal&&f->offset==offset*8&&
            !f->bit_field&&!f->packed&&!f->overlapping?v:nullptr;
    };
    NativeExpectedProviderPlan plan;
    unsigned n=0,values=0,errors=0;
    const auto* result=cls(rows[0].expected_class);
    for(const auto& row:rows) {
        if(!row.provider_verified||!row.constructor_body||!row.provider_return||!row.provider_dynamic||
           row.expected_class!=result||!layout(result,24,false)||!row.provider_parameter||
           row.provider_parameter->kind!=EntityKind::Parameter||row.provider_parameter!=row.dynamic||
           !row.provider_dynamic->facts||row.provider_dynamic->facts->entity!=row.provider_parameter||row.provider_statement_count!=1)return false;
        auto& p=plan.returns[n];p.function=fn(row.provider);p.statement=row.provider_return;
        p.parameter=row.provider_parameter;p.value=row.provider_dynamic;p.enumerator=row.provider_enum;
        p.result=result;p.storage=field(row.storage_member,result,0,0);p.tag=field(row.tag_member,result,1,16);
        p.outer=fn(row.outer_ctor);p.inner=fn(row.unexpected_ctor);p.getter=fn(row.selected_getter);p.copy=fn(row.record_copy);
        p.dtors[0]=fn(row.expected_destructor);p.dtors[1]=fn(row.storage_destructor);
        p.dtors[2]=fn(row.record_destructor);p.dtors[3]=fn(row.unexpected_destructor);
        if(!p.function||!p.storage||!p.tag||!p.outer||!p.dtors[0]||!p.dtors[1]||!p.dtors[2])return false;
        for(unsigned j=0;j<n;++j)if(plan.returns[j].function==p.function||plan.returns[j].parameter==p.parameter)return false;
        const auto* u=ClassOf(p.storage->type);const auto* record=ClassOf(row.error_type);
        if(!layout(u,16,true)||!layout(record,16,false)||!record->members||!record->members->next)return false;
        p.active=field(row.active_member,u,row.error?1:0,0);
        if(!p.active)return false;
        if(row.error) {
            const auto* uc=cls(row.unexpected_class);
            const auto* inner_field=field(row.inner_field,uc,0,0);
            if(!layout(uc,16,false)||!inner_field||ClassOf(inner_field->type)!=record||
               ClassOf(p.active->type)!=record||!p.inner||!p.getter||!p.copy||!p.dtors[3]||
               !p.enumerator||!p.enumerator->facts||p.enumerator->facts->entity!=row.enumerator||
               row.inner_init_count!=1||row.destructor_count!=4||row.tag_bits)return false;
            p.kind=field(record->members->variable,record,0,0);
            p.index=field(record->members->next->variable,record,1,8);
            if(!p.kind||!p.index)return false;
            ++errors;
        }else {
            if(p.inner||p.getter||p.copy||p.dtors[3]||p.enumerator||row.inner_init_count||
               row.destructor_count!=3||row.tag_bits!=1)return false;
            ++values;
        }
        ++n;
    }
    if(n!=3||errors!=2||values!=1)return false;
    out=plan;return true;
}
} // namespace sema
