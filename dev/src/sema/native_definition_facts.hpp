// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "lex/identifier_table.h"
#include "sema/editor_json_bytes.h"
#include "sema/expression_facts.h"
#include "sema/function_records.h"
#include "sema/semantic_unit.h"
#include "support/content_sha256.h"
#include "syntax/syntax_unit.h"

#include <cstdint>
#include <map>
#include <ostream>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace sema::native_definition_detail {

// This observation is a closed subset of the *checked* TU. Never interpret
// a partial graph as evidence that a definition or a lookup did not change.
// Pointers and local typed-facts ordinals are joins within this invocation
// only. No address, source position, or traversal ordinal enters a digest.
class Definitions {
    struct Definition {
        const FunctionEntity* function;
        uint32_t entity;
        std::string name,identity,interface_hash,body_hash;
    };
    struct Call {
        std::string identity,caller,callee,family,lookup;
        std::vector<std::string> arguments;
        std::set<std::string> candidates;
    };
    using Entities=std::unordered_map<const Entity*,uint32_t>;
    static constexpr uint32_t max_nodes=16384,max_depth=64,max_functions=256,max_calls=512;
    const syntax::SyntaxUnit& unit_;
    const Scope* global_;
    const Entities& entities_;
    std::map<std::string,Definition> definitions_;
    std::unordered_map<const Entity*,const Definition*> by_entity_;
    std::map<std::string,std::vector<std::string>> families_;
    std::vector<Call> calls_;
    uint32_t nodes_=0;
    const char* reason_=nullptr;

    bool unknown(const char* reason) {
        if(!reason_)reason_=reason;
        return false;
    }
    static std::string sha256(const std::string& bytes) {
        uint8_t digest[32];
        cxc::content_identity::sha256_bytes(reinterpret_cast<const uint8_t*>(bytes.data()),bytes.size(),digest);
        constexpr char hex[]="0123456789abcdef";
        std::string result;
        result.reserve(64);
        for(auto byte:digest){result.push_back(hex[byte>>4]);result.push_back(hex[byte&15]);}
        return result;
    }
    static void field(std::string& bytes,const std::string& text) {
        bytes+=std::to_string(text.size());
        bytes+=':';
        bytes+=text;
    }
    static void number(std::string& bytes,uint64_t n) {field(bytes,std::to_string(n));}
    static bool identifier(const Identifier* id) {return id&&id->length&&id->length<=128;}
    static std::string spelling(const Identifier* id) {return std::string(id->spelling,id->length);}
    static const char* scalar(const Type* type) {
        if(!type||!(type=type->canonical)||type->kind!=TypeKind::Fundamental||type->cv||
           type->fundamental==FundamentalType::Void||type->fundamental==FundamentalType::NullptrT||
           IsFloatingFundamental(type->fundamental))return nullptr;
        return FundamentalTypeName(type->fundamental);
    }
    bool signature(const Binding* binding) {
        if(!binding||!binding->entity||binding->entity->kind!=EntityKind::Function)
            return unknown("non-function-declaration");
        const auto* fn=static_cast<const FunctionEntity*>(binding->entity);
        if(by_entity_.count(fn))return true; // same forward declaration and definition
        if(definitions_.size()>=max_functions)return unknown("observation-budget");
        if(fn->templated||fn->templ||fn->instantiated||fn->constraint_predicate)
            return unknown("template-or-constraint");
        if(fn->is_constexpr||fn->is_consteval||fn->placeholder_result)return unknown("reachable-body");
        if(!fn->defined||!fn->body||!fn->scope)return unknown("missing-definition");
        if(fn->member||fn->is_operator||fn->internal_linkage||fn->c_linkage||!identifier(fn->name)||
           fn->builtin!=BuiltinFunction::None||fn->is_inline||fn->contracts||fn->unavailable||
           fn->noexcept_pending||fn->nodiscard_result||fn->noreturn||fn->unanalyzed_body)
            return unknown("unsupported-function");
        const auto local=entities_.find(fn);
        if(local==entities_.end())return unknown("missing-entity");
        const auto* type=fn->type?fn->type->canonical:nullptr;
        if(!type||type->kind!=TypeKind::Function||type->variadic||type->param_count>32||
           !scalar(type->element))return unknown("unsupported-signature");
        const auto family=spelling(fn->name);
        Definition row{fn,local->second,"::"+family,{},{},{}};
        for(const Scope* owner=fn->owner;owner!=global_;owner=owner->parent) {
            if(!owner||owner->kind!=ScopeKind::Namespace||!owner->entity||
               owner->entity->kind!=EntityKind::Namespace||!identifier(owner->entity->name)||
               row.name.size()>384)return unknown("unsupported-scope");
            row.name="::"+spelling(owner->entity->name)+row.name;
        }
        row.identity=row.name+'(';
        for(uint32_t i=0;i<type->param_count;++i) {
            if(fn->default_arguments&&fn->default_arguments[i])return unknown("default-argument");
            const char* param=scalar(type->params[i]);
            if(!param)return unknown("unsupported-signature");
            if(i)row.identity+=',';
            row.identity+=param;
        }
        row.identity+=')';
        std::string contract="interface-v1";
        field(contract,row.identity);
        field(contract,scalar(type->element));
        number(contract,fn->nothrow);
        row.interface_hash=sha256(contract);
        const auto identity=row.identity;
        const auto inserted=definitions_.emplace(identity,std::move(row));
        if(!inserted.second)return unknown("identity-collision");
        by_entity_.emplace(fn,&inserted.first->second);
        return true;
    }
    bool declarations(syntax::Slice<syntax::Decl*> decls,uint32_t depth) {
        using namespace syntax;
        for(const Decl* decl:decls) {
            if(!decl||++nodes_>max_nodes||depth>max_depth)return unknown("observation-budget");
            if(decl->location>=unit_.builtin_begin()&&decl->location<unit_.builtin_end())continue;
            switch(decl->kind) {
            case DeclKind::Empty:break;
            case DeclKind::Namespace:{
                const auto& ns=static_cast<const NamespaceDecl&>(*decl);
                if(!ns.name||ns.is_inline||ns.attributes)return unknown("unsupported-scope");
                if(!declarations(ns.declarations,depth+1))return false;
                break;
            }
            case DeclKind::Function:{
                const auto& fn=static_cast<const FunctionDecl&>(*decl);
                if(fn.attributes)return unknown("declaration-attributes");
                if(!signature(fn.declared))return false;
                break;
            }
            case DeclKind::Simple:{
                const auto& simple=static_cast<const SimpleDecl&>(*decl);
                if(simple.attributes||simple.declarators.empty())return unknown("unsupported-declaration");
                for(const auto& d:simple.declarators)if(!signature(d.declared))return false;
                break;
            }
            case DeclKind::Template:case DeclKind::ConstrainedTemplate:case DeclKind::Concept:
                return unknown("template-or-constraint");
            default:return unknown("unsupported-declaration");
            }
        }
        return true;
    }

    bool call(const Definition& owner,const syntax::CallExpr& expr,const std::string& path,
              std::string& bytes,uint32_t depth) {
        if(!(expr.facts->flags&kDirectCall))return unknown("indirect-call");
        if(!expr.callee||expr.callee->kind!=syntax::ExprKind::Id||
           !expr.callee->facts||expr.callee->facts->entity!=expr.facts->entity)
            return unknown("unsupported-callee-form");
        const auto target=by_entity_.find(expr.facts->entity);
        if(target==by_entity_.end())return unknown("untracked-callee");
        const auto& selected=*target->second;
        if(expr.arguments.size!=selected.function->type->canonical->param_count)
            return unknown("argument-count");
        if(calls_.size()>=max_calls)return unknown("observation-budget");
        Call row;
        row.caller=owner.identity;
        row.identity=row.caller+'#'+path;
        row.callee=selected.identity;
        row.family=spelling(selected.function->name);
        const auto* name=static_cast<const syntax::IdExpr&>(*expr.callee).name;
        if(!name||name->components.empty())return unknown("untracked-lookup");
        for(const auto& component:name->components) {
            if(component.kind!=syntax::NameComponentKind::Identifier||component.has_arguments||
               !identifier(component.identifier)||row.lookup.size()>384)return unknown("untracked-lookup");
            if(!row.lookup.empty()||name->global)row.lookup+="::";
            row.lookup+=spelling(component.identifier);
        }
        // For calls with only scalar operands there are no ADL namespaces.
        // The typed Id retains ordinary lookup even after overload selection.
        // Also publish the larger, whole-TU family to notice new candidates.
        for(auto* item=expr.callee->facts->functions;item;item=item->next) {
            if(++nodes_>max_nodes)return unknown("observation-budget");
            const auto found=by_entity_.find(item->binding?item->binding->entity:nullptr);
            if(found==by_entity_.end())return unknown("untracked-overload");
            row.candidates.insert(found->second->identity);
        }
        if(!row.candidates.count(row.callee))return unknown("untracked-lookup");
        field(bytes,row.lookup);
        field(bytes,row.callee);
        number(bytes,expr.arguments.size);
        for(uint32_t i=0;i<expr.arguments.size;++i) {
            const auto* arg=expr.arguments[i];
            const char* type=arg&&arg->facts?scalar(arg->facts->type):nullptr;
            if(!type)return unknown("unsupported-argument");
            row.arguments.emplace_back(type);
            if(!expression(owner,arg,path+".arg"+std::to_string(i),bytes,depth+1))return false;
        }
        calls_.push_back(std::move(row));
        return true;
    }

    bool expression(const Definition& owner,const syntax::Expr* expr,const std::string& path,
                    std::string& bytes,uint32_t depth) {
        using namespace syntax;
        if(++nodes_>max_nodes||depth>max_depth)return unknown("observation-budget");
        if(!expr||!expr->facts||!scalar(expr->facts->type))return unknown("unsupported-expression-type");
        const auto& fact=*expr->facts;
        if(expr->kind==ExprKind::Paren)
            return expression(owner,static_cast<const ParenExpr&>(*expr).inner,path,bytes,depth+1);
        number(bytes,static_cast<unsigned>(expr->kind));
        field(bytes,scalar(fact.type));
        number(bytes,static_cast<unsigned>(fact.category));
        number(bytes,fact.conversion!=nullptr);
        if(const auto* c=fact.conversion) {
            if(c->form!=ConversionForm::Standard||!scalar(c->target)||!scalar(c->result))
                return unknown("unsupported-conversion");
            number(bytes,static_cast<unsigned>(c->first));
            number(bytes,static_cast<unsigned>(c->second));
            field(bytes,scalar(c->target));
            field(bytes,scalar(c->result));
        }
        switch(expr->kind) {
        case ExprKind::Literal:{
            const auto& literal=static_cast<const LiteralExpr&>(*expr);
            if(literal.bit_int||literal.imaginary||literal.floating||literal.has_string_value||
               fact.type->canonical->fundamental==FundamentalType::Int128||
               fact.type->canonical->fundamental==FundamentalType::UnsignedInt128)
                return unknown("unsupported-literal");
            number(bytes,fact.value);
            return true;
        }
        case ExprKind::KeywordLiteral:
            number(bytes,static_cast<unsigned>(static_cast<const KeywordLiteralExpr&>(*expr).keyword));
            return true;
        case ExprKind::Id:{
            uint32_t index=0;
            for(auto* b=owner.function->scope->bindings;b;b=b->next)if(b->kind==BindingKind::Parameter) {
                if(b->entity&&b->entity==fact.entity){number(bytes,index);return true;}
                ++index;
            }
            return unknown("non-parameter-read");
        }
        case ExprKind::Unary:{
            const auto& u=static_cast<const UnaryExpr&>(*expr);
            number(bytes,static_cast<unsigned>(u.op));
            return expression(owner,u.operand,path+".operand",bytes,depth+1);
        }
        case ExprKind::Binary:{
            const auto& b=static_cast<const BinaryExpr&>(*expr);
            number(bytes,static_cast<unsigned>(b.op));
            return expression(owner,b.left,path+".lhs",bytes,depth+1)&&
                   expression(owner,b.right,path+".rhs",bytes,depth+1);
        }
        case ExprKind::Conditional:{
            const auto& c=static_cast<const ConditionalExpr&>(*expr);
            return expression(owner,c.condition,path+".condition",bytes,depth+1)&&
                   expression(owner,c.then_expr,path+".then",bytes,depth+1)&&
                   expression(owner,c.else_expr,path+".else",bytes,depth+1);
        }
        case ExprKind::Call:return call(owner,static_cast<const CallExpr&>(*expr),path,bytes,depth);
        default:return unknown("unsupported-expression");
        }
    }
    bool collect(uint64_t direct_calls) {
        if(!global_)return unknown("missing-semantic-graph");
        if(!declarations(unit_.tree().declarations,0))return false;
        if(definitions_.empty())return unknown("no-definitions");
        for(auto& entry:definitions_) {
            auto& row=entry.second;
            families_[spelling(row.function->name)].push_back(row.identity);
            const auto* body=row.function->body;
            if(!body->body||body->try_block||body->ctor_initializer||body->body->items.size!=1)
                return unknown("unsupported-body");
            const auto* stmt=body->body->items[0];
            if(!stmt||stmt->kind!=syntax::StmtKind::Return)return unknown("unsupported-body");
            std::string bytes="implementation-v1";
            if(!expression(row,static_cast<const syntax::ValueStmt*>(stmt)->value,"return",bytes,0))return false;
            row.body_hash=sha256(bytes);
        }
        return direct_calls==calls_.size()||unknown("unobserved-call");
    }
    template<class Strings>
    static void strings(std::ostream& out,const Strings& rows) {
        out<<'[';
        bool first=true;
        for(const auto& text:rows) {
            if(!first)out<<',';
            editor_dump_detail::WriteString(out,text);
            first=false;
        }
        out<<']';
    }
public:
    Definitions(const syntax::SyntaxUnit& unit,const SemanticGraph* graph,const Entities& entities)
        :unit_(unit),global_(graph?graph->global:nullptr),entities_(entities){}
    void write(std::ostream& out,bool imported,uint64_t direct_calls) {
        using editor_dump_detail::WriteString;
        out<<",\"definitionFacts\":{\"schema\":\"cxc.native-definition-facts.v1\","
               "\"scope\":\"ordinary-scalar-functions-v1\",\"complete\":";
        if(imported||!collect(direct_calls)) {
            out<<"false,\"fallbackReasons\":[";
            WriteString(out,imported?"module-import":reason_);
            out<<"],\"definitions\":[],\"overloadSets\":[],\"calls\":[]}";
            return;
        }
        out<<"true,\"fallbackReasons\":[],\"definitions\":[";
        bool first=true;
        for(const auto& entry:definitions_) {
            const auto& row=entry.second;
            if(!first)out<<',';
            first=false;
            out<<"{\"entityId\":"<<row.entity<<",\"identity\":";
            WriteString(out,row.identity);
            out<<",\"name\":";WriteString(out,row.name);
            out<<",\"interfaceSha256\":";WriteString(out,row.interface_hash);
            out<<",\"implementationSha256\":";WriteString(out,row.body_hash);
            out<<'}';
        }
        out<<"],\"overloadSets\":[";
        first=true;
        for(const auto& entry:families_) {
            std::string bytes="overloads-v1";
            for(const auto& member:entry.second)field(bytes,definitions_.at(member).interface_hash);
            if(!first)out<<',';
            first=false;
            out<<"{\"name\":";WriteString(out,entry.first);
            out<<",\"members\":";strings(out,entry.second);
            out<<",\"sha256\":";WriteString(out,sha256(bytes));
            out<<'}';
        }
        out<<"],\"calls\":[";
        first=true;
        for(const auto& row:calls_) {
            if(!first)out<<',';
            first=false;
            out<<"{\"identity\":";WriteString(out,row.identity);
            out<<",\"caller\":";WriteString(out,row.caller);
            out<<",\"callee\":";WriteString(out,row.callee);
            out<<",\"overloadSet\":";WriteString(out,row.family);
            out<<",\"lookup\":";WriteString(out,row.lookup);
            out<<",\"candidates\":";strings(out,row.candidates);
            out<<",\"argumentCount\":"<<row.arguments.size()<<",\"argumentTypes\":";
            strings(out,row.arguments);
            out<<'}';
        }
        out<<"]}";
    }
};
} // namespace sema::native_definition_detail
