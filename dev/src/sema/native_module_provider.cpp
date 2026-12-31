// SPDX-License-Identifier: Apache-2.0
#include "sema/native_module_provider.h"

#include "lex/identifier_table.h"
#include "native/link/runtime_library.h"
#include "sema/native_strict_scope.h"
#include "sema/native_strict_summary.h"
#include "sema/semantic_unit.h"
#include "syntax/ast.h"
#include "syntax/module_intent_document.h"

#include <string_view>
#include <unordered_set>
#include <utility>

namespace sema {
namespace {
using namespace syntax;
constexpr size_t kNameLimit=4096;
constexpr size_t kParameterLimit=64;

bool ascii_first(unsigned char c)
{
    return (c>='a' && c<='z') || (c>='A' && c<='Z') || c=='_';
}
bool ascii_digit(unsigned char c) {return c>='0' && c<='9';}
bool identifier(std::string_view name)
{
    if(name.empty() || name.size()>kNameLimit || !ascii_first(name.front()) ||
       name.front()=='_' || name.find("__")!=std::string_view::npos)return false;
    for(unsigned char c:name)if(!ascii_first(c) && !ascii_digit(c))return false;
    return true;
}
bool module_name(std::string_view name)
{
    if(name.empty() || name.size()>kNameLimit)return false;
    bool first=true;
    while(!name.empty()) {
        const auto dot=name.find('.');
        const auto part=name.substr(0,dot);
        if(!identifier(part) || part=="module" || part=="import")return false;
        if(first && part.starts_with("std")) {
            bool reserved=true;
            for(unsigned char c:part.substr(3))if(!ascii_digit(c)){reserved=false;break;}
            if(reserved)return false;
        }
        first=false;
        if(dot==std::string_view::npos)return true;
        name.remove_prefix(dot+1);
        if(name.empty())return false;
    }
    return false;
}
bool static_specifier(const FunctionDecl& f)
{
    for(const auto& spec:f.specifiers)
        if(spec.kind==DeclSpecKind::Keyword && spec.keyword==TokenKind::KW_STATIC)return true;
    return false;
}
bool scalar(const Type* type,bool allow_void,NativeModuleScalar& out)
{
    if(!type || type->kind!=TypeKind::Fundamental || type->cv ||
       type->canonical!=type || type->unqualified!=type || type->dependence==2 ||
       type->target!=target_model::Target::Linux)return false;
    switch(type->fundamental) {
    case FundamentalType::Int:out=NativeModuleScalar::I32;break;
    case FundamentalType::UnsignedInt:out=NativeModuleScalar::U32;break;
    case FundamentalType::Bool:out=NativeModuleScalar::Bool;break;
    case FundamentalType::Void:
        if(!allow_void)return false;
        out=NativeModuleScalar::Void;break;
    default:return false;
    }
    return true;
}

// An actual non-exported C linkage prototype, not an invented binding or
// published interface. Its previous physical definition must be matched
// separately by the same-invocation driver.
const FunctionEntity* support_declaration(const ModuleDeclarationIntent& entry,const SemanticGraph& graph) {
    if(!entry.declaration||entry.form!=WrittenExportForm::None||entry.fragment!=WrittenModuleFragment::Purview||
       entry.declaration->kind!=DeclKind::Linkage)return nullptr;
    const auto& link=static_cast<const LinkageDecl&>(*entry.declaration);
    if(link.language.length!=1||!link.language.text||link.language.text[0]!='C'||link.declarations.size!=1||
       !link.declarations[0])return nullptr;
    const Binding* binding=nullptr;const Declarator* declarator=nullptr;
    const auto* d=link.declarations[0];
    if(d->kind==DeclKind::Simple) {
        const auto& simple=static_cast<const SimpleDecl&>(*d);
        if(simple.decomposition||simple.attributes||simple.declarators.size!=1||simple.declarators[0].initializer)return nullptr;
        binding=simple.declarators[0].declared;declarator=simple.declarators[0].declarator;
    } else if(d->kind==DeclKind::Function) {
        const auto& function=static_cast<const FunctionDecl&>(*d);
        if(function.attributes||function.body.body||function.body.try_block||function.body.ctor_initializer)return nullptr;
        binding=function.declared;declarator=function.declarator;
    } else return nullptr;
    const auto* f=binding&&binding->entity&&binding->entity->kind==EntityKind::Function?
        static_cast<const FunctionEntity*>(binding->entity):nullptr;
    const auto* written=NameOfDeclarator(declarator);
    if(!f||!written||written->global||written->components.size!=1||written->dependent_qualifier||
       written->last().kind!=NameComponentKind::Identifier||written->last().template_keyword||
       written->last().has_arguments||written->last().identifier!=binding->name||
       binding->kind!=BindingKind::Function||binding->hidden||binding->invisible||
       binding->introduced_by_using||binding->dependent||binding->declared_in!=graph.global||
       f->name!=binding->name||f->owner!=graph.global||f->defined||f->body||f->implicit||f->deleted||
       f->is_virtual||f->constructor||f->destructor||graph.symbol_attributes(f)||graph.throw_specification(f)||
       f->builtin!=BuiltinFunction::None)return nullptr;
    std::string name;NativeStrictSummarySet::Signature sig;
    if(!NativeStrictSummarySet::external_name(*f,graph,name)||!identifier(name)||name=="main"||
       native::runtime_provides(name.c_str())||!NativeStrictSummarySet::signature(*f,sig)||sig.result>3)return nullptr;
    for(const auto tag:sig.parameters)if(!tag||tag>3)return nullptr;
    return f;
}

class Check
{
public:
    Check(const SemanticGraph& graph,const NativeStrictScopeResult& strict,const std::unordered_set<const FunctionEntity*>* support)
        : graph_(graph),strict_(strict),support_(support) {}
    NativeModuleProviderResult run(const ModuleIntentDocument& doc,const TranslationUnit& tree,
        uint32_t builtin_begin,uint32_t builtin_end,bool allow_imports)
    {
        const auto& intro=doc.introducer;
        if(intro.kind!="module-interface" || !intro.exported || !intro.complete_introducer ||
           intro.written_name!=intro.name || !module_name(intro.name) || !intro.attributes.empty() ||
           doc.has_global_fragment) {
            reject(intro.location,"unsupported Native primary module provider identity or global fragment");
            return finish();
        }
        if(!doc.imports.empty()&&!allow_imports) {
            reject(doc.imports.front().location,"Native module provider cannot depend on imports in this stage");
            return finish();
        }
        const size_t prefix=doc.imports.size();
        if(prefix>doc.order.size()) {
            reject(intro.location,"Native module provider import prefix identity is incomplete");
            return finish();
        }
        for(size_t i=0;i<prefix;++i) {
            const auto& entry=doc.order[i];const auto& imported=doc.imports[i];
            if(!entry.import||entry.index!=i||imported.kind!="module-import"||imported.exported||
               !imported.complete_introducer||imported.fragment!=WrittenModuleFragment::Purview||!imported.attributes.empty()) {
                reject(imported.location,"Strict module provider chain has invalid actual import prefix identity");
                return finish();
            }
        }
        if(tree.assembly_declarations || tree.has_inline_assembly ||
           doc.declarations.empty() || doc.declarations.size()>kModuleAstEntryBudget ||
           doc.order.size()!=doc.declarations.size()+prefix) {
            reject(intro.location,"Native module provider has unsupported or unbounded declaration material");
            return finish();
        }
        out_.module=intro.name;
        out_.has_private_fragment=doc.has_private_fragment;
        // The provider projection must borrow exactly the real parsed
        // non-prelude declarations in source order. No guessed text,
        // invented declarations, or unowned import graph is admitted.
        size_t at=0;
        for(const auto* declaration:tree.declarations) {
            if(!declaration) {
                reject(intro.location,"Native module provider has missing declaration identity");
                return finish();
            }
            if(builtin_begin!=builtin_end && declaration->location>=builtin_begin &&
               declaration->location<builtin_end)continue;
            if(at>=doc.declarations.size() || doc.order[prefix+at].import || doc.order[prefix+at].index!=at ||
               doc.declarations[at].declaration!=declaration) {
                reject(declaration->location,"Native module provider declaration tree does not match actual origin");
                return finish();
            }
            ++at;
        }
        if(at!=doc.declarations.size()) {
            reject(intro.location,"Native module provider declaration tree is incomplete");
            return finish();
        }
        for(const auto* f:strict_.checked_functions)
            if(!f || !checked_functions_.insert(f).second) {
                reject(intro.location,"Native module provider has an ambiguous checked function identity");
                return finish();
            }
        bool in_private=false;
        for(const auto& entry:doc.declarations) {
            ++out_.declarations_checked;
            const auto* declaration=entry.declaration;
            const bool is_private=entry.fragment==WrittenModuleFragment::Private;
            if(entry.fragment==WrittenModuleFragment::Global ||
               (is_private && !doc.has_private_fragment) || (in_private && !is_private)) {
                reject(declaration->location,"Native module provider declaration fragment identity mismatch");
                return finish();
            }
            in_private=in_private || is_private;
            if(!check_declaration(entry,is_private))return finish();
        }
        if(support_&&support_checked_.size()!=support_->size()) {
            reject(intro.location,"Native module provider support declaration identity is incomplete");return finish();
        }
        if(!strict_.findings.empty()) {
            const auto& finding=strict_.findings.front();
            reject(finding.location,finding.message);
            return finish();
        }
        if(functions_.size()!=checked_functions_.size()) {
            reject(intro.location,"Native module provider does not cover all checked source functions");
            return finish();
        }
        if(out_.exports.empty())
            reject(intro.location,"Native module provider has no supported exported definition");
        return finish();
    }
private:
    const SemanticGraph& graph_;
    const NativeStrictScopeResult& strict_;
    const std::unordered_set<const FunctionEntity*>* support_;
    std::unordered_set<const FunctionEntity*> support_checked_;
    NativeModuleProviderResult out_;
    std::unordered_set<const FunctionEntity*> checked_functions_;
    std::unordered_set<const FunctionEntity*> functions_;
    std::unordered_set<std::string> names_;

    bool reject(uint32_t location,std::string message)
    {
        out_.findings.push_back({location,std::move(message)});
        return false;
    }
    NativeModuleProviderResult finish()
    {
        // Failure never exposes a subset of accepted records for a caller
        // to write as a usable interface. Counters remain observations.
        if(!out_.findings.empty()) {
            out_.module.clear();out_.exports.clear();out_.private_functions.clear();
        }
        return std::move(out_);
    }
    bool check_declaration(const ModuleDeclarationIntent& entry,bool is_private)
    {
        const auto* declaration=entry.declaration;
        const bool exported=entry.form!=WrittenExportForm::None;
        if(support_&&!is_private&&!exported)if(const auto* f=support_declaration(entry,graph_)) {
            if(!support_->count(f)||!support_checked_.insert(f).second)
                return reject(declaration->location,"Native module provider support declaration lacks exact same-package source identity");
            ++out_.support_declarations;return true;
        }
        if(exported && is_private)
            return reject(entry.export_location,"Native module provider cannot export from its private fragment");
        if(exported && entry.form!=WrittenExportForm::Direct && entry.form!=WrittenExportForm::Block)
            return reject(entry.export_location,"unsupported Native module export form");
        const FunctionDecl* function=nullptr;
        bool explicit_c=false;
        if(exported && declaration->kind==DeclKind::Linkage) {
            const auto& link=static_cast<const LinkageDecl&>(*declaration);
            if(link.language.length==1 && link.language.text && link.language.text[0]=='C' &&
               link.declarations.size==1 && link.declarations[0] &&
               link.declarations[0]->kind==DeclKind::Function) {
                function=static_cast<const FunctionDecl*>(link.declarations[0]);
                explicit_c=true;
            }
        } else if(declaration->kind==DeclKind::Function) {
            function=static_cast<const FunctionDecl*>(declaration);
        }
        if(!function)
            return reject(declaration->location,exported
                ? "Native module export requires an explicit C-linkage scalar function definition"
                : "Native nonexported module declaration requires an explicit static scalar function definition");
        const auto* binding=function->declared;
        const auto* entity=binding && binding->entity && binding->entity->kind==EntityKind::Function
            ? static_cast<const FunctionEntity*>(binding->entity):nullptr;
        const auto* written=NameOfDeclarator(function->declarator);
        const auto loc=written && !written->components.empty()?written->last().location:function->location;
        if(!entity || !binding || binding->kind!=BindingKind::Function ||
           !written || written->global || written->components.size!=1 ||
           written->dependent_qualifier || written->last().kind!=NameComponentKind::Identifier ||
           written->last().template_keyword || written->last().has_arguments ||
           !written->last().identifier || binding->name!=written->last().identifier ||
           entity->name!=binding->name || graph_.global!=entity->owner ||
           binding->declared_in!=entity->owner || binding->introduced_by_using || binding->dependent ||
           binding->hidden || binding->invisible ||
           !entity->defined || entity->member || entity->templated || entity->instantiated ||
           entity->primary || entity->implicit || entity->deleted || entity->unanalyzed_body ||
           entity->constructor || entity->destructor || entity->is_virtual ||
           entity->is_inline || entity->is_constexpr || entity->is_consteval ||
           entity->naked || entity->noreturn || entity->noexcept_pending ||
           !entity->scope || entity->scope->entity!=entity || !entity->body ||
           !function->body.body || entity->body->body!=function->body.body ||
           function->body.try_block || function->body.ctor_initializer || function->body.reserved_call ||
           !binding->type || !entity->type || !entity->type->canonical ||
           binding->type->canonical!=entity->type->canonical)
            return reject(loc,"Native module provider requires an actual concrete noninline typed function body");
        if(exported) {
            if(entity->internal_linkage || static_specifier(*function))
                return reject(loc,"Native module export cannot have internal linkage");
            if(!explicit_c || !entity->c_linkage)
                return reject(loc,"Native module export requires explicit C linkage in this stage");
        } else if(!entity->internal_linkage || !static_specifier(*function) || entity->c_linkage) {
            return reject(loc,"Native nonexported module function requires explicit internal static linkage");
        }
        const auto* attrs=graph_.symbol_attributes(entity);
        if(graph_.asm_label(entity) || graph_.object_alias_index.find(entity)!=PointerMap::kMissing ||
           graph_.throw_specification(entity) ||
           (attrs && (attrs->weak || attrs->section || attrs->used ||
                       (attrs->has_visibility && attrs->visibility!=ir_model::SV_DEFAULT))))
            return reject(loc,"Native module provider function has unsupported ABI or visibility attributes");
        const std::string name(entity->name->spelling,entity->name->length);
        if(!identifier(name) || name=="main" || (exported && native::runtime_provides(name.c_str())))
            return reject(loc,"Native module provider function name is reserved or outside the supported identifier domain");
        if(!functions_.insert(entity).second || !names_.insert(name).second)
            return reject(loc,"duplicate Native module provider function name or entity");
        // Exact actual canonical scalar signature. No opaque alias/type
        // text, hidden object argument, variadic/default parameter, or
        // type representation outside the current ABI proof.
        const auto* signature=entity->type->canonical;
        NativeModuleExport record;
        record.name=name;record.symbol=name;record.entity=entity;record.location=loc;
        record.is_noexcept=entity->nothrow;
        if(signature->kind!=TypeKind::Function || signature->canonical!=signature ||
           signature->target!=target_model::Target::Linux || signature->function_cv ||
           signature->ref!=RefQualifier::None || signature->variadic || signature->bound ||
           signature->dependence==2 || signature->param_count>kParameterLimit ||
           (signature->param_count && !signature->params) ||
           !scalar(signature->element,true,record.result))
            return reject(loc,"Native module provider result or signature exceeds fixed scalar ABI coverage");
        ++out_.signature_checks;
        for(uint32_t i=0;i<signature->param_count;++i) {
            NativeModuleScalar type;
            if((entity->default_arguments && entity->default_arguments[i]) ||
               !scalar(signature->params[i],false,type))
                return reject(loc,"Native module provider parameter exceeds fixed scalar ABI coverage");
            record.parameters.push_back(type);
            ++out_.signature_checks;
        }
        if(!checked_functions_.contains(entity))
            return reject(loc,"Native module provider function lacks prior actual Strict body identity");
        if(exported)out_.exports.push_back(std::move(record));
        else {
            out_.private_functions.push_back(entity);
            if(is_private)++out_.private_fragment_definitions;
        }
        return true;
    }
};
} // namespace

NativeModuleProviderResult CheckNativeModuleProvider(const syntax::ModuleIntentDocument& doc,
    const syntax::TranslationUnit& tree,const SemanticGraph& graph,
    const NativeStrictScopeResult& strict,uint32_t builtin_begin,uint32_t builtin_end,bool allow_imports,
    const std::unordered_set<const FunctionEntity*>* support_bindings)
{
    return Check(graph,strict,support_bindings).run(doc,tree,builtin_begin,builtin_end,allow_imports);
}
const FunctionEntity* NativeModuleSupportDeclaration(const syntax::ModuleDeclarationIntent& entry,const SemanticGraph& graph)
{
    return support_declaration(entry,graph);
}
} // namespace sema

#include "sema/ordinary_module_interface.inc"
