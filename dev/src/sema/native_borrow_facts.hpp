// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lex/identifier_table.h"
#include "sema/string_literals.h"
#include "sema/conversions.h"
#include "sema/editor_json_bytes.h"
#include "sema/editor_location.h"
#include "sema/expression_facts.h"
#include "sema/function_records.h"
#include "sema/integral_arithmetic.h"
#include "sema/semantic_unit.h"
#include "sema/template_records.h"
#include "syntax/syntax_unit.h"

#include <cstdint>
#include <ostream>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace sema::native_borrow_detail {

// Opt-in observations for local SDK views, independent of Strict admission.
// Resolve storage by the checked entity, never by the spelling of a variable.
// The lexical block, rather than a comparison of presumed line numbers,
// establishes when an automatic array ceases to exist.
class BorrowFacts {
    using Entities=std::unordered_map<const Entity*,uint32_t>;
    struct Region {
        const syntax::CompoundStmt* block;
        uint32_t declaration;
        bool ended;
    };
    struct View {
        const ClassEntity* type;
        const char* kind;
        size_t active; // one-based loan index, zero before first binding
    };
    struct Reader {uint32_t callee,call,access;};
    struct Change {const char* operation;uint32_t at;uint64_t destination;};
    struct CheckedIndex {
        uint32_t parameter=0,condition=0,index=0,limit=0;
        uint64_t upper=0; // exclusive
        const char* lower=nullptr;
    };
    struct Loan {
        uint32_t function,view,owner;
        const char* kind;
        const Entity* storage;
        uint64_t bound,extent;
        uint32_t origin,borrow,end;
        uint32_t reads=0,last=kNoLocation,violation=kNoLocation;
        const char* issue=nullptr;
        uint64_t holder=0;
        uint32_t field=0;
        const char* container=nullptr;
        const Type* element=nullptr;
        const char* invalidation=nullptr;
        std::vector<Change> changes={};
        std::vector<Reader> readers={};
        uint32_t temporary=0,materialization=kNoLocation;
        CheckedIndex check={};
    };
    struct Unknown {uint32_t function,location;const char* reason;};
    const syntax::SyntaxUnit& unit_;
    const Scope* global_;
    const Entities& ids_;
    const FunctionEntity* current_=nullptr;
    std::unordered_map<const Entity*,Region> regions_;
    std::vector<const Entity*> live_;
    std::unordered_map<const Entity*,View> views_;
    std::vector<Loan> loans_;
    std::vector<Unknown> unknown_;
    size_t nodes_=0;
    bool truncated_=false;

    uint32_t id(const Entity* e) const {
        const auto found=ids_.find(e);
        return found==ids_.end()?0:found->second;
    }
    static bool named(const Entity* entity,std::string_view name) {
        return entity&&entity->name&&std::string_view(entity->name->spelling,entity->name->length)==name;
    }
    const char* kind(const ClassEntity* cls) const {
        if(!cls||!cls->templ||cls->templ->role!=TemplateRole::Specialization||
           cls->templ->dependent||cls->templ->explicit_specialization||cls->templ->argument_count!=2)
            return nullptr;
        const auto* primary=cls->templ->pattern;
        if(!primary||!primary->owner||primary->owner->kind!=ScopeKind::Namespace||
           primary->owner->parent!=global_||!named(primary->owner->entity,"std"))return nullptr;
        if(named(primary,"basic_string_view"))return "basic_string_view";
        if(named(primary,"span"))return "span";
        return nullptr;
    }
    static const FunctionEntity* function(const Entity* entity) {
        return entity&&entity->kind==EntityKind::Function?static_cast<const FunctionEntity*>(entity):nullptr;
    }
    static const Entity* variable(const syntax::Expr* expr) {
        if(!expr||expr->kind!=syntax::ExprKind::Id||!expr->facts)return nullptr;
        const auto* entity=expr->facts->entity;
        return entity&&entity->kind==EntityKind::Variable?entity:nullptr;
    }
    static bool automatic(const VariableEntity& v) {
        return !v.is_static&&!v.is_thread_local&&!v.is_extern&&!v.member&&!v.structured_binding&&
               !v.init_capture&&v.owner&&(v.owner->kind==ScopeKind::Block||v.owner->kind==ScopeKind::Function);
    }
    static bool integer(const syntax::Expr* expr,uint64_t& n) {
        if(!expr||expr->kind!=syntax::ExprKind::Literal||!expr->facts||!expr->facts->type)return false;
        const auto* type=expr->facts->type->canonical;
        if(!type||type->kind!=TypeKind::Fundamental||IsFloatingFundamental(type->fundamental)||
           type->fundamental==FundamentalType::Int128||type->fundamental==FundamentalType::UnsignedInt128)
            return false;
        n=expr->facts->value;
        return true;
    }
    bool unknown(const char* reason,uint32_t at) {
        unknown_.push_back({id(current_),at,reason});
        return false;
    }
    // Check that the selected constructor directly transfers both of its
    // parameters into this specialization's pointer and count fields.
    static bool stores_range(const FunctionEntity* ctor,const ClassEntity* cls) {
        if(!ctor||!ctor->constructor||ctor->owner!=cls->scope||!ctor->scope||
           ctor->init_count!=2||!ctor->inits||!cls->members||!cls->members->next||
           cls->members->next->next||cls->bases)return false;
        const auto* param=ctor->scope->bindings;
        const auto* member=cls->members;
        for(unsigned i=0;i<2;++i) {
            const auto& init=ctor->inits[i];
            if(!param||param->kind!=BindingKind::Parameter||!param->entity||
               init.member!=member||!init.mem_initializer||init.mem_initializer->arguments.size!=1||
               !named(member->variable,i?"count_":"pointer_")||!member->variable->type||
               !param->type||param->type->canonical!=member->variable->type->canonical||
               param->type->canonical->kind!=(i?TypeKind::Fundamental:TypeKind::Pointer))return false;
            const auto* from=init.mem_initializer->arguments[0];
            if(!from||from->kind!=syntax::ExprKind::Id||!from->facts||from->facts->entity!=param->entity)
                return false;
            member=member->next;
            param=param->next;
        }
        return true;
    }
#include "sema/native_borrow_owners.inc"
#include "sema/native_borrow_bounds.inc"
    bool bind(const Entity* view,View& state,const FunctionEntity* ctor,
              syntax::Slice<syntax::Expr*> args,uint32_t at) {
        if(args.size==1)return whole_range(view,state,ctor,args[0],at);
        if(args.size!=2||!stores_range(ctor,state.type))return unknown("unsupported-view-construction",at);
        if(const auto slot=call_owner(args[0],"data"))return borrow_container(slot,view,state,args,at);
        if(args[0]&&args[0]->kind==syntax::ExprKind::Call)
            return temporary_data(view,state,args,at);
        const auto* owner=variable(args[0]);
        const auto region=regions_.find(owner);
        if(region==regions_.end()||region->second.ended||!id(owner)||
           !args[0]->facts->conversion||args[0]->facts->conversion->first!=LvalueTransform::ArrayToPointer)
            return unknown("untracked-storage",at);
        uint64_t n=0;
        if(!integer(args[1],n))return unknown("dynamic-extent",args[1]->location);
        const auto& storage=region->second;
        if(!storage.block->items.closing_location)return unknown("unavailable-scope-end",at);
        if(loans_.size()>=256)return unknown("observation-budget",at);
        loans_.push_back({id(current_),id(view),id(owner),state.kind,owner,owner->type->canonical->bound,n,
                          storage.declaration,at,storage.block->items.closing_location});
        state.active=loans_.size();
        auto& loan=loans_.back();
        if(n>loan.bound){loan.issue="extent-exceeds-storage";loan.violation=args[1]->location;}
        return true;
    }
    bool assignment(const syntax::BinaryExpr& expr) {
        const auto* view=variable(expr.left);
        auto found=views_.find(view);
        const auto* op=expr.facts?function(expr.facts->entity):nullptr;
        const auto slot=path(expr.left);
        if(slot&&containers_.count(slot))return assign_owner(expr,slot,op);
        if(found==views_.end()||!op||op->owner!=found->second.type->scope||
           (op->copy_kind!=CopyKind::MoveAssignment&&op->copy_kind!=CopyKind::CopyAssignment)||
           (!op->implicit&&!op->defaulted)||!expr.right||expr.right->kind!=syntax::ExprKind::FunctionalCast||
           !expr.right->facts)return unknown("untracked-assignment",expr.location);
        const auto& cast=static_cast<const syntax::FunctionalCastExpr&>(*expr.right);
        return bind(view,found->second,function(cast.facts->entity),cast.arguments,expr.location);
    }
    bool read(const syntax::Expr* expr,bool returning=false,const CheckedIndex* check=nullptr) {
        using namespace syntax;
        if(!expr||expr->kind==ExprKind::Literal||expr->kind==ExprKind::KeywordLiteral)return true;
        if(expr->kind==ExprKind::Id&&expr->facts&&expr->facts->type&&
           expr->facts->type->canonical->kind==TypeKind::Fundamental)return true;
        if(returning&&expr->kind==ExprKind::Id) {
            const auto found=views_.find(variable(expr));
            const auto* conversion=expr->facts?expr->facts->conversion:nullptr;
            const auto* result=current_->type->canonical->element;
            if(found==views_.end()||!found->second.active||!result||ClassOf(result)!=found->second.type||
               !conversion||conversion->form!=ConversionForm::Standard||!conversion->target||
               ClassOf(conversion->target)!=found->second.type)
                return unknown("unsupported-return",expr->location);
            // Trivial transfer of the view itself does not extend the array.
            auto& loan=loans_[found->second.active-1];
            loan.last=expr->location;
            if(!loan.issue){loan.issue="escaping-local-view";loan.violation=expr->location;}
            return true;
        }
        const auto* target=expr->facts?function(expr->facts->entity):nullptr;
        if(!target||!(expr->facts->flags&kDirectCall))
            return unknown("unsupported-use",expr->location);
        if(expr->kind==ExprKind::Call&&((target->member&&!named(target,"front")&&!named(target,"back"))||
           move_operand(expr)))return owner_call(static_cast<const CallExpr&>(*expr),target);

        // Follow only a checked, by-value local view parameter forwarded
        // unchanged through a single return statement. No guessed summary
        // for an absent body, alias, overload, or recursive reader.
        const Expr* access=expr;
        const Entity* view=nullptr;
        const Entity* parameter=nullptr;
        std::vector<Reader> readers;
        while(access->kind==ExprKind::Call&&!target->member) {
            const auto& call=static_cast<const CallExpr&>(*access);
            if(!id(target)||!target->defined||!target->scope||!target->body||target->body->try_block||
               !target->body->body||target->body->body->items.size!=1||target->contracts||
               target->type->canonical->param_count!=1||target->type->canonical->variadic||
               target->type->canonical->element->kind!=TypeKind::Fundamental||
               !call.callee||call.callee->kind!=ExprKind::Id||!call.callee->facts||
               call.callee->facts->entity!=target||call.arguments.size!=1||
               !call.arguments[0]||call.arguments[0]->kind!=ExprKind::Id||
               !call.arguments[0]->facts||!call.arguments[0]->facts->type)
                return unknown("untracked-reader",access->location);
            const auto* type=ClassOf(target->type->canonical->params[0]);
            const auto* from=call.arguments[0]->facts->entity;
            const auto* binding=target->scope->bindings;
            if(!kind(type)||ClassOf(call.arguments[0]->facts->type)!=type||!from||
               (parameter&&from!=parameter)||!binding||binding->kind!=BindingKind::Parameter||
               !binding->entity||binding->entity->kind!=EntityKind::Parameter)
                return unknown("untracked-reader",access->location);
            if(!parameter)view=from;
            parameter=binding->entity;
            const auto* stmt=target->body->body->items[0];
            if(!stmt||stmt->kind!=StmtKind::Return)return unknown("untracked-reader",access->location);
            const auto* value=static_cast<const ValueStmt*>(stmt)->value;
            if(!value||!value->facts||!(value->facts->flags&kDirectCall)||!function(value->facts->entity))
                return unknown("untracked-reader",access->location);
            if(readers.size()>=4||++changes_>2048)return unknown("reader-limit",access->location);
            for(const auto& edge:readers)
                if(edge.callee==id(target))return unknown("recursive-reader",access->location);
            readers.push_back({id(target),access->location,value->location});
            access=value;
            target=function(value->facts->entity);
        }
        const Expr* receiver=nullptr;
        uint64_t index=0;
        if(access->kind==ExprKind::Subscript&&target->is_operator&&target->operator_token==TokenKind::OP_LSQUARE) {
            const auto& sub=static_cast<const SubscriptExpr&>(*access);
            receiver=sub.base;
            if(!check&&!integer(sub.index,index))return unknown("dynamic-index",access->location);
        } else if(access->kind==ExprKind::Call&&(named(target,"front")||named(target,"back"))) {
            const auto& call=static_cast<const CallExpr&>(*access);
            if(call.callee&&call.callee->kind==ExprKind::Member&&call.arguments.empty())
                receiver=static_cast<const MemberExpr&>(*call.callee).base;
        }
        if(parameter) {
            if(!receiver||receiver->kind!=ExprKind::Id||!receiver->facts||receiver->facts->entity!=parameter)
                return unknown("untracked-reader",access->location);
        } else view=variable(receiver);
        const auto found=views_.find(view);
        if(found==views_.end()||!found->second.active||target->owner!=found->second.type->scope)
            return unknown("untracked-view-use",access->location);
        auto& loan=loans_[found->second.active-1];
        bool ended=false;
        const auto* element=loan.element;
        if(loan.temporary&&!loan.holder) {
            // A local view can only be read in a subsequent full-expression.
            ended=true;
        } else if(loan.holder) {
            const auto holder=containers_.find(loan.holder);
            if(holder==containers_.end())return unknown("untracked-storage",expr->location);
            ended=holder->second.ended;
        } else {
            const auto storage=regions_.find(loan.storage);
            if(storage==regions_.end())return unknown("untracked-storage",expr->location);
            ended=storage->second.ended;
            element=loan.storage->type->canonical->element->unqualified;
        }
        const auto* result=target->type->canonical->element;
        if(!result||result->kind!=TypeKind::LValueReference||result->element->unqualified!=element)
            return unknown("unsupported-accessor",expr->location);
        for(const auto& reader:readers)loan.readers.push_back(reader);
        loan.last=expr->location;
        ++loan.reads;
        if(check)loan.check=*check;
        if(!loan.issue&&(ended||index>=loan.extent||loan.invalidation)) {
            loan.issue=loan.invalidation?loan.invalidation:(ended?
                (loan.temporary&&!loan.holder?"read-after-temporary":"read-after-scope"):"index-out-of-range");
            loan.violation=access->location;
        }
        if(check&&!loan.issue&&check->upper>loan.extent) {
            loan.issue="possible-index-out-of-range";
            loan.violation=check->index;
        }
        if(returning&&current_->type->canonical->element->is_reference()) {
            const auto* binding=expr->facts->conversion;
            if(!binding||binding->form!=ConversionForm::Reference||binding->temporary||
               !binding->target||binding->target->canonical!=current_->type->canonical->element)
                return unknown("unsupported-reference-return",expr->location);
            if(!loan.issue){loan.issue="escaping-element-reference";loan.violation=expr->location;}
        }
        return true;
    }
    bool declaration(const syntax::Decl* decl,const syntax::CompoundStmt& scope) {
        using namespace syntax;
        if(!decl||decl->kind!=DeclKind::Simple)return unknown("unsupported-declaration",scope.location);
        for(const auto& item:static_cast<const SimpleDecl&>(*decl).declarators) {
            const auto* entity=item.declared?item.declared->entity:nullptr;
            const auto* name=NameOfDeclarator(item.declarator);
            if(!entity||entity->kind!=EntityKind::Variable||!entity->type||!name||name->components.empty()||
               !id(entity)||!automatic(*static_cast<const VariableEntity*>(entity)))
                return unknown("untracked-local",decl->location);
            const auto at=name->last().location;
            const auto* type=entity->type->canonical;
            const auto* init=item.initializer;
            if(type->kind==TypeKind::Array&&type->bound&&type->element->kind==TypeKind::Fundamental) {
                if(init) {
                    const auto* value=init->expression;
                    if(!value)return unknown("unsupported-storage-initializer",at);
                    if(value->kind==ExprKind::BracedInit) {
                        for(const auto* e:static_cast<const BracedInitList&>(*value).elements)
                            if(!read(e))return false;
                    } else if(value->kind!=ExprKind::Literal)return unknown("unsupported-storage-initializer",at);
                }
                regions_.emplace(entity,Region{&scope,at,false});
                live_.push_back(entity);
            } else if(type->kind==TypeKind::Fundamental) {
                if(init&&(init->kind!=InitializerKind::Assign||!init->expression))
                    return unknown("unsupported-initializer",at);
                if(init&&!read(init->expression))return false;
            } else if(type->kind==TypeKind::LValueReference) {
                if(!extended_owner(entity,init,scope,at))return false;
            } else {
                const auto* cls=ClassOf(type);
                const auto* view_kind=kind(cls);
                if(!view_kind) {
                    if(!local_owner(static_cast<const VariableEntity*>(entity),init,scope,at))return false;
                    continue;
                }
                auto& state=views_[entity];
                state={cls,view_kind,0};
                if(!init)continue;
                auto args=init->arguments;
                auto* assigned=init->expression;
                if(init->kind==InitializerKind::Assign&&assigned)args={&assigned,1};
                else if(init->kind==InitializerKind::Braced&&init->expression&&
                   init->expression->kind==ExprKind::BracedInit)
                    args=static_cast<const BracedInitList*>(init->expression)->elements;
                else if(init->kind!=InitializerKind::Parenthesized)return unknown("unsupported-view-construction",at);
                if(!bind(entity,state,static_cast<const VariableEntity*>(entity)->constructor,args,at))return false;
            }
        }
        return true;
    }
    bool block(const syntax::CompoundStmt& scope,unsigned depth) {
        using namespace syntax;
        const auto checkpoint=live_.size();
        const auto containers=holders_.size();
        for(const auto* stmt:scope.items) {
            if(depth>32||++nodes_>16384)return unknown("observation-budget",stmt->location);
            switch(stmt->kind) {
            case StmtKind::Declaration:
                if(!declaration(static_cast<const DeclarationStmt*>(stmt)->declaration,scope))return false;
                break;
            case StmtKind::Compound:
                if(!block(*static_cast<const CompoundStmt*>(stmt),depth+1))return false;
                break;
            case StmtKind::If:
                if(depth)return unknown("control-flow",stmt->location);
                return checked_return(scope,*static_cast<const IfStmt*>(stmt));
            case StmtKind::Expression:{
                const auto* e=static_cast<const ExpressionStmt*>(stmt)->expression;
                if(e&&e->kind==ExprKind::Assign) {
                    if(!assignment(*static_cast<const BinaryExpr*>(e)))return false;
                } else if(!read(e))return false;
                break;
            }
            case StmtKind::Return:
                if(depth||scope.items[scope.items.size-1]!=stmt)return unknown("control-flow",stmt->location);
                if(!read(static_cast<const ValueStmt*>(stmt)->value,true))return false;
                break;
            default:return unknown("control-flow",stmt->location);
            }
        }
        while(holders_.size()>containers) {
            containers_.find(holders_.back())->second.ended=true;
            holders_.pop_back();
        }
        while(live_.size()>checkpoint) {
            regions_.find(live_.back())->second.ended=true;
            live_.pop_back();
        }
        return true;
    }
    void point(std::ostream& out,uint32_t at) const {
        if(at==kNoLocation||!unit_.positions().has_diagnostic_location(at)){out<<"null";return;}
        const auto p=editor_location(unit_.positions(),at);
        if(!p.hasPoint){out<<"null";return;}
        out<<"{\"file\":";editor_dump_detail::WriteString(out,p.file);
        out<<",\"line\":"<<p.line<<",\"column\":"<<p.column<<'}';
    }
public:
    BorrowFacts(const syntax::SyntaxUnit& unit,const SemanticGraph& graph,const Entities& ids)
        :unit_(unit),global_(graph.global),ids_(ids){}
    void write(std::ostream& out,const std::vector<const Entity*>& entities) {
        using editor_dump_detail::WriteString;
        std::unordered_set<const FunctionEntity*> walked;
        for(const auto* entity:entities) {
            if(entity->kind!=EntityKind::Variable||!entity->type||!kind(ClassOf(entity->type)))continue;
            const auto* scope=entity->owner;
            if(!scope||(scope->kind!=ScopeKind::Block&&scope->kind!=ScopeKind::Function))continue;
            while(scope&&scope->kind==ScopeKind::Block)scope=scope->parent;
            const auto* fn=scope?function(scope->entity):nullptr;
            if(!fn||!id(fn)){truncated_=true;continue;}
            if(!walked.insert(fn).second)continue;
            if(walked.size()>128||nodes_>=16384){truncated_=true;break;}
            regions_.clear();live_.clear();views_.clear();containers_.clear();holders_.clear();
            current_=fn;
            const auto checkpoint=loans_.size();
            if(!fn->body||!fn->body->body||fn->body->try_block)unknown("unsupported-function",kNoLocation);
            else if(block(*fn->body->body,0))continue;
            // A later escape or conditional rebind can invalidate an earlier
            // claim about the last use. Drop this function's partial rows.
            loans_.resize(checkpoint);
        }
        bool has_containers=false;
        for(const auto& loan:loans_)if(loan.container)has_containers=true;
        out<<",\"borrowFacts\":{\"schema\":\"cxc.native-borrow-facts.v1\",\"scope\":";
        WriteString(out,has_containers?"local-storage-views-v1":"local-array-views-v1");
        out<<",\"truncated\":"<<(truncated_?"true":"false")<<",\"observations\":[";
        bool first=true;
        for(const auto& loan:loans_) {
            if(!first)out<<',';
            first=false;
            out<<"{\"functionId\":"<<loan.function<<",\"viewId\":"<<loan.view<<",\"ownerId\":";
            if(loan.owner)out<<loan.owner;else out<<"null";
            out<<",\"viewKind\":";WriteString(out,loan.kind);
            out<<",\"ownerBound\":"<<loan.bound<<",\"extent\":"<<loan.extent<<",\"reads\":"<<loan.reads;
            if(loan.container) {
                out<<",\"storageKind\":";WriteString(out,loan.container);
                out<<",\"ownerFieldId\":"<<loan.field<<",\"holderId\":";
                if(loan.holder)out<<(loan.holder>>32);else out<<"null";
                out<<",\"holderFieldId\":"<<static_cast<uint32_t>(loan.holder)<<",\"changes\":[";
                bool next=false;
                for(const auto& change:loan.changes) {
                    if(next)out<<',';
                    next=true;
                    out<<"{\"operation\":";WriteString(out,change.operation);
                    out<<",\"point\":";point(out,change.at);
                    out<<",\"toId\":"<<(change.destination>>32)<<",\"toFieldId\":"
                       <<static_cast<uint32_t>(change.destination)<<'}';
                }
                out<<']';
            }
            if(loan.temporary) {
                out<<",\"temporary\":{\"constructorId\":"<<loan.temporary<<",\"expression\":";
                point(out,loan.materialization);
                out<<",\"lifetimeEnd\":";
                WriteString(out,loan.owner?"reference-scope":"full-expression");
                out<<'}';
            }
            if(loan.check.parameter) {
                out<<",\"checkedIndex\":{\"parameterId\":"<<loan.check.parameter<<",\"condition\":";
                point(out,loan.check.condition);
                out<<",\"expression\":";point(out,loan.check.index);
                out<<",\"bound\":";point(out,loan.check.limit);
                out<<",\"nonnegativeBy\":";WriteString(out,loan.check.lower);
                out<<",\"upperExclusive\":"<<loan.check.upper<<",\"fits\":"
                   <<(loan.check.upper<=loan.extent?"true":"false")<<",\"counterexample\":";
                if(loan.check.upper>loan.extent)out<<loan.extent;else out<<"null";
                out<<'}';
            }
            if(!loan.readers.empty()) {
                out<<",\"readerCalls\":[";
                bool next=false;
                for(const auto& reader:loan.readers) {
                    if(next)out<<',';
                    next=true;
                    out<<"{\"calleeId\":"<<reader.callee<<",\"call\":";point(out,reader.call);
                    out<<",\"access\":";point(out,reader.access);
                    out<<'}';
                }
                out<<']';
            }
            out<<",\"origin\":";point(out,loan.origin);
            out<<",\"borrow\":";point(out,loan.borrow);
            out<<",\"ownerEnd\":";point(out,loan.end);
            out<<",\"lastUse\":";point(out,loan.last);
            out<<",\"issue\":";if(loan.issue)WriteString(out,loan.issue);else out<<"null";
            out<<",\"violation\":";point(out,loan.violation);
            out<<'}';
        }
        out<<"],\"unknown\":[";
        first=true;
        for(const auto& x:unknown_) {
            if(!first)out<<',';
            first=false;
            out<<"{\"functionId\":"<<x.function<<",\"reason\":";WriteString(out,x.reason);
            out<<",\"point\":";point(out,x.location);
            out<<'}';
        }
        out<<']';
        write_enum_checks(out,entities);
        out<<'}';
    }
#include "sema/native_borrow_switches.inc"
};
} // namespace sema::native_borrow_detail
