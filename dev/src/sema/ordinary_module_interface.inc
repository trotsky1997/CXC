// SPDX-License-Identifier: Apache-2.0
#include "sema/ordinary_module_interface.h"
#include "sema/semantic_dump.h"
#include "sema/editor_json_bytes.h"
#include "sema/editor_walk.h"
#include "sema/expression_facts.h"
#include "sema/function_records.h"
#include "types/fundamental_type.h"
#include "sema/semantic_unit.h"
#include "lex/identifier_table.h"
#include <algorithm>

namespace sema {
namespace {
std::string ordinary_qualified(const Scope* scope,const Identifier& name) {
    std::string result(name.spelling,name.length);
    while(scope&&scope->parent) {
        if(scope->kind!=ScopeKind::Namespace||!scope->entity||!scope->entity->name)return {};
        result=std::string(scope->entity->name->spelling)+"::"+result;
        scope=scope->parent;
    }
    return result;
}
const char* ordinary_kind(BindingKind k) {
    switch(k) {
    case BindingKind::Type:return "type";
    case BindingKind::TypeAlias:return "alias";
    case BindingKind::Function:return "function";
    case BindingKind::Variable:return "variable";
    case BindingKind::Enumerator:return "enumerator";
    case BindingKind::Concept:return "concept";
    default:return nullptr;
    }
}
bool ordinary_internal(const Entity& e) {
    if(e.kind==EntityKind::Function)return static_cast<const FunctionEntity&>(e).internal_linkage;
    if(e.kind==EntityKind::Variable)return static_cast<const VariableEntity&>(e).internal_linkage;
    return false;
}
}

void OrdinaryModuleAnalysis::expose(const Exposed& item) {
    if(!published[item.scope].insert(item.binding->entity).second)return;
    if(pending.size()>=16384)throw SemanticError(0,"ordinary module export budget exceeded");
    pending.push_back(item);
}
void OrdinaryModuleAnalysis::publish(Scope& scope,Binding& b,uint32_t at) {
    const auto* label=ordinary_kind(b.kind);
    if(!label||!b.name||!b.entity||b.invisible)return;
    // declare_alias_template suppresses the dump line for its lookup
    // binding. The declared template itself is exportable. The synthetic
    // typedefs for individual specializations remain hidden.
    if(b.hidden && !(b.kind==BindingKind::TypeAlias && b.entity->kind==EntityKind::AliasTemplate))return;
    auto qualified=ordinary_qualified(&scope,*b.name);
    if(qualified.empty()||ordinary_internal(*b.entity))
        throw SemanticError(at,"ordinary module cannot export an internal entity");
    const auto* actual=b.type?b.type:b.entity->type;
    std::string type;
    if(actual)AppendTypeSpelling(actual->canonical,type);
    else if(b.kind==BindingKind::Concept)type="concept";
    else if(b.kind==BindingKind::TypeAlias)type="alias-template";
    if(type.empty()||type.size()>16384||qualified.size()>4096)
        throw SemanticError(at,"unsupported ordinary module export type or name");
    const auto line=sources.line_of(at),column=sources.column_of(at);
    if(!line||line>UINT32_MAX||!column||column>UINT32_MAX)
        throw SemanticError(at,"invalid ordinary module export source location");
    expose({&scope,&b,{std::move(qualified),label,std::move(type),sources.file_of(at),
            static_cast<uint32_t>(line),static_cast<uint32_t>(column)}});
}
void OrdinaryModuleAnalysis::bind(Scope& scope,Binding& b) {
    // Language-provided allocation and deallocation functions precede
    // all units. A declaration of an overload in a private header must
    // not hide those predeclared functions from another unit.
    if(!started&&!index&&b.entity)predeclared.insert(b.entity);
    // GNU builtins have the same global lifetime but are materialized
    // on first use. The enclosing source declaration does not own the
    // compiler's hidden binding, even when it first uses it in a module.
    if(!scope.parent && b.hidden && !b.introduced_by_using && b.kind==BindingKind::Function &&
       b.entity && b.entity->kind==EntityKind::Function &&
       static_cast<const FunctionEntity*>(b.entity)->gnu_builtin!=GnuBuiltin::None) {
        predeclared.insert(b.entity);
        return;
    }
    if(!started||!active||!b.name||!b.entity||b.kind==BindingKind::Namespace)return;
    if(declarations.size()>=262144)throw SemanticError(active->location,"ordinary module declaration budget exceeded");
    declarations.push_back({&scope,&b,index,sources.file_of(active->location)});
    if(exporting)publish(scope,b,active->location);
}
void OrdinaryModuleAnalysis::introduce(Scope& scope,Binding& b,uint32_t at) {
    if(started&&exporting&&active&&active->kind==syntax::DeclKind::UsingDeclaration)publish(scope,b,at);
}

// A function template may first be demanded while the caller sees only
// exported names. Keep its actual definition context, still subject to
// the normal ordinal cutoff within that context. A direct, unbounded
// consumer lookup always uses the current, filtered namespace table.
void OrdinaryModuleAnalysis::remember(SemanticGraph& g) {
    if(declarations.empty()||(!points.empty()&&points.back().ordinal==g.bindings))return;
    last_closed_ordinal=g.bindings;
    points.push_back({g.bindings,{}});
    auto& names=points.back().names;
    for(const auto& d:declarations) {
        const auto k=key(d.scope,d.binding->name);
        if(!names.count(k))names.emplace(k,*g.names.entry(d.scope,d.binding->name));
    }
    g.names.set_definition_view(this);
}
const NameEntry* OrdinaryModuleAnalysis::at(uint32_t limit,uint64_t k,const NameEntry* current)const {
    const auto p=std::lower_bound(points.begin(),points.end(),limit,
        [](const DefinitionPoint& item,uint32_t n){return item.ordinal<n;});
    if(p==points.end())return current;
    const auto name=p->names.find(k);
    return name==p->names.end()?current:&name->second;
}

void OrdinaryModuleAnalysis::visibility(SemanticGraph& g,bool purview) {
    for(const auto& [scope,names]:hidden)
        for(const auto& [name,entry]:names)*g.names.entry(scope,name)=entry;
    hidden.clear();
    if(!index)return;
    const auto& unit=sources.units[index];
    std::map<Scope*,std::set<const Entity*>> visible;
    if(purview)for(const auto& dep:unit.document.imports) {
        const auto found=exports.find(dep.name);
        if(found==exports.end())throw SemanticError(dep.location,"unresolved ordinary module import");
        for(const auto& item:found->second)visible[item.scope].insert(item.binding->entity);
    }
    // A declaration separately included in the current source retains
    // its actual shared global-module identity. A private declaration
    // cannot be made visible just by citing an interface which uses it.
    std::map<Scope*,std::set<const Identifier*>> touched;
    for(const auto& d:declarations) {
        if(d.origin==index||unit.headers.count(d.file))visible[d.scope].insert(d.binding->entity);
        else touched[d.scope].insert(d.binding->name);
    }
    for(const auto& [scope,names]:touched)for(const auto* key:names) {
        auto& entry=*g.names.entry(scope,key);
        auto allowed=[&](const Binding* b){return !b||predeclared.count(b->entity)||visible[scope].count(b->entity);};
        if(allowed(entry.type)&&allowed(entry.tag)&&allowed(entry.value)&&!entry.functions)continue;
        hidden[scope][key]=entry;
        if(!allowed(entry.type))entry.type=nullptr;
        if(!allowed(entry.tag))entry.tag=nullptr;
        if(!allowed(entry.value))entry.value=nullptr;
        if(entry.functions) {
            FunctionList* list=nullptr;
            auto** tail=&list;
            for(auto* p=entry.functions;p;p=p->next)if(allowed(p->binding)) {
                *tail=g.arena.allocate_array<FunctionList>(1);
                **tail={p->binding,nullptr};tail=&(*tail)->next;
            }
            entry.functions=list;
            if(!entry.value&&list)entry.value=list->binding;
        }
    }
}
void OrdinaryModuleAnalysis::finish() {
    const auto& unit=sources.units[index];
    OrdinaryModuleInterface result{unit.name,unit.source,unit.digest,{},{}};
    std::set<std::string> seen;
    for(const auto& imp:unit.document.imports) {
        if(!seen.insert(imp.name).second)
            throw SemanticError(imp.location,"duplicate ordinary module import");
        const auto prior=exports.find(imp.name);
        if(prior==exports.end())throw SemanticError(imp.location,"unresolved ordinary module import");
        result.imports.push_back({imp.name,imp.exported});
        if(imp.exported)for(const auto& e:prior->second)expose(e);
    }
    if(!unit.name.empty()&&pending.empty())
        throw SemanticError(unit.document.introducer.location,"ordinary module has no visible exports");
    for(const auto& e:pending)result.exports.push_back(e.record);
    exports.emplace(unit.name,std::move(pending));
    interfaces.push_back(std::move(result));
    pending.clear();published.clear();started=false;exporting=false;
}
void OrdinaryModuleAnalysis::boundary(uint32_t at,SemanticGraph& g) {
    while(index<sources.units.size()) {
        const auto& unit=sources.units[index];
        if(at<unit.begin)return;
        if(!started) {
            started=true;
            if(at!=unit.purview)visibility(g,false);
        }
        if(at==unit.purview) {
            if(at!=unit.begin)remember(g);
            visibility(g,true);
        }
        if(at==unit.end) {
            if(index+1<sources.units.size())remember(g);
            finish();++index;continue;
        }
        const auto& d=unit.document.declarations.at(at-unit.begin);
        exporting=d.form!=syntax::WrittenExportForm::None;
        if(unit.name.empty()||at<unit.purview)return;
        if(d.declaration->kind!=syntax::DeclKind::Linkage&&!ordinary_using_group(*d.declaration))
            throw SemanticError(d.declaration->location,"ordinary module requires global C++ declarations or using-declarations");
        if(d.declaration->kind==syntax::DeclKind::Linkage) {
            const auto& link=*static_cast<const syntax::LinkageDecl*>(d.declaration);
            if(!link.braced||std::string_view(link.language.text,link.language.length)!="C++")
                throw SemanticError(d.export_location,"ordinary module supports only braced C++ linkage exports");
        }
        return;
    }
}


// Closed revalidation of a single non-exported inline definition. The
// optional v1 query sample is deliberately not an input to this proof.
namespace {
bool isolated_function(const FunctionEntity& f,const SemanticGraph& g) {
    const auto* t=f.type?f.type->canonical:nullptr;
    if(!t||t->kind!=TypeKind::Function||t->variadic||t->param_count||!t->element||
       t->element->kind!=TypeKind::Fundamental||t->element->fundamental!=FundamentalType::Int||
       t->element->cv||!f.defined||!f.body||!f.is_inline||f.used||f.is_constexpr||f.is_consteval||
       f.c_linkage||f.member||f.is_operator||f.templated||f.templ||f.instantiated||f.primary||
       f.placeholder_result||f.always_inline||f.gnu_inline||f.constraint_predicate||f.contracts||
       f.denotes||f.implicit||f.naked||f.noreturn||f.noexcept_pending||f.unanalyzed_body||
       f.builtin!=BuiltinFunction::None||f.gnu_builtin!=GnuBuiltin::None||
       f.demand_node||f.demands||f.definition_demanded||f.demand_mark||f.default_arguments)return false;
    return !g.asm_label(&f)&&!g.symbol_attributes(&f)&&!g.throw_specification(&f)&&
        g.startup_functions.index.find(&f)==PointerMap::kMissing&&
        g.shutdown_functions.index.find(&f)==PointerMap::kMissing&&
        g.object_alias_index.find(&f)==PointerMap::kMissing;
}

bool isolated_body(const syntax::FunctionDecl& d,const FunctionEntity& f,const syntax::OrdinaryModuleGraph& s,
                   OrdinaryPrivateProof& proof) {
    using namespace syntax;
    const auto* declarator=d.declarator;
    if(!declarator||d.attributes||declarator->attributes||declarator->nested||!declarator->pointers.empty()||
       !declarator->name||declarator->name->global||declarator->name->components.size!=1||
       declarator->name->last().identifier!=f.name||declarator->suffixes.size!=1)return false;
    const auto& suffix=declarator->suffixes[0];
    if(suffix.kind!=DeclaratorSuffixKind::Function||!suffix.parameters||!suffix.parameters->parameters.empty()||
       suffix.parameters->ellipsis||!suffix.qualifiers.empty())return false;
    if(d.specifiers.size!=2)return false;
    bool inlined=false,integer=false;
    for(const auto& spec:d.specifiers) {
        if(spec.kind!=DeclSpecKind::Keyword)return false;
        if(spec.keyword==TokenKind::KW_INLINE)inlined=true;
        if(spec.keyword==TokenKind::KW_INT)integer=true;
    }
    const auto* body=d.body.body;
    if(!inlined||!integer||f.body!=&d.body||!body||d.body.try_block||d.body.ctor_initializer||
       body->items.size!=1||body->items[0]->kind!=StmtKind::Return)return false;
    const auto* ret=static_cast<const ValueStmt*>(body->items[0]);
    if(!ret->value||ret->value->kind!=ExprKind::Literal)return false;
    const auto* value=static_cast<const LiteralExpr*>(ret->value);
    if(value->bit_int||value->floating||value->has_string_value||value->imaginary||!value->facts||
       !value->facts->type||value->facts->type->kind!=TypeKind::Fundamental||
       value->facts->type->fundamental!=FundamentalType::Int||value->facts->flags||
       !value->spelling.length||value->spelling.length>9||value->location<=ret->location)return false;
    proof.literal.assign(value->spelling.text,value->spelling.length);
    if(proof.literal.front()=='0')return false;
    uint32_t number=0;
    for(char c:proof.literal) {
        if(c<'0'||c>'9')return false;
        number=number*10+static_cast<unsigned>(c-'0');
    }
    if(number!=value->facts->value)return false;
    // A directly written keyword pins this location to a real source
    // image. The driver also checks the intervening and literal bytes.
    WrittenIdentifierRange anchor;
    if(!s.written_identifier_range(ret->location,"return",anchor)||!anchor.physical_identity||
       s.file_of(value->location)!=anchor.file||anchor.file!=s.units[proof.unit].source)return false;
    proof.device=anchor.device;
    proof.inode=anchor.inode;
    proof.after_return=anchor.end_byte;
    proof.offset=anchor.begin_byte+value->location-ret->location;
    proof.literal_location=value->location;
    return proof.offset>proof.after_return&&proof.offset-proof.after_return<=256;
}

bool isolated_definition(const syntax::Decl& d,const FunctionEntity& f,const syntax::OrdinaryModuleGraph& s,
                         OrdinaryPrivateProof& proof,unsigned depth) {
    using namespace syntax;
    if(depth>=32)return false;
    if(d.kind==DeclKind::Function) {
        const auto& fn=static_cast<const FunctionDecl&>(d);
        return fn.declared&&fn.declared->entity==&f&&isolated_body(fn,f,s,proof);
    }
    if(d.kind!=DeclKind::Namespace&&d.kind!=DeclKind::Linkage)return false;
    const auto children=d.kind==DeclKind::Namespace?static_cast<const NamespaceDecl&>(d).declarations:
        static_cast<const LinkageDecl&>(d).declarations;
    for(const auto* child:children)
        if(isolated_definition(*child,f,s,proof,depth+1))return true;
    return false;
}
}

const FunctionEntity* OrdinaryModuleAnalysis::prove_private(const std::string& name,const SemanticGraph& graph,
                                                             OrdinaryPrivateProof& proof)const {
    const Entry* owner=nullptr;
    proof.reason="no-unique-binding";
    for(const auto& d:declarations) {
        const auto* id=d.binding->name;
        if(id&&name.size()==id->length&&name.compare(0,name.size(),id->spelling,id->length)==0) {
            if(owner||d.binding->kind!=BindingKind::Function||!d.binding->entity||
               d.binding->entity->kind!=EntityKind::Function||d.binding->introduced_by_using)return nullptr;
            owner=&d;
        }
    }
    if(!owner)return nullptr;
    proof.unit=owner->origin;
    const auto* f=static_cast<const FunctionEntity*>(owner->binding->entity);
    proof.reason="exported";
    for(const auto& group:exports)
        for(const auto& entry:group.second)if(entry.binding->entity==f)return nullptr;
    proof.reason="referenced-or-unsupported-function";
    if(!isolated_function(*f,graph))return nullptr;
    proof.reason="unsupported-definition";
    const auto& unit=sources.units[proof.unit];
    bool found=false;
    for(const auto& entry:unit.document.declarations)
        if(entry.fragment==syntax::WrittenModuleFragment::Purview&&entry.form==syntax::WrittenExportForm::None&&
           entry.declaration->kind==syntax::DeclKind::Linkage&&
           isolated_definition(*entry.declaration,*f,sources,proof,0)) {
            found=true;
            break;
        }
    if(!found)return nullptr;
    // The complete parser runs have compiler-interned identifier identity
    // across the graph. Reject *any* additional spelling, even in an
    // uninstantiated template or a discarded, unevaluated expression.
    proof.reason="identifier-not-isolated";
    unsigned uses=0;
    for(const auto& source:sources.units) {
        const auto& run=source.parser_tokens;
        for(uint32_t i=0;i<run.size;++i) {
            const auto& token=run.tokens[i];
            if(token.is_identifier()&&token.identifier==f->name&&++uses>1)return nullptr;
        }
    }
    if(uses!=1)return nullptr;
    proof.reason="isolated-private-literal";
    return f;
}

// The namespace table and its overload chains are mutable. Copy actual
// lookup results synchronously, before another declaration can extend them.
// IDs join this action only. In particular, a miss is not permission to
// cache a negative lookup or to omit validation of an imported BMI.
struct OrdinaryModuleAnalysis::Queries final : OrdinaryLookupObserver, EditorWalkVisitor {
    static constexpr uint32_t max_lookups=16384,max_candidates=65536,max_entities=16384;
    static constexpr uint32_t max_nodes=262144,max_calls=8192,max_frames=64;
    static constexpr uint32_t max_text=2u<<20,max_field=4096;
    struct Lookup {
        size_t unit;
        uint32_t scope,limit,binding,ordinal,first,count;
        LookupFilter filter;
        bool qualified,found,ambiguous;
        const Identifier* name;
    };
    const OrdinaryModuleAnalysis& analysis;
    SemanticGraph& graph;
    std::map<const Entity*,uint32_t> ids;
    struct Result {
        const Entity* entity;
        const Entry* first=nullptr;
        const OrdinaryModuleExport* interface_record=nullptr;
        uint32_t exported=0;
    };
    std::vector<Result> entities;
    std::vector<Lookup> lookups;
    std::vector<uint32_t> candidates;
    uint64_t requested=0;
    uint32_t remaining=max_text,nodes=0,calls=0,root=0;
    bool lookup_limit=false,entity_limit=false,node_limit=false,row_limit=false,text_limit=false;
    std::ostream* stream=nullptr;

    Queries(const OrdinaryModuleAnalysis& owner,SemanticGraph& semantic)
        :analysis(owner),graph(semantic) {}
    uint32_t id(const Entity* entity) {
        if(!entity)return 0;
        const auto found=ids.find(entity);
        if(found!=ids.end())return found->second;
        if(entities.size()==max_entities){entity_limit=true;return 0;}
        entities.push_back({entity});
        const auto index=static_cast<uint32_t>(entities.size());
        ids.emplace(entity,index);
        return index;
    }
    void lookup(bool qualified,const Scope* scope,const Identifier* name,LookupFilter filter,
                uint32_t limit,const LookupResult& result)override {
        ++requested;
        if(lookup_limit)return;
        if(lookups.size()>=max_lookups){lookup_limit=true;return;}
        const auto first=static_cast<uint32_t>(candidates.size());
        for(auto* f=result.functions;f;f=f->next) {
            // Never publish a prefix as the candidate set of a lookup.
            if(candidates.size()==max_candidates){lookup_limit=true;return;}
            candidates.push_back(f->binding?id(f->binding->entity):0);
        }
        const auto* b=result.binding;
        lookups.push_back({analysis.index,scope?scope->id:UINT32_MAX,limit,b?id(b->entity):0,b?b->ordinal:0,
            first,static_cast<uint32_t>(candidates.size())-first,filter,qualified,result.found(),result.ambiguous,name});
    }
    void number(uint32_t n) {
        if(n)*stream<<n;
        else *stream<<"null";
    }
    void text(const char* data,size_t count) {
        if(count>max_field||count>remaining){text_limit=true;*stream<<"null";return;}
        remaining-=static_cast<uint32_t>(count);
        editor_dump_detail::WriteStringBytes(*stream,data,count);
    }
    void text(const std::string& value){text(value.data(),value.size());}
    void spelling(const Identifier* name) {
        if(name)text(name->spelling,name->length);
        else *stream<<"null";
    }
    void source(size_t i) {
        number(i<analysis.interfaces.size()?static_cast<uint32_t>(i+1):0);
    }
    void location(uint32_t at) {
        const auto& s=analysis.sources;
        if(at==UINT32_MAX||!s.has_diagnostic_location(at)){*stream<<"null";return;}
        *stream<<R"({"file":)";
        text(s.file_of(at));
        *stream<<R"(,"line":)"<<s.line_of(at)<<R"(,"column":)"<<s.column_of(at)<<'}';
    }
    void units() {
        auto& out=*stream;
        for(size_t i=0;i<analysis.interfaces.size();++i) {
            if(i)out<<',';
            const auto& unit=analysis.interfaces[i];
            out<<R"({"unit":)"<<(i+1)<<R"(,"module":)";
            text(unit.module);
            out<<R"(,"source":)";text(unit.source);
            out<<R"(,"tokenDigest":)";text(unit.digest);
            out<<R"(,"imports":[)";
            for(size_t k=0;k<unit.imports.size();++k) {
                if(k)out<<',';
                out<<R"({"module":)";text(unit.imports[k].name);
                out<<R"(,"reexport":)"<<(unit.imports[k].reexport?"true":"false")<<'}';
            }
            out<<"]}";
        }
    }
    void names() {
        auto& out=*stream;
        bool first=true;
        for(const auto& item:lookups) {
            if(!first)out<<',';
            first=false;
            out<<R"({"unit":)";source(item.unit);
            out<<R"(,"scope":)"<<item.scope<<R"(,"qualified":)"<<(item.qualified?"true":"false")
               <<R"(,"filter":)"<<static_cast<unsigned>(item.filter)<<R"(,"name":)";
            spelling(item.name);
            out<<R"(,"ordinalLimit":)";
            if(item.limit==NameLookup::kNoLimit)out<<"null";
            else out<<item.limit;
            out<<R"(,"found":)"<<(item.found?"true":"false")
               <<R"(,"ambiguous":)"<<(item.ambiguous?"true":"false")<<R"(,"binding":)";
            number(item.binding);
            out<<R"(,"bindingOrdinal":)";number(item.ordinal);
            out<<R"(,"functions":[)";
            for(uint32_t i=0;i<item.count;++i) {
                if(i)out<<',';
                number(candidates[item.first+i]);
            }
            out<<"]}";
        }
    }

    // A proof is populated by the existing constant interpreter. Do not
    // demand an evaluation, fold a runtime call, or use an unstable value.
    void witness(const syntax::Expr& e,const FunctionEntity& fn) {
        auto& out=*stream;
        const auto* p=graph.constant_call_proof(&e);
        if(!p)out<<"null";
        else if(!p->stable||p->function!=&fn||!p->type||p->type->kind!=TypeKind::Fundamental)
            out<<R"({"stable":false})";
        else {
            out<<R"({"stable":true,"type":")"<<FundamentalTypeName(p->type->fundamental)
               <<R"(","bits":")"<<p->bits<<R"("})";
        }
    }
    void defaults(const syntax::CallExpr& e,const FunctionEntity& fn) {
        auto& out=*stream;
        const auto* type=fn.type?fn.type->canonical:nullptr;
        if(fn.member||fn.templated||!type||type->kind!=TypeKind::Function||type->variadic||
           type->param_count<e.arguments.size||type->param_count>64) {
            out<<"null";
            return;
        }
        out<<'[';
        for(uint32_t k=e.arguments.size;k<type->param_count;++k) {
            if(k!=e.arguments.size)out<<',';
            const auto* arg=fn.default_arguments?fn.default_arguments[k]:nullptr;
            if(!arg){out<<"null";continue;}
            out<<R"({"parameter":)"<<k<<R"(,"site":)";
            location(arg->location);
            if(arg->kind==syntax::ExprKind::Literal&&arg->facts&&arg->facts->type&&
               arg->facts->type->kind==TypeKind::Fundamental&&
               (arg->facts->type->fundamental==FundamentalType::Int||
                arg->facts->type->fundamental==FundamentalType::UnsignedInt)&&
               !(arg->facts->flags&(kUserLiteral|kUserConverted)))
                out<<R"(,"integerBits":")"<<arg->facts->value<<'"';
            out<<'}';
        }
        out<<']';
    }
    void expression(const syntax::Expr& e)override {
        if(e.kind!=syntax::ExprKind::Call||!e.facts||!(e.facts->flags&kDirectCall))return;
        if(calls==max_calls){row_limit=true;return;}
        auto& out=*stream;
        const auto& call=static_cast<const syntax::CallExpr&>(e);
        const auto* entity=e.facts->entity;
        if(calls++)out<<',';
        out<<R"({"site":)";location(e.location);
        out<<R"(,"root":)";number(root);
        out<<R"(,"selected":)";number(id(entity));
        out<<R"(,"arguments":)"<<call.arguments.size
           <<R"(,"virtual":)"<<((e.facts->flags&kVirtualCall)?"true":"false");
        if(entity&&entity->kind==EntityKind::Function) {
            const auto& fn=static_cast<const FunctionEntity&>(*entity);
            out<<R"(,"constant":)";witness(e,fn);
            out<<R"(,"defaults":)";defaults(call,fn);
        }
        out<<'}';
    }
    // Use only a lexical envelope, not an inferred dynamic caller. In
    // particular this label does not reparent local classes or lambdas.
    void walk(syntax::Decl* d,uint32_t depth) {
        using namespace syntax;
        if(!d||node_limit)return;
        if(depth>=max_frames||nodes>=max_nodes){node_limit=true;return;}
        if(d->kind==DeclKind::Namespace||d->kind==DeclKind::Linkage) {
            ++nodes;
            const auto children=d->kind==DeclKind::Namespace?
                static_cast<const NamespaceDecl*>(d)->declarations:static_cast<const LinkageDecl*>(d)->declarations;
            for(auto* child:children) {
                walk(child,depth+1);
                if(node_limit)break;
            }
            return;
        }
        const Binding* b=nullptr;
        if(d->kind==DeclKind::Function)b=static_cast<const FunctionDecl*>(d)->declared;
        if(d->kind==DeclKind::Simple) {
            const auto list=static_cast<const SimpleDecl*>(d)->declarators;
            if(list.size==1)b=list[0].declared;
        }
        root=id(b?b->entity:nullptr);
        const TranslationUnit view{{&d,1}};
        const auto result=WalkEditorFacts(view,*this,{max_nodes-nodes});
        nodes+=result.visited;
        if(!result.complete)node_limit=true;
    }
    void annotate() {
        for(const auto& entry:analysis.declarations) {
            auto i=ids.find(entry.binding->entity);
            if(i!=ids.end()&&!entities[i->second-1].first)
                entities[i->second-1].first=&entry;
        }
        for(size_t n=0;n<analysis.interfaces.size();++n) {
            const auto found=analysis.exports.find(analysis.interfaces[n].module);
            if(found==analysis.exports.end())continue;
            for(const auto& item:found->second) {
                auto i=ids.find(item.binding->entity);
                if(i==ids.end())continue;
                auto& result=entities[i->second-1];
                if(!result.interface_record)result.interface_record=&item.record;
                result.exported|=uint32_t(1)<<n;
            }
        }
    }
    void entity_rows() {
        auto& out=*stream;
        for(uint32_t i=0;i<entities.size();++i) {
            if(i)out<<',';
            const auto& r=entities[i];
            const auto& e=*r.entity;
            out<<R"({"id":)"<<(i+1)<<R"(,"name":)";spelling(e.name);
            out<<R"(,"kind":)"<<static_cast<unsigned>(e.kind)<<R"(,"firstUnit":)";
            if(r.first)source(r.first->origin);else out<<"null";
            out<<R"(,"exportedBy":[)";
            bool first=true;
            for(size_t k=0;k<analysis.interfaces.size();++k) {
                if(!(r.exported&(uint32_t(1)<<k)))continue;
                if(!first)out<<',';
                first=false;
                source(k);
            }
            out<<']';
            if(const auto* record=r.interface_record) {
                out<<R"(,"exportedName":)";text(record->name);
                out<<R"(,"exportedType":)";text(record->type);
            }
            if(e.kind==EntityKind::Function) {
                const auto& fn=static_cast<const FunctionEntity&>(e);
                out<<R"(,"definition":)";
                if(fn.definition_location)location(fn.definition_location-1);else out<<"null";
                out<<R"(,"constexpr":)"<<(fn.is_constexpr?"true":"false")
                   <<R"(,"inline":)"<<(fn.is_inline?"true":"false");
            }
            if(e.kind==EntityKind::Variable) {
                const auto& v=static_cast<const VariableEntity&>(e);
                if(v.constant==ConstantState::Value&&v.value.type&&v.value.type->kind==TypeKind::Fundamental)
                    out<<R"(,"constant":{"type":")"<<FundamentalTypeName(v.value.type->fundamental)
                       <<R"(","bits":")"<<v.value.bits<<R"("})";
            }
            out<<'}';
        }
    }
    void write(std::ostream& out,const syntax::TranslationUnit& tree,uint32_t edition,bool exceptions) {
        stream=&out;
        out<<R"({"schema":"cxc.native-ordinary-queries.v1","target":"linux-x64","complete":false,)"
           <<R"("reusable":false,"cxxEdition":)"<<edition<<R"(,"exceptions":)"<<(exceptions?"true":"false")
           <<R"(,"units":[)";
        units();
        out<<R"(],"lookups":[)";
        names();
        out<<R"(],"calls":[)";
        for(auto* d:tree.declarations) {
            walk(d,0);
            if(node_limit)break;
        }
        annotate();
        out<<R"(],"entities":[)";
        entity_rows();
        out<<R"(],"work":{"lookups":)"<<requested<<R"(,"nodes":)"<<nodes
           <<R"(,"lookupLimit":)"<<(lookup_limit?"true":"false")
           <<R"(,"entityLimit":)"<<(entity_limit?"true":"false")
           <<R"(,"nodeLimit":)"<<(node_limit?"true":"false")
           <<R"(,"rowLimit":)"<<(row_limit?"true":"false")
           <<R"(,"textLimit":)"<<(text_limit?"true":"false")
           <<R"(},"truncated":)"<<((lookup_limit||entity_limit||node_limit||row_limit||text_limit)?"true":"false")
           <<"}\n";
    }
};

OrdinaryModuleAnalysis::OrdinaryModuleAnalysis(const syntax::OrdinaryModuleGraph& units):sources(units) {}
OrdinaryModuleAnalysis::~OrdinaryModuleAnalysis() {
    if(queries)queries->graph.names.set_ordinary_queries(nullptr);
}
void OrdinaryModuleAnalysis::observe_queries(SemanticGraph& graph) {
    queries=std::make_unique<Queries>(*this,graph);
    graph.names.set_ordinary_queries(queries.get());
}
void OrdinaryModuleAnalysis::write_queries(std::ostream& out,const syntax::TranslationUnit& tree,
                                           uint32_t edition,bool exceptions) {
    queries->graph.names.set_ordinary_queries(nullptr);
    queries->write(out,tree,edition,exceptions);
}
}
