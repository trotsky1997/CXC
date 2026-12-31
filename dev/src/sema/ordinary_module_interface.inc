// SPDX-License-Identifier: Apache-2.0
#include "sema/ordinary_module_interface.h"
#include "sema/semantic_dump.h"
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
}
