// SPDX-License-Identifier: Apache-2.0
#include "sema/native_typed_facts.h"
#include "sema/editor_walk.h"
#include "sema/editor_location.h"
#include "sema/editor_type_kind_name.hpp"
#include "sema/editor_json_bytes.h"
#include "sema/expression_facts.h"
#include "sema/conversions.h"
#include "sema/function_records.h"
#include "sema/template_records.h"
#include "sema/semantic_unit.h"
#include "syntax/syntax_unit.h"
#include "lex/identifier_table.h"
#include "lowir/program.h"

#include <ostream>
#include <streambuf>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace sema {
namespace {
constexpr uint32_t kWalkLimit=131072,kObservationLimit=65536,kIdentityLimit=4096,kParameterLimit=1024;
constexpr size_t kTextLimit=8*1024*1024,kReportLimit=16*1024*1024;
constexpr size_t kExpectedSiteLimit=128,kIndirectResultLimit=256;
using editor_dump_detail::WriteString;
class BoundedBuffer final : public std::streambuf {
public:
    std::string bytes;
protected:
    std::streamsize xsputn(const char* p,std::streamsize count) override {
        if(count<0||static_cast<size_t>(count)>kReportLimit-bytes.size())return 0;
        bytes.append(p,static_cast<size_t>(count));return count;
    }
    int_type overflow(int_type c) override {
        if(traits_type::eq_int_type(c,traits_type::eof()))return traits_type::not_eof(c);
        if(bytes.size()==kReportLimit)return traits_type::eof();
        bytes.push_back(traits_type::to_char_type(c));return c;
    }
};
struct Point {std::string file;uint64_t line=0,column=0;};
struct Declaration {Point point;uint32_t entity=0,type=0;};
struct Expression {Point point;uint32_t entity=0,type=0,target=0,result=0,kind=0,category=0,form=0;bool call=false,converted=false;};
struct RefObservation {
    uint32_t target=0,result=0,form=0,rank=0;
    bool temporary=false,rvalue=false,initialization=false;
};
struct ExpectedReturnSite {
    Point point;
    uint32_t expected_class=0,expected_primary=0,value_type=0,error_type=0,
        operand_type=0,result_type=0,outer_ctor=0,outer_pattern=0,unexpected_class=0,
        unexpected_ctor=0,unexpected_pattern=0,guide=0,selected_guide=0,enumerator=0,dynamic=0,category=0;
    bool error=false,initialization=false,constructor_body=false;
    const char* constructor_failure=nullptr;
    uint32_t storage_member=0,tag_member=0,active_member=0,source_parameter=0,
        selected_getter=0,record_copy=0,active_type=0,init_count=0,tag_bits=0;
    RefObservation result_argument,error_argument;
};
struct ExpectedResultCall {Point point;uint32_t entity=0,expected_class=0,result_type=0;};
struct ExpectedCallerSite {
    Point point;
    uint32_t caller=0,destination=0,callee=0,expected_class=0,result_type=0,
        tag=0,storage=0,boolean_getter=0,active_getter=0,active_member=0,leaf0=0,leaf1=0,
        read_count=0,guard_bit=0;
    bool verified=false,boolean_receiver_ref=false;
    const char* failure=nullptr;
};
void id(std::ostream& o,uint32_t n){if(n)o<<n;else o<<"null";}
void point(std::ostream& o,const Point& p){
    o<<"{\"file\":";WriteString(o,p.file);o<<",\"line\":"<<p.line<<",\"column\":"<<p.column;
}
const char* entity_kind(EntityKind k){
    switch(k){
    case EntityKind::Namespace:return "namespace";
    case EntityKind::NamespaceAlias:return "namespace-alias";
    case EntityKind::Class:return "class";
    case EntityKind::Enum:return "enum";
    case EntityKind::Typedef:return "typedef";
    case EntityKind::Variable:return "variable";
    case EntityKind::Function:return "function";
    case EntityKind::Enumerator:return "enumerator";
    case EntityKind::Parameter:return "parameter";
    case EntityKind::TemplateParameter:return "template-parameter";
    case EntityKind::AliasTemplate:return "alias-template";
    case EntityKind::Concept:return "concept";
    case EntityKind::ConstraintPredicate:return "constraint-predicate";
    }
    return "unknown";
}
const char* category(uint32_t k){
    switch(static_cast<ValueCategory>(k)){
    case ValueCategory::LValue:return "lvalue";
    case ValueCategory::XValue:return "xvalue";
    case ValueCategory::PRValue:return "prvalue";
    }return "unknown";
}
class Collector final : public EditorWalkVisitor {
public:
    Collector(const syntax::SyntaxUnit& unit,NativeTypedFactsReport& report,
              const std::vector<NativeTypedImportOrigin>& origins,const SemanticGraph* graph)
        :unit_(unit),r_(report),graph_(graph){
        for(const auto& o:origins)if(o.entity)imported_.emplace(o.entity,&o.module);
    }
    void binding(const Binding& b,uint32_t location) override{
        if(failed()||!b.entity||!seen_bindings_.insert(&b).second)return;
        Point p;if(!loc(location,p))return;
        if(decls_.size()+exprs_.size()>=kObservationLimit){fail("native typed facts observation budget exceeded");return;}
        decls_.push_back({std::move(p),entity(b.entity),type(b.type)});
        ++r_.work.declarations;
        if(b.entity->kind==EntityKind::Function)
            observe_expected_caller(static_cast<const FunctionEntity*>(b.entity));
    }
    void return_statement(const syntax::ValueStmt& stmt) override {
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
            enum_value=en->facts->entity;dynamic=ix->facts->entity;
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
        if(return_sites_.size()>=kExpectedSiteLimit){expected_truncated_=true;return;}
        if(!loc(stmt.location,row.point))return;
        row.expected_class=entity(cls);row.expected_primary=entity(owner);
        row.value_type=type(pair[0]->argument);row.error_type=type(pair[1]->argument);
        row.operand_type=type(f->type);row.result_type=type(c->result);
        row.outer_ctor=entity(outer);row.outer_pattern=entity(old);row.dynamic=entity(dynamic);
        row.category=static_cast<uint32_t>(f->category);row.initialization=c->initialization;row.result_argument=ref(c->argument);
        observe_constructor_body(row,cls,outer,pair,error_owner);
        return_sites_.push_back(std::move(row));
    }
    void expression(const syntax::Expr& e) override{
        if(failed()||!e.facts||!seen_exprs_.insert(&e).second)return;
        auto location=e.location;
        const syntax::Name* name=nullptr;
        if(e.kind==syntax::ExprKind::Id)name=static_cast<const syntax::IdExpr&>(e).name;
        else if(e.kind==syntax::ExprKind::Member)name=static_cast<const syntax::MemberExpr&>(e).member;
        if(name&&!name->components.empty()&&name->last().kind==syntax::NameComponentKind::Identifier)
            location=name->last().location;
        Point p;if(!loc(location,p))return;
        if(decls_.size()+exprs_.size()>=kObservationLimit){fail("native typed facts observation budget exceeded");return;}
        const auto& f=*e.facts;
        Expression x; x.point=std::move(p);x.kind=static_cast<uint32_t>(e.kind);
        x.entity=entity(f.entity);x.type=type(f.type);x.category=static_cast<uint32_t>(f.category);
        x.call=(f.flags&kDirectCall)!=0;
        if(f.conversion){
            x.converted=true;x.form=static_cast<uint32_t>(f.conversion->form);
            x.target=type(f.conversion->target);x.result=type(f.conversion->result);++r_.work.conversions;
        }
        if(x.call) {
            ++r_.work.direct_calls;
            const auto* cls=f.type?ClassOf(f.type):nullptr;
            const ExpectedPrimaryConstraintObservation* pair[2]={};
            if(e.kind==syntax::ExprKind::Call&&f.entity&&f.entity->kind==EntityKind::Function&&
               f.entity->type&&f.entity->type->canonical&&same(f.entity->type->canonical->element,f.type)&&
               expected_pair(cls,pair)) {
                if(result_calls_.size()>=kExpectedSiteLimit)expected_truncated_=true;
                else result_calls_.push_back({x.point,x.entity,entity(cls),x.type});
            }
        }
        exprs_.push_back(std::move(x));++r_.work.expressions;
    }
    bool finish(std::ostream& out,const std::vector<std::string>& deps,const std::vector<NativeTypedImport>& imports)
    {
        if(failed())return false;
        out<<",\"dependencies\":[";
        bool first=true;for(const auto& d:deps){if(!first)out<<',';first=false;if(!spend(d.size()))return false;WriteString(out,d);}
        r_.work.dependencies=deps.size();out<<"],\"imports\":[";
        first=true;for(const auto& m:imports){if(!first)out<<',';first=false;if(!spend(m.name.size()+m.bmi.size()))return false;
            out<<"{\"name\":";WriteString(out,m.name);out<<",\"bmi\":";WriteString(out,m.bmi);out<<'}';}
        out<<"],\"declarations\":[";
        first=true;for(const auto& d:decls_){if(!first)out<<',';first=false;point(out,d.point);out<<",\"entityId\":";id(out,d.entity);out<<",\"typeId\":";id(out,d.type);out<<'}';}
        out<<"],\"expressions\":[";
        first=true;for(const auto& x:exprs_){if(!first)out<<',';first=false;point(out,x.point);
            out<<",\"expressionKind\":"<<x.kind<<",\"valueCategory\":";WriteString(out,category(x.category));
            out<<",\"entityId\":";id(out,x.entity);out<<",\"typeId\":";id(out,x.type);
            out<<",\"directCall\":"<<(x.call?"true":"false")<<",\"conversion\":";
            if(x.converted){out<<"{\"form\":"<<x.form<<",\"targetTypeId\":";id(out,x.target);out<<",\"resultTypeId\":";id(out,x.result);out<<'}';}
            else out<<"null";
            out<<'}';}
        out<<"],\"expectedReturnObservationsTruncated\":"<<(expected_truncated_?"true":"false")<<",\"expectedReturnSites\":[";
        first=true;for(const auto& x:return_sites_) {
            if(!first)out<<',';first=false;point(out,x.point);
            out<<",\"errorAlternative\":"<<(x.error?"true":"false")<<",\"operandCategory\":";
            WriteString(out,category(x.category));out<<",\"initialization\":"<<(x.initialization?"true":"false");
            const auto field=[&](const char* key,uint32_t n){out<<",\""<<key<<"\":";id(out,n);};
            field("expectedClassId",x.expected_class);field("expectedPrimaryId",x.expected_primary);
            field("valueTypeId",x.value_type);field("errorTypeId",x.error_type);field("operandTypeId",x.operand_type);
            field("resultTypeId",x.result_type);field("outerConstructorId",x.outer_ctor);field("outerPatternId",x.outer_pattern);
            field("unexpectedClassId",x.unexpected_class);field("unexpectedConstructorId",x.unexpected_ctor);
            field("unexpectedPatternId",x.unexpected_pattern);field("guideId",x.guide);field("selectedGuideId",x.selected_guide);
            field("enumeratorId",x.enumerator);field("dynamicEntityId",x.dynamic);
            const auto reference=[&](const char* key,const RefObservation& y){
                out<<",\""<<key<<"\":{\"form\":"<<y.form<<",\"rank\":"<<y.rank<<",\"targetTypeId\":";id(out,y.target);
                out<<",\"resultTypeId\":";id(out,y.result);
                out<<",\"temporary\":"<<(y.temporary?"true":"false")<<",\"rvalueReference\":"<<(y.rvalue?"true":"false")
                    <<",\"initialization\":"<<(y.initialization?"true":"false")<<'}';
            };
            out<<",\"constructorBodyVerified\":"<<(x.constructor_body?"true":"false")<<",\"constructorFailure\":";
            if(x.constructor_failure)WriteString(out,x.constructor_failure);else out<<"null";
            field("storageMemberId",x.storage_member);field("tagMemberId",x.tag_member);
            field("activeMemberId",x.active_member);field("sourceParameterId",x.source_parameter);
            field("selectedGetterId",x.selected_getter);field("recordCopyId",x.record_copy);field("activeTypeId",x.active_type);
            out<<",\"constructorInitCount\":"<<x.init_count<<",\"tagBits\":"<<x.tag_bits;
            reference("resultArgument",x.result_argument);
            if(x.error)reference("errorArgument",x.error_argument);
            else out<<",\"errorArgument\":null";
            out<<'}';
        }
        out<<"],\"expectedResultCalls\":[";
        first=true;for(const auto& x:result_calls_) {
            if(!first)out<<',';first=false;point(out,x.point);out<<",\"entityId\":";id(out,x.entity);
            out<<",\"expectedClassId\":";id(out,x.expected_class);out<<",\"resultTypeId\":";id(out,x.result_type);out<<'}';
        }
        out<<"],\"expectedCallerSites\":[";
        first=true;for(const auto& x:caller_sites_) {
            if(!first)out<<',';first=false;point(out,x.point);
            out<<",\"verified\":"<<(x.verified?"true":"false")<<",\"failure\":";
            if(x.failure)WriteString(out,x.failure);else out<<"null";
            const auto field=[&](const char* key,uint32_t n){out<<",\""<<key<<"\":";id(out,n);};
            field("callerId",x.caller);field("destinationId",x.destination);field("calleeId",x.callee);
            field("expectedClassId",x.expected_class);field("resultTypeId",x.result_type);
            field("tagMemberId",x.tag);field("storageMemberId",x.storage);field("booleanGetterId",x.boolean_getter);
            field("activeGetterId",x.active_getter);field("activeMemberId",x.active_member);
            field("leaf0Id",x.leaf0);field("leaf1Id",x.leaf1);
            out<<",\"readCount\":"<<x.read_count<<",\"guardBit\":"<<x.guard_bit
                <<",\"booleanReceiverRefObserved\":"<<(x.boolean_receiver_ref?"true":"false")<<'}';
        }
        // Iterate actual interned identities; following actual primary/type
        // edges may append rows. IDs remain first-observation order.
        out<<"],\"entities\":[";
        for(size_t i=0;i<entities_.size()&&!failed();++i){
            const auto* e=entities_[i];if(i)out<<',';
            out<<"{\"id\":"<<i+1<<",\"kind\":";WriteString(out,entity_kind(e->kind));out<<",\"name\":";
            if(e->name){if(!spend(e->name->length))return false;WriteString(out,std::string(e->name->spelling,e->name->length));}else out<<"null";
            out<<",\"typeId\":";id(out,type(e->type));
            const auto* f=e->kind==EntityKind::Function?static_cast<const FunctionEntity*>(e):nullptr;
            out<<",\"defined\":"<<(f?(f->defined?"true":"false"):"null")
               <<",\"instantiated\":"<<(f?(f->instantiated?"true":"false"):"null")
               <<",\"primaryEntityId\":";id(out,f?entity(f->primary):0);
            if(f&&f->instantiated)++r_.work.template_instances;
            const auto it=imported_.find(e);out<<",\"imported\":"<<(it!=imported_.end()?"true":"false")<<",\"module\":";
            if(it==imported_.end())out<<"null";else{++r_.work.imported_entities;if(!spend(it->second->size()))return false;WriteString(out,*it->second);}
            out<<'}';
        }
        out<<"],\"types\":[";
        for(size_t i=0;i<types_.size()&&!failed();++i){
            const auto* t=types_[i];if(i)out<<',';
            out<<"{\"id\":"<<i+1<<",\"kind\":";WriteString(out,std::string(editor_type_kind_name(t->kind)));
            out<<",\"fundamental\":";if(t->kind==TypeKind::Fundamental)WriteString(out,FundamentalTypeName(t->fundamental));else out<<"null";
            out<<",\"cv\":"<<unsigned(t->cv)<<",\"elementTypeId\":";
            switch(t->kind){
            case TypeKind::Pointer:case TypeKind::LValueReference:case TypeKind::RValueReference:
            case TypeKind::MemberPointer:case TypeKind::Array:case TypeKind::Function:
            case TypeKind::Vector:case TypeKind::Complex:case TypeKind::BlockPointer:
            case TypeKind::Value:id(out,type(t->element));break;
            default:out<<"null";break;
            }
            out<<",\"parameterTypeIds\":[";
            if(t->kind==TypeKind::Function){
                if(t->param_count>kParameterLimit||(t->param_count&&!t->params)){fail("native typed facts parameter budget exceeded or unavailable");return false;}
                for(uint32_t j=0;j<t->param_count;++j){if(j)out<<',';id(out,type(t->params[j]));}
            }
            out<<"]}";
        }
        r_.work.type_rows=types_.size();r_.work.entity_rows=entities_.size();
        out<<']';if(!out)fail("native typed facts report byte budget exceeded");
        return !failed();
    }
private:
    static bool same(const Type* a,const Type* b){return a&&b&&a->canonical&&a->canonical==b->canonical;}
    static bool u64(const Type* t){return t&&t->kind==TypeKind::Fundamental&&!t->cv&&
        t->target==target_model::Target::Linux&&t->fundamental==FundamentalType::UnsignedLongInt&&
        FundamentalTypeSize(t->fundamental,t->target)==8;}
    bool expected_pair(const ClassEntity* cls,const ExpectedPrimaryConstraintObservation* (&pair)[2]) {
        if(!graph_||!cls||!cls->templ||!cls->templ->pattern||!cls->complete||cls->member_count!=2)return false;
        // Only actual already-observed selected expected constraints; no
        // query/instantiation and no guessed type from spelling.
        if(graph_->expected_primary_constraint_observations.rows().size()>kExpectedSiteLimit){expected_truncated_=true;return false;}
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
            if(caller_sites_.size()>=kExpectedSiteLimit){expected_truncated_=true;return;}
            const auto& site=sites[i];ExpectedCallerSite row;
            if(!loc(site.location,row.point))continue;
            row.caller=entity(fn);row.destination=entity(site.owner);row.callee=entity(site.callee);
            row.expected_class=entity(site.cls);row.result_type=type(site.call->facts->type);
            observe_caller_guard(row,site.owner,site.cls,site.pair,site.next);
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
        if(success) {
            if(count!=2)return;
            const auto* cmp=compare(terms[1]);const auto* e=cmp?cmp->left:nullptr;
            if(!e||e->kind!=syntax::ExprKind::Unary||!e->facts||!(e->facts->flags&kOperatorCall)||!(e->facts->flags&kDirectCall)||
               !e->facts->entity||e->facts->entity->kind!=EntityKind::Function||!scalar_read(e->facts,active->type))return;
            const auto& deref=static_cast<const syntax::UnaryExpr&>(*e);
            if(deref.op!=TokenKind::OP_STAR||!deref.operand||deref.operand->kind!=syntax::ExprKind::Id||
               !caller_ref(deref.operand->facts,owner)||!cmp->right||cmp->right->kind!=syntax::ExprKind::Literal||
               !cmp->right->facts||!same(cmp->right->facts->type,active->type))return;
            selected=static_cast<const FunctionEntity*>(e->facts->entity);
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
                if(selected&&selected!=method)return;selected=method;leaves[i]=field;
            }
        }
        row.failure="accessor-body";
        if(!selected||!active_method(selected,cls,pair[0],tag,storage,active,!success))return;
        row.failure=nullptr;row.verified=true;row.guard_bit=success?1:0;row.read_count=success?1:2;
        row.tag=entity(tag);row.storage=entity(storage);row.boolean_getter=entity(getter);
        row.active_getter=entity(selected);row.active_member=entity(active);row.leaf0=entity(leaves[0]);row.leaf1=entity(leaves[1]);
    }
    RefObservation ref(const Conversion* c) {
        return {type(c->target),type(c->result),static_cast<uint32_t>(c->form),static_cast<uint32_t>(c->rank),
            c->temporary,c->rvalue_reference,c->initialization};
    }
    bool failed()const{return !r_.error.empty();}
    void fail(const char* e){if(!failed())r_.error=e;}
    bool spend(size_t n){if(n>kTextLimit-text_){fail("native typed facts source spelling budget exceeded");return false;}text_+=n;return true;}
    bool loc(uint32_t at,Point& p){
        if(at==kNoLocation||!unit_.positions().has_diagnostic_location(at)||(unit_.builtin_begin()!=unit_.builtin_end()&&at>=unit_.builtin_begin()&&at<unit_.builtin_end()))return false;
        auto point=editor_location(unit_.positions(),at);
        if(!point.hasPoint||point.file.empty()||!point.line||!point.column||!spend(point.file.size()))return false;
        p={std::move(point.file),point.line,point.column};return true;
    }
    uint32_t type(const Type* t){
        if(!t||!t->canonical||failed())return 0;
        ++r_.work.type_requests;t=t->canonical;const auto it=type_ids_.find(t);if(it!=type_ids_.end())return it->second;
        if(types_.size()>=kIdentityLimit){fail("native typed facts type identity budget exceeded");return 0;}
        const auto n=static_cast<uint32_t>(types_.size()+1);types_.push_back(t);type_ids_.emplace(t,n);return n;
    }
    uint32_t entity(const Entity* e){
        if(!e||failed())return 0;
        ++r_.work.entity_requests;const auto it=entity_ids_.find(e);if(it!=entity_ids_.end())return it->second;
        if(entities_.size()>=kIdentityLimit){fail("native typed facts entity identity budget exceeded");return 0;}
        const auto n=static_cast<uint32_t>(entities_.size()+1);entities_.push_back(e);entity_ids_.emplace(e,n);return n;
    }
    const syntax::SyntaxUnit& unit_;NativeTypedFactsReport& r_;size_t text_=0;
    const SemanticGraph* graph_=nullptr;
    bool expected_truncated_=false;
    std::vector<ExpectedReturnSite> return_sites_;
    std::vector<ExpectedResultCall> result_calls_;
    std::vector<ExpectedCallerSite> caller_sites_;
    std::unordered_set<const FunctionEntity*> observed_caller_functions_;
    std::vector<Declaration> decls_;std::vector<Expression> exprs_;
    std::vector<const Entity*> entities_;std::vector<const Type*> types_;
    std::unordered_map<const Entity*,uint32_t> entity_ids_;std::unordered_map<const Type*,uint32_t> type_ids_;
    std::unordered_map<const Entity*,const std::string*> imported_;
    std::unordered_set<const Binding*> seen_bindings_;std::unordered_set<const syntax::Expr*> seen_exprs_;
};
}
bool NativeTypedFactsReport::collect(const syntax::SyntaxUnit& unit,const std::string& src,uint32_t ed,bool strict,
                                    const std::vector<NativeTypedImport>& imports,const std::vector<NativeTypedImportOrigin>& origins,const SemanticGraph* graph)
{
    source=src;edition=ed;safety=strict?"strict":"ordinary-native";
    Collector collector(unit,*this,origins,graph);
    const auto result=WalkEditorFacts(unit.tree(),collector,{kWalkLimit});
    work.walk_nodes=result.visited;
    if(!result.complete){error="native typed facts walk budget exceeded";return false;}
    BoundedBuffer buffer;std::ostream stream(&buffer);
    if(!collector.finish(stream,unit.dependency_headers(true),imports))return false;
    semantic_json=std::move(buffer.bytes);collected=true;return true;
}
void NativeTypedFactsReport::observe_lowering(const lowir::Program& program){
    symbols=program.symbols.size();
    for(const auto& f:program.functions)if(f.body){++functions;blocks+=f.body->blocks.size();instructions+=f.body->instructions.size();}
    // Actual lowered signature metadata only; no ABI classifier or
    // validation is invoked here. Explicitly distinguish declarations.
    for(size_t i=0;i<program.symbols.size();++i) {
        const auto& s=program.symbols[i];
        if(!lowir::is_function_kind(s.kind)||s.detail>=program.functions.size())continue;
        const auto& f=program.functions[s.detail];
        if(f.signature>=program.signatures.size())continue;
        const auto& sig=program.signatures[f.signature];
        if(!sig.parameter_count||sig.first_parameter>=program.parameters.size()||
           sig.parameter_count>program.parameters.size()-sig.first_parameter)continue;
        const auto& p=program.parameters_of(sig)[0];
        if(p.pass!=ir_model::PPM_INDIRECT_RESULT)continue;
        if(indirect_results.size()>=kIndirectResultLimit){indirect_results_truncated=true;break;}
        NativeTypedIndirectResult row;row.name=program.spelling(s.name);
        row.object=program.spelling(s.metadata.object?s.metadata.object:s.name);
        row.symbol=static_cast<uint32_t>(i);row.signature=f.signature;row.parameter_count=sig.parameter_count;
        row.pass=static_cast<uint32_t>(p.pass);row.alias=static_cast<uint32_t>(p.alias);
        row.pointer_bytes=p.type.is_pointer()?p.type.pointer_bytes():0;row.object_bytes=p.object_bytes;
        row.definition=s.kind==lowir::SymbolKind::FunctionDefinition;row.body=f.body!=nullptr;
        row.void_result=sig.result.is_void();row.exclusive=p.alias==ir_model::PALM_EXCLUSIVE_RESULT;
        indirect_results.push_back(std::move(row));
    }
    lowered=true;
}
bool NativeTypedFactsReport::write(std::ostream& o)const{
    if(!complete())return false;
    o<<"{\"schema\":\"cxc.native-typed-facts.v1\",\"scope\":\"native-typed-facts-v1\",\"frontend\":\"CXCfronted\","
       "\"accepted\":true,\"target\":\"linux-x64\",\"columnUnit\":\"byte\",\"source\":";
    WriteString(o,source);o<<",\"cxxEdition\":"<<edition<<",\"safety\":";WriteString(o,safety);
    o<<semantic_json<<",\"indirectResultsTruncated\":"<<(indirect_results_truncated?"true":"false")<<",\"indirectResults\":[";
    bool first=true;for(const auto& row:indirect_results) {
        if(!first)o<<',';first=false;o<<"{\"name\":";WriteString(o,row.name);o<<",\"objectName\":";WriteString(o,row.object);
        o<<",\"symbol\":"<<row.symbol<<",\"signature\":"<<row.signature<<",\"parameterCount\":"<<row.parameter_count
          <<",\"passMode\":"<<row.pass<<",\"aliasMode\":"<<row.alias<<",\"pointerBytes\":"<<row.pointer_bytes
          <<",\"objectBytes\":"<<row.object_bytes<<",\"definition\":"<<(row.definition?"true":"false")
          <<",\"hasBody\":"<<(row.body?"true":"false")<<",\"voidResult\":"<<(row.void_result?"true":"false")
          <<",\"exclusiveResult\":"<<(row.exclusive?"true":"false")<<'}';
    }
    o<<"],\"lowering\":{\"functions\":"<<functions<<",\"blocks\":"<<blocks<<",\"instructions\":"<<instructions
      <<",\"symbols\":"<<symbols<<"},\"work\":{\"walkNodes\":"<<work.walk_nodes<<",\"typeRequests\":"<<work.type_requests
      <<",\"typeRows\":"<<work.type_rows<<",\"entityRequests\":"<<work.entity_requests<<",\"entityRows\":"<<work.entity_rows
      <<",\"declarations\":"<<work.declarations<<",\"expressions\":"<<work.expressions<<",\"conversions\":"<<work.conversions
      <<",\"directCalls\":"<<work.direct_calls<<",\"templateInstances\":"<<work.template_instances<<",\"importedEntities\":"<<work.imported_entities
      <<",\"dependencies\":"<<work.dependencies<<"}}\n";
    return bool(o);
}
void report_native_typed_facts_stats(std::ostream& o,const std::string& source,const NativeTypedFactsReport* r){
    const NativeTypedFactsWork empty;const auto& w=r?r->work:empty;
    o<<"cppgm typed facts stats "<<source<<": requested="<<(r?1:0)<<" walk_nodes="<<w.walk_nodes
      <<" type_requests="<<w.type_requests<<" type_rows="<<w.type_rows<<" entity_requests="<<w.entity_requests
      <<" entity_rows="<<w.entity_rows<<" declarations="<<w.declarations<<" expressions="<<w.expressions<<"\n";
}
}
