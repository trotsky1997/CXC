// SPDX-License-Identifier: Apache-2.0
#include "sema/native_typed_facts.h"
#include "sema/editor_walk.h"
#include "sema/editor_location.h"
#include "sema/editor_type_kind_name.hpp"
#include "sema/editor_json_bytes.h"
#include "sema/expression_facts.h"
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
              const std::vector<NativeTypedImportOrigin>& origins)
        :unit_(unit),r_(report){
        for(const auto& o:origins)if(o.entity)imported_.emplace(o.entity,&o.module);
    }
    void binding(const Binding& b,uint32_t location) override{
        if(failed()||!b.entity||!seen_bindings_.insert(&b).second)return;
        Point p;if(!loc(location,p))return;
        if(decls_.size()+exprs_.size()>=kObservationLimit){fail("native typed facts observation budget exceeded");return;}
        decls_.push_back({std::move(p),entity(b.entity),type(b.type)});
        ++r_.work.declarations;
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
        if(x.call)++r_.work.direct_calls;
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
    std::vector<Declaration> decls_;std::vector<Expression> exprs_;
    std::vector<const Entity*> entities_;std::vector<const Type*> types_;
    std::unordered_map<const Entity*,uint32_t> entity_ids_;std::unordered_map<const Type*,uint32_t> type_ids_;
    std::unordered_map<const Entity*,const std::string*> imported_;
    std::unordered_set<const Binding*> seen_bindings_;std::unordered_set<const syntax::Expr*> seen_exprs_;
};
}
bool NativeTypedFactsReport::collect(const syntax::SyntaxUnit& unit,const std::string& src,uint32_t ed,bool strict,
                                    const std::vector<NativeTypedImport>& imports,const std::vector<NativeTypedImportOrigin>& origins)
{
    source=src;edition=ed;safety=strict?"strict":"ordinary-native";
    Collector collector(unit,*this,origins);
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
    lowered=true;
}
bool NativeTypedFactsReport::write(std::ostream& o)const{
    if(!complete())return false;
    o<<"{\"schema\":\"cxc.native-typed-facts.v1\",\"scope\":\"native-typed-facts-v1\",\"frontend\":\"CXCfronted\","
       "\"accepted\":true,\"target\":\"linux-x64\",\"columnUnit\":\"byte\",\"source\":";
    WriteString(o,source);o<<",\"cxxEdition\":"<<edition<<",\"safety\":";WriteString(o,safety);
    o<<semantic_json<<",\"lowering\":{\"functions\":"<<functions<<",\"blocks\":"<<blocks<<",\"instructions\":"<<instructions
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
