// SPDX-License-Identifier: Apache-2.0
#include "sema/native_module_import.h"
#include "driver/native_module_bmi.h"
#include "lex/identifier_table.h"
#include "native/link/runtime_library.h"
#include "sema/semantic_unit.h"
#include "sema/expression_facts.h"
#include "syntax/ast.h"

#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace sema {
namespace {
constexpr size_t kBindingLimit=driver::kNativeModuleBmiRecordLimit;
constexpr size_t kCallLimit=65536;
bool scalar(const Type* t,uint8_t tag)
{
    if(!t || t->kind!=TypeKind::Fundamental || t->cv || t->canonical!=t ||
       t->unqualified!=t || t->dependence==2 || t->target!=target_model::Target::Linux)return false;
    switch(tag) {
    case 0:return t->fundamental==FundamentalType::Void;
    case 1:return t->fundamental==FundamentalType::Int;
    case 2:return t->fundamental==FundamentalType::UnsignedInt;
    case 3:return t->fundamental==FundamentalType::Bool;
    default:return false;
    }
}
bool same(const Type* a,const Type* b)
{
    return a && b && a->canonical && b->canonical &&
        a->canonical->unqualified==b->canonical->unqualified;
}
bool valid_arg(const syntax::Expr* arg,const Type* parameter)
{
    if(!arg || !arg->facts)return false;
    const auto* c=arg->facts->conversion;
    // Ordinary Native semantics may select scalar conversion sequences.
    // Their typed ABI destination is checked, not advertised as Strict
    // numerical-safety or a proof of the imported function's body.
    if(!c)return same(arg->facts->type,parameter);
    return c->form==ConversionForm::Standard && !c->constructor &&
        !c->argument && !c->after && !c->ambiguous &&
        same(c->target,parameter) && same(c->result,parameter);
}
const syntax::Expr* bare(const syntax::Expr* e)
{
    while(e && e->kind==syntax::ExprKind::Paren)
        e=static_cast<const syntax::ParenExpr*>(e)->inner;
    return e;
}
} // namespace

NativeModuleImportResult CheckNativeModuleImport(
    const std::vector<NativeModuleImportBinding>& bindings,
    const std::vector<NativeModuleImportCall>& calls,
    const SemanticGraph& graph,uint32_t edition)
{
    NativeModuleImportResult result;
    const auto reject=[&](uint32_t location,const char* message) {
        result.findings.push_back({location,message});
        result.imported_symbols.clear(); // never return a partially admitted plan
        return std::move(result);
    };
    if(!graph.global || edition<20 || bindings.empty() ||
       bindings.size()>kBindingLimit || calls.size()>kCallLimit)
        return reject(UINT32_MAX,"Native module import typed binding or call budget exceeded or unavailable");
    std::unordered_map<const FunctionEntity*,const NativeModuleImportBinding*> entities;
    entities.reserve(bindings.size());
    std::unordered_set<std::string_view> names;
    names.reserve(bindings.size());
    for(const auto& item:bindings) {
        const auto* r=item.record;
        const auto* b=item.binding;
        const auto* f=b && b->entity && b->entity->kind==EntityKind::Function
            ? static_cast<const FunctionEntity*>(b->entity):nullptr;
        if(!r || !b || !f || !b->name || !b->name->spelling ||
           b->kind!=BindingKind::Function || b->hidden || b->invisible || b->dependent ||
           b->introduced_by_using || b->declared_in!=graph.global || f->owner!=graph.global ||
           f->name!=b->name || b->name->keyword || r->name.empty() || r->name!=r->symbol ||
           std::string_view(b->name->spelling,b->name->length)!=r->name ||
           r->name=="main" || native::runtime_provides(r->name.c_str()) ||
           !f->c_linkage || f->internal_linkage || f->defined || f->body || f->member ||
           f->templated || f->instantiated || f->primary || f->implicit || f->deleted ||
           f->is_inline || f->is_constexpr || f->is_consteval || f->constructor || f->destructor ||
           f->is_virtual || f->naked || f->noreturn || f->noexcept_pending ||
           f->default_arguments || f->builtin!=BuiltinFunction::None ||
           f->nothrow!=r->is_noexcept || !f->type || !b->type ||
           b->type->canonical!=f->type->canonical)
            return reject(item.location,"Native module import lacks exact external typed declaration identity");
        if(graph.asm_label(f) || graph.symbol_attributes(f) || graph.throw_specification(f) ||
           graph.object_alias_index.find(f)!=PointerMap::kMissing)
            return reject(item.location,"Native module import declaration has unsupported ABI attributes");
        if(!names.insert(r->name).second || !entities.emplace(f,&item).second)
            return reject(item.location,"duplicate Native module import name or semantic entity");
        const auto* type=f->type->canonical;
        if(!type || type->kind!=TypeKind::Function || type->canonical!=type ||
           type->target!=target_model::Target::Linux || type->function_cv || type->cv ||
           type->ref!=RefQualifier::None || type->variadic || type->bound ||
           type->dependence==2 || type->is_nothrow_function()!=r->is_noexcept ||
           type->param_count!=r->parameters.size() || r->parameters.size()>64 ||
           (type->param_count && !type->params) || !scalar(type->element,r->result))
            return reject(item.location,"Native module import typed result signature does not match BMI");
        ++result.typed_signature_checks;
        for(uint32_t i=0;i<type->param_count;++i) {
            if(!r->parameters[i] || !scalar(type->params[i],r->parameters[i]))
                return reject(item.location,"Native module import typed parameter signature does not match BMI");
            ++result.typed_signature_checks;
        }
        // NameLookup replaces the visible Binding on redeclaration, and
        // keeps a list of distinct overloads. Require the original inserted
        // imported binding and the one exact C ABI declaration, not source
        // redefinitions/redeclarations or unrelated global overloads.
        const auto* entry=graph.names.find(graph.global,b->name);
        if(!entry || entry->value!=b || entry->type || entry->tag ||
           !entry->functions || entry->functions->binding!=b || entry->functions->next)
            return reject(item.location,"Native module import global declaration collides with source or has an ambiguous binding");
        ++result.visible_binding_checks;
        ++result.typed_bindings;
    }
    std::unordered_set<const FunctionEntity*> used;
    for(const auto& call:calls) {
        const auto* e=call.expression;
        const auto* facts=call.facts;
        const auto* f=facts && facts->entity && facts->entity->kind==EntityKind::Function
            ? static_cast<const FunctionEntity*>(facts->entity):nullptr;
        const auto location=e?e->location:UINT32_MAX;
        const auto* callee=e?bare(e->callee):nullptr;
        if(!e || !facts || e->facts!=facts || !f || !entities.contains(f) ||
           !(facts->flags&kDirectCall) || (facts->flags&kVirtualCall) ||
           facts->category!=ValueCategory::PRValue ||
           !callee || callee->kind!=syntax::ExprKind::Id || !callee->facts ||
           callee->facts->entity!=f || !same(callee->facts->type,f->type) ||
           !same(facts->type,f->type->canonical->element) ||
           e->arguments.size!=f->type->canonical->param_count)
            return reject(location,"Native module import call lacks exact selected direct typed signature");
        for(uint32_t i=0;i<e->arguments.size;++i)
            if(!valid_arg(e->arguments[i],f->type->canonical->params[i]))
                return reject(e->arguments[i]?e->arguments[i]->location:location,
                              "Native module import call argument lacks exact typed ABI destination");
        if(used.insert(f).second)
            result.imported_symbols.push_back(entities.at(f)->record->symbol);
        ++result.imported_calls;
    }
    return result;
}
} // namespace sema
