// SPDX-License-Identifier: Apache-2.0
#include "sema/native_typed_facts.h"
#include "sema/native_definition_facts.hpp"
#include "sema/native_impact_facts.hpp"
#include "sema/native_observed_declarations.hpp"
#include "sema/native_borrow_facts.hpp"
#include "sema/editor_walk.h"
#include "sema/editor_location.h"
#include "sema/editor_type_kind_name.hpp"
#include "sema/editor_json_bytes.h"
#include "sema/expression_facts.h"
#include "sema/conversions.h"
#include "sema/function_records.h"
#include "sema/template_records.h"
#include "sema/native_expected_source_observer.h"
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
constexpr size_t kIndirectResultLimit=256;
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
using RefObservation=NativeExpectedRefObservation<uint32_t>;
struct ExpectedResultCall {Point point;uint32_t entity=0,expected_class=0,result_type=0;};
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
    using ExpectedObserver=NativeExpectedSourceObserver<Collector,uint32_t,uint32_t,Point>;
    friend ExpectedObserver;
public:
    Collector(const syntax::SyntaxUnit& unit,NativeTypedFactsReport& report,
              const std::vector<NativeTypedImportOrigin>& origins,const SemanticGraph* graph)
        :unit_(unit),r_(report),observer_(*this,graph){
        for(const auto& o:origins)if(o.entity)imported_.emplace(o.entity,&o.module);
    }
    void binding(const Binding& b,uint32_t location) override{
        if(failed()||!b.entity||!seen_bindings_.insert(&b).second)return;
        Point p;if(!loc(location,p))return;
        if(decls_.size()+exprs_.size()>=kObservationLimit){fail("native typed facts observation budget exceeded");return;}
        decls_.push_back({std::move(p),entity(b.entity),type(b.type)});
        ++r_.work.declarations;
        if(b.entity->kind==EntityKind::Function) {
            const auto* fn=static_cast<const FunctionEntity*>(b.entity);
            observer_.observe_expected_caller(fn);
            observer_.observe_provider_function(fn);
        }
    }
    void return_statement(const syntax::ValueStmt& stmt) override{observer_.observe_return(stmt);}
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
               f.entity->type&&f.entity->type->canonical&&ExpectedObserver::same(f.entity->type->canonical->element,f.type)&&
               observer_.expected_pair(cls,pair)) {
                if(result_calls_.size()>=kNativeExpectedSiteLimit)expected_truncated_=true;
                else result_calls_.push_back({x.point,x.entity,entity(cls),x.type});
            }
        }
        exprs_.push_back(std::move(x));++r_.work.expressions;
    }
    void definitions(std::ostream& out,const SemanticGraph* graph,bool imported) const {
        native_definition_detail::Definitions(unit_,graph,entity_ids_).write(out,imported,r_.work.direct_calls);
    }
    void borrows(std::ostream& out,const SemanticGraph& graph) const {
        native_borrow_detail::BorrowFacts(unit_,graph,entity_ids_).write(out,entities_);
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
        out<<"],\"expectedReturnObservationsTruncated\":"<<((expected_truncated_||observer_.truncated())?"true":"false")<<",\"expectedReturnSites\":[";
        first=true;for(const auto& x:observer_.return_sites()) {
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
            out<<",\"providerAttempted\":"<<(x.provider_attempted?"true":"false")
               <<",\"providerVerified\":"<<(x.provider_verified?"true":"false")<<",\"providerFailure\":";
            if(x.provider_failure)WriteString(out,x.provider_failure);else out<<"null";
            field("providerId",x.provider);field("providerParameterId",x.provider_parameter);
            field("innerFieldId",x.inner_field);field("innerParameterId",x.inner_parameter);field("innerCopyId",x.inner_copy);
            field("expectedDestructorId",x.expected_destructor);field("storageDestructorId",x.storage_destructor);
            field("recordDestructorId",x.record_destructor);field("unexpectedDestructorId",x.unexpected_destructor);
            out<<",\"providerStatementCount\":"<<x.provider_statement_count<<",\"innerInitCount\":"<<x.inner_init_count
               <<",\"providerDestructorCount\":"<<x.destructor_count;
            out<<'}';
        }
        out<<"],\"expectedResultCalls\":[";
        first=true;for(const auto& x:result_calls_) {
            if(!first)out<<',';first=false;point(out,x.point);out<<",\"entityId\":";id(out,x.entity);
            out<<",\"expectedClassId\":";id(out,x.expected_class);out<<",\"resultTypeId\":";id(out,x.result_type);out<<'}';
        }
        out<<"],\"expectedCallerSites\":[";
        first=true;for(const auto& x:observer_.caller_sites()) {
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
    ExpectedObserver observer_;
    bool expected_truncated_=false;
    std::vector<ExpectedResultCall> result_calls_;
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
    if(impact_only) {
        if(strict||!imports.empty()||!origins.empty()||!graph) {
            error="impact facts require an ordinary non-module semantic graph";
            return false;
        }
        BoundedBuffer buffer;std::ostream stream(&buffer);
        native_impact_detail::Impact{}.write(stream,unit,graph,work);
        native_impact_detail::write_declaration_observations(stream,unit,graph,source);
        if(!stream){error="native impact facts serialization budget exceeded";return false;}
        semantic_json=std::move(buffer.bytes);
        collected=true;
        return true;
    }
    Collector collector(unit,*this,origins,graph);
    const auto result=WalkEditorFacts(unit.tree(),collector,{kWalkLimit});
    work.walk_nodes=result.visited;
    if(!result.complete){error="native typed facts walk budget exceeded";return false;}
    BoundedBuffer buffer;std::ostream stream(&buffer);
    if(!collector.finish(stream,unit.dependency_headers(true),imports))return false;
    // Keep the additive observation inside the existing report budget.
    // Older reports or no extension must be treated as a full TU invalidation.
    BoundedBuffer extra;std::ostream details(&extra);
    collector.definitions(details,graph,!imports.empty()||!origins.empty());
    if(details&&extra.bytes.size()<=kReportLimit-buffer.bytes.size())buffer.bytes+=extra.bytes;
    if(!strict&&graph&&imports.empty()&&origins.empty()) {
        BoundedBuffer view;std::ostream observations(&view);
        collector.borrows(observations,*graph);
        if(observations&&view.bytes.size()<=kReportLimit-buffer.bytes.size())buffer.bytes+=view.bytes;
    }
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
    if(impact_only) {
        if(!collected||!error.empty()||safety!="ordinary-native")return false;
        o<<"{\"schema\":\"cxc.native-impact-facts.v1\",\"scope\":\"ordinary-tu-v1\","
             "\"frontend\":\"CXCfronted\",\"accepted\":true,\"target\":\"linux-x64\","
             "\"safety\":\"ordinary-native\",\"source\":";
        WriteString(o,source);o<<",\"cxxEdition\":"<<edition<<semantic_json<<"}\n";
        return bool(o);
    }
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
