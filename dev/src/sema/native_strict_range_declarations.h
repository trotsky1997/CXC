// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "sema/analyzer.h"
#include "sema/semantic_graph.h"
#include "sema/entity_records.h"
#include "sema/expression_facts.h"
#include "syntax/ast.h"
#include "lex/identifier_table.h"

#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace sema::strict_range {
using namespace syntax;
template<class Source,class Audit>
class Declarations {
    Source& s;
    enum Kind { Invalid, Void, Boolean, Extent, Difference, Cursor, Constant, Mutable,
                Pointer, PointerRef, Pair, Predicate, Element, Index };
    struct Shape {
        Kind kind=Invalid;
        unsigned pos=0;
        bool count() const {return kind==Extent||kind==Difference||kind==Index;}
        bool actual() const {return kind!=Invalid&&kind!=Void;}
    };
    struct Slot {
        const Identifier* name=nullptr;
        Shape type;
        bool readonly=false;
    };
    struct Frame {
        const FunctionEntity* fn;
        const TemplateHead* head;
        const Scope* block;
        Shape result;
        const ClassEntity* pair=nullptr;
        const ClassEntity* default_compare=nullptr;
        unsigned count=0;
        std::vector<Slot> slots;
        unsigned loops=0,movement=0,calls=0,exits=0;
        bool guarded=false;
        unsigned moved_end=0;
        unsigned changes[24]={};
        unsigned changes_to(unsigned mask) const {
            unsigned total=0;
            for(unsigned i=0;i<24;++i)if(mask&(1u<<i))total+=changes[i];
            return total;
        }
        const Slot* find(const Identifier* name) const {
            for(const auto& p:slots)if(p.name==name)return &p;
            return nullptr;
        }
        bool bind(const Identifier* id,Shape type,bool readonly=false) {
            if(!id||!type.actual()||find(id)||slots.size()>=24)return false;
            slots.push_back({id,type,readonly});return true;
        }
    };
    std::unordered_map<const FunctionEntity*,Shape> primaries_;
    std::unordered_map<const ClassEntity*,TokenKind> predicates_;
    bool enabled(const Scope* owner,uint32_t limit=0) {
        return owner&&owner->kind==ScopeKind::Namespace&&s.isolated_at(owner,limit)&&!s.summaries_&&
            !s.unexpected_enrolled_&&!s.expected_provider_witness_&&!s.allocation_role_&&!s.analyzer_.c_source();
    }
    static const Name* direct(const Expr* e) {
        if(!e||e->kind!=ExprKind::Id||e->adl_only)return nullptr;
        const auto* n=static_cast<const IdExpr*>(e)->name;
        return Source::plain_name(n)&&!n->global&&!n->typename_keyword?n:nullptr;
    }
    const Scope* qualified(const Frame& f,const Name* n,unsigned names) {
        if(!n||n->global||n->dependent_qualifier||n->components.size<=names||n->components.size>5)return nullptr;
        const auto* prefix=n->components[0].identifier;
        if(!prefix||f.find(prefix))return nullptr;
        for(const auto* scope=f.block;scope!=s.graph_.global;scope=scope->parent)
            if(!s.isolated_at(scope,f.fn->definition_ordinal)||!s.step(n->location)||
               s.graph_.names.find(scope,prefix))return nullptr;
        const auto* scope=s.graph_.global;
        for(unsigned i=0;i<n->components.size-names;++i) {
            scope=s.invoke_namespace(scope,n->components[i],f.fn->definition_ordinal);
            if(!scope)return nullptr;
        }
        return scope;
    }
    const ClassEntity* comparator_class(const Scope* owner,const Name* name) {
        if(!Source::plain_name(name)||name->qualified())return nullptr;
        const auto* entry=s.graph_.names.find(owner,name->last().identifier);
        const auto* tag=entry&&entry->type==entry->tag&&!entry->value?entry->tag:nullptr;
        const auto* c=tag&&!tag->introduced_by_using&&tag->declared_in==owner&&tag->entity&&
            tag->entity->kind==EntityKind::Class?static_cast<const ClassEntity*>(tag->entity):nullptr;
        return c&&c->owner==owner&&predicates_.contains(c)?c:nullptr;
    }
    bool template_head(Frame& frame,const TemplateDecl& t) {
        const auto* f=frame.fn;
        const auto* h=frame.head;
        const auto* scope=f->template_parameters;
        if(!h||!h->parameters||h->count!=t.parameters->parameters.size||h->trailing_pack!=h->count||
           !scope||scope->parent!=f->owner||f->scope->parent!=scope||scope->directives)return false;
        for(unsigned i=0;i<h->count;++i) {
            const auto* p=h->parameters[i];const auto* w=t.parameters->parameters[i];
            if(!w||!p||p->owner!=scope||(h->default_values&&h->default_values[i]))return false;
            const auto* fallback=h->defaults?h->defaults[i]:nullptr;
            if(fallback) {
                if(fallback!=w->default_type||i+1!=h->count||h->count!=4||
                   !(frame.default_compare=comparator_class(f->owner,s.invocation_name(fallback))))return false;
                auto required=*w;required.default_type=nullptr;
                if(!s.selector_type_head(&required,p,scope,i,false,nullptr,nullptr))return false;
            }else if(!s.selector_type_head(w,p,scope,i,false,nullptr,nullptr))return false;
        }
        const ConstraintPredicate* condition=nullptr;
        if(!Audit::constraint(s.analyzer_,f,condition))return false;
        const auto* expr=TemplateConstraint(t);
        if(!expr)return !condition;
        if(!condition||h->count!=3||condition->definition!=expr||condition->owner!=f->owner||
           condition->head!=h||condition->parameters!=scope||condition->type_constraint_count||
           condition->trailing||condition->this_type||condition->normalization_state!=FactState::NotStarted)return false;
        const Expr* guard=expr;
        while(guard&&guard->kind==ExprKind::Paren)guard=static_cast<const ParenExpr*>(guard)->inner;
        return s.exchange_trait(guard,h->parameters[1]->name,GnuTrait::IsIntegral);
    }
    bool fundamental(const Type* t,FundamentalType kind) {
        return t&&t->kind==TypeKind::Fundamental&&t->fundamental==kind&&!t->cv&&s.checked_type(t);
    }
    bool extent(const Frame& frame,const Name* n,const Type* type) {
        if(!Source::plain_name(n)||n->qualified()||frame.find(n->last().identifier)||
           s.graph_.names.find(frame.fn->template_parameters,n->last().identifier))return false;
        const auto* entry=s.graph_.names.find(frame.fn->owner,n->last().identifier);
        const auto* b=entry?entry->type:nullptr;
        return b&&b->kind==BindingKind::TypeAlias&&!b->introduced_by_using&&b->declared_in==frame.fn->owner&&
            b->entity&&b->entity->kind==EntityKind::Typedef&&s.same_type(b->type,b->entity->type)&&
            fundamental(b->type,FundamentalType::UnsignedLongInt)&&(!type||s.same_type(type,b->type));
    }
    Shape projection(Frame& frame,const Name* n,const Type* type) {
        const bool member=n->typename_keyword;
        const auto* scope=qualified(frame,n,member?2:1);
        if(!scope||scope!=frame.fn->owner->parent)return {};
        const auto& part=n->components[n->components.size-(member?2:1)];
        const auto* a=frame.head->parameters[0];
        if(!Source::invoke_component(part,member?1:2)||!s.selector_written_type_arg(part.arguments[0],a->name))return {};
        const auto* entry=s.graph_.names.find(scope,part.identifier);const auto* tag=entry?entry->tag:nullptr;
        const auto* primary=tag&&tag==entry->type&&IsClassTemplate(tag)&&!tag->introduced_by_using&&
            tag->declared_in==scope&&tag->entity&&tag->entity->kind==EntityKind::Class?
            static_cast<const ClassEntity*>(tag->entity):nullptr;
        if(!primary||primary->name!=part.identifier||primary->owner!=scope)return {};
        if(member) {
            auto it=s.iterator_traits_.find(primary);
            if(it==s.iterator_traits_.end()||!it->second.partial||!Source::invoke_component(n->last(),0)||
               n->last().identifier!=it->second.names[0]||
               !s.same_type(s.dependent_member_argument(type,primary,n->last().identifier),a->type))return {};
            return {Difference};
        }
        const auto* c=s.invocation_instance(type,2);
        if(!c||c->templ->pattern!=primary||!s.inert_class_templates_.contains(primary)||
           primary->templ->definition->members.size!=15||!s.selector_written_type_arg(part.arguments[1],a->name)||
           c->templ->primary_arguments||c->templ->definition||c->templ->definition_state!=FactState::NotStarted||
           !s.same_type(c->templ->arguments[0],a->type)||!s.same_type(c->templ->arguments[1],a->type))return {};
        if(!s.record_formations_.contains(c)&&c->templ->specialization_location!=part.location)return {};
        if(frame.pair)return {};
        frame.pair=c;
        return {Pair};
    }
    static bool pointer(const Declarator* d,unsigned i,TokenKind kind) {
        const auto& p=d->pointers[i];
        return p.kind==kind&&!p.class_name&&!p.atomic&&p.cv.empty();
    }
    static bool simple(const Declarator* d,bool function) {
        return d&&!d->abstract&&!d->nested&&!d->attributes&&!d->c_prototype_star&&!d->c_nested_type_attributes&&
            d->pack==PackPosition::None&&d->suffixes.size==unsigned(function)&&d->name&&!d->name->qualified();
    }
    Shape shape(Frame& frame,Slice<DeclSpecifier> specs,unsigned start,const Declarator* d,const Type* type) {
        if(!type||type->cv||!s.checked_type(type)||specs.size<=start||specs.size>start+2||d->pointers.size>2)return {};
        const bool constant=specs.size==start+2;
        if(constant&&(specs[start].kind!=DeclSpecKind::Keyword||specs[start].keyword!=TokenKind::KW_CONST))return {};
        const auto& part=specs[specs.size-1];
        if(part.kind==DeclSpecKind::Keyword&&start&&!constant&&d->pointers.empty()) {
            if(part.keyword==TokenKind::KW_VOID&&IsVoid(type))return {Void};
            if(part.keyword==TokenKind::KW_BOOL&&fundamental(type,FundamentalType::Bool))return {Boolean};
        }
        const auto* n=part.kind==DeclSpecKind::Name?part.name:nullptr;
        if(!n)return {};
        if(d->pointers.empty()&&!constant) {
            if(n->qualified())return start?projection(frame,n,type):Shape{};
            if(extent(frame,n,type))return {Extent};
        }
        if(!Source::plain_name(n)||n->qualified())return {};
        for(unsigned i=0;i<frame.head->count;++i) {
            const auto* p=frame.head->parameters[i];
            if(n->last().identifier!=p->name)continue;
            if(d->pointers.empty())return !constant&&s.same_type(p->type,type)?Shape{Cursor,i}:Shape{};
            const bool ref=pointer(d,d->pointers.size-1,TokenKind::OP_AMP);
            if(ref) {
                if(type->kind!=TypeKind::LValueReference||!type->element)return {};
                type=type->element;
                if(d->pointers.size==1)return type->cv==(constant?kConst:0)&&s.same_type(type->unqualified,p->type)?
                    Shape{constant?Constant:Mutable,i}:Shape{};
            }
            if(!constant&&!start&&d->pointers.size==unsigned(ref)+1&&pointer(d,0,TokenKind::OP_STAR)&&
               type->kind==TypeKind::Pointer&&!type->cv&&s.same_type(type->element,p->type))return {ref?PointerRef:Pointer,i};
        }
        return {};
    }
    static bool empty_list(const Expr* e) {
        if(!e||e->kind!=ExprKind::BracedInit)return false;
        const auto& list=static_cast<const BracedInitList&>(*e);
        return list.elements.empty()&&!list.trailing_comma&&!list.designators&&!list.has_c_designators;
    }
    bool formals(Frame& frame,const FunctionDecl& d,bool member) {
        const auto* f=frame.fn;
        const auto* t=f->type;const auto* fn=d.declarator;
        if(!simple(fn,true)||!t||t->kind!=TypeKind::Function||t->cv||t->variadic||t->target!=target_model::Target::Linux||
           t->param_count<2||t->param_count>6||!t->params||!s.same_type(t,f->signature)||d.attributes||
           d.specifiers.size<2||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||t->function_cv!=(member?kConst:0))return false;
        const auto& suffix=fn->suffixes[0];const auto* params=suffix.parameters;
        const bool defaults=frame.default_compare;
        if(suffix.kind!=DeclaratorSuffixKind::Function||suffix.qualifiers.size!=unsigned(member)||!params||
           params!=f->parameters||params->has_defaults!=defaults||bool(f->default_arguments)!=defaults||
           params->ellipsis||params->parameters.size!=t->param_count)return false;
        if(member) {
            const auto& op=fn->name->last();
            if(op.kind!=NameComponentKind::Operator||op.op!=TokenKind::OP_LPAREN||op.template_keyword||
               op.has_arguments||!f->has_implicit_object())return false;
        }else if(!Source::plain_name(fn->name)||fn->name->last().identifier!=f->name)return false;
        frame.result=shape(frame,d.specifiers,1,fn,t->element);
        if(!frame.result.kind||frame.result.kind==Mutable||frame.result.kind==PointerRef)return false;
        auto* b=f->scope->bindings;
        for(uint32_t i=0;i<t->param_count;++i) {
            const auto* param=params->parameters[i];const auto* type=t->params[i];
            if(!param||param->explicit_object||!simple(param->declarator,false)||
               !Source::plain_name(param->declarator->name))return false;
            const auto* id=param->declarator->name->last().identifier;
            const auto part=shape(frame,param->specifiers,0,param->declarator,type);
            if(!part.kind||!id||!s.exchange_parameter(f->scope,b,id,type)||
               b->dependent!=(part.kind!=Extent)||!frame.bind(id,part,part.kind==Constant))return false;
            const auto* init=param->default_argument;
            if(defaults&&i+1==t->param_count) {
                if(!init||init->kind!=InitializerKind::Assign||!init->arguments.empty()||part.kind!=Cursor||
                   part.pos+1!=frame.head->count||!empty_list(init->expression)||init->expression!=f->default_arguments[i])
                    return false;
            }else if(init||(defaults&&f->default_arguments[i]))return false;
            b=b->next;
        }
        frame.count=t->param_count;
        return !b;
    }
    bool ready(Frame& frame,const TemplateDecl& t,const FunctionDecl& d,const Scope* owner,bool member) {
        const auto* f=frame.fn;const auto* b=d.declared;
        const auto* h=frame.head;
        if(!h||!f||!f->name||!f->is_constexpr||f->is_consteval||!f->templated||f->member!=member||
           f->instantiated||f->primary||PatternOf(f)||ArgumentsOf(f)||f->explicit_specialization||
           f->explicit_instantiation||f->extern_instantiation||f->instantiation!=FactState::NotStarted||
           !f->defined||f->unanalyzed_body||f->definition_location!=d.location+1||!f->inline_member||
           !f->is_inline||f->deleted||f->used||f->definition_demanded||f->demand_node||
           f->demands||f->last_demand||f->is_operator!=member||f->is_static||f->explicit_object||
           f->noexcept_pending||s.graph_.throw_specification(f)||f->nothrow||f->exception_spec||
           f->internal_linkage||f->c_linkage||f->builtin!=BuiltinFunction::None||!s.explicit_abi_supported(f)||
           f->owner!=owner||b->name!=f->name||b->kind!=BindingKind::Function||b->declared_in!=owner||
           b->introduced_by_using||b->hidden||b->invisible||!s.same_type(b->type,f->type)||f->contracts||
           !f->scope||f->scope->kind!=ScopeKind::Function||f->scope->entity!=f||
           f->templ->trailing_result||f->templ->definition_type||f->body!=&d.body||d.body.try_block||
           d.body.ctor_initializer||d.body.reserved_call||!d.body.body||d.body.body->selection_init||
           !frame.block||frame.block->kind!=ScopeKind::Block||frame.block->parent!=f->scope||
           frame.block->next_sibling||frame.block->directives)return false;
        if(!template_head(frame,t)||!formals(frame,d,member))return false;
        const auto* entry=s.graph_.names.find(owner,f->name);
        bool seen=false;
        for(const auto* p=entry?entry->functions:nullptr;p;p=p->next) {
            if(!s.step(t.location))return false;
            if(s.function(p->binding)!=f)continue;
            if(seen||p->binding!=b)return false;
            seen=true;
        }
        return seen;
    }
    static Frame make_frame(const FunctionEntity* f) {
        return {f,f?HeadOf(f):nullptr,f&&f->scope?f->scope->children:nullptr};
    }
public:
    explicit Declarations(Source& source):s(source) {}
    bool comparator(const ClassDecl& d,const Scope* owner) {
        if(!enabled(owner)||d.specifier.kind!=DeclSpecKind::Class)return false;
        const auto* w=d.specifier.class_specifier;
        if(!w||!Source::plain_name(w->name)||w->name->qualified()||w->key!=TokenKind::KW_STRUCT||
           w->attributes||w->final||w->pack||w->storage||w->has_base_clause||!w->bases.empty()||
           w->members.size!=1||!w->members[0]||w->members[0]->kind!=DeclKind::Template)return false;
        const auto* e=s.graph_.names.find(owner,w->name->last().identifier);
        const auto* tag=e?e->tag:nullptr;
        const auto* c=tag&&tag==e->type&&!e->value&&!tag->introduced_by_using&&tag->declared_in==owner&&
            tag->entity&&tag->entity->kind==EntityKind::Class?static_cast<const ClassEntity*>(tag->entity):nullptr;
        if(!c||c->templ||c->owner!=owner||!c->scope||c->scope->entity!=c||c->scope->parent!=owner||
           !c->complete||!c->empty||c->bases||c->members||c->dynamic||c->polymorphic||c->has_conversion_functions||
           c->user_declared_constructor||c->pack||c->packed||c->alignment_request||c->may_alias||
           c->name!=tag->name||c->key!=w->key||!s.same_type(c->type,tag->type))return false;
        const auto& t=static_cast<const TemplateDecl&>(*w->members[0]);
        if(!t.parameters||t.parameters->parameters.size!=2||!t.declaration||t.declaration->kind!=DeclKind::Function||
           !s.step(t.location))return false;
        const auto& method=static_cast<const FunctionDecl&>(*t.declaration);
        auto frame=make_frame(s.function(method.declared));
        if(!ready(frame,t,method,c->scope,true)||frame.result.kind!=Boolean||frame.count!=2||
           method.body.body->items.size!=1)return false;
        for(unsigned i=0;i<2;++i)
            if(frame.slots[i].type.kind!=Constant||frame.slots[i].type.pos!=i)return false;
        const auto* ret=method.body.body->items[0];
        if(!ret||ret->kind!=StmtKind::Return)return false;
        const auto* value=static_cast<const ValueStmt*>(ret)->value;
        const auto* cmp=value&&value->kind==ExprKind::Binary?static_cast<const BinaryExpr*>(value):nullptr;
        if(!cmp||(cmp->op!=TokenKind::OP_LT&&cmp->op!=TokenKind::OP_EQ)||
           !s.iterator_id(cmp->left,frame.slots[0].name)||!s.iterator_id(cmp->right,frame.slots[1].name)||
           !predicates_.emplace(c,cmp->op).second||!s.type_only_patterns_.insert(c).second||
           !primaries_.emplace(frame.fn,frame.result).second)return false;
        ++s.out_.lookup_identity_checks;
        return true;
    }
    bool declaration(const TemplateDecl& t,const Scope* owner) {
        if(!t.parameters||t.parameters->parameters.empty()||t.parameters->parameters.size>4||
           !t.declaration||t.declaration->kind!=DeclKind::Function||!s.step(t.location))return false;
        const auto& d=static_cast<const FunctionDecl&>(*t.declaration);
        auto f=make_frame(s.function(d.declared));
        if(!f.fn||!enabled(owner,f.fn->definition_ordinal)||!ready(f,t,d,owner,false))return false;
        if(!search(f,d.body.body)&&!check_body(f,d.body.body))return false;
        if(nonempty(f,d.body.body->items))nonempty_.insert(f.fn);
        if(f.pair) {
            // Formations count repeats of the same canonical arguments.
            // A saturated counter can never authorize an extra use.
            auto [it,first]=s.record_formations_.emplace(f.pair,0);
            if(!first&&++it->second>=UINT8_MAX)return false;
        }
        if(!primaries_.emplace(f.fn,f.result).second)return false;
        ++s.out_.lookup_identity_checks;
        return true;
    }
private:
    const Slot* local(const Frame& f,const Expr* e) {
        const auto* n=direct(e);
        if(!n||n->qualified())return nullptr;
        return f.find(n->last().identifier);
    }
    static bool exact(Shape a,Shape b) {return a.kind==b.kind&&a.pos==b.pos;}
    static bool cursor(Shape a) {return a.kind==Cursor||a.kind==Pointer;}
    static bool place(Shape a) {return a.kind==Constant||a.kind==Element;}
    static bool count(Shape a) {return a.count()||a.kind==Cursor;}
    static bool test(Shape a) {return a.kind==Boolean||a.kind==Extent;}
    static bool writable(const Slot* slot) {
        return slot&&!slot->readonly&&(cursor(slot->type)||slot->type.count());
    }
    static unsigned bit(const Frame& f,const Slot* x) {
        return x?1u<<(x-f.slots.data()):0u;
    }
    static bool end_parameter(const Frame& f,const Slot* x) {
        if(!x||x->type.kind!=Cursor||x>=f.slots.data()+f.count)return false;
        bool prev=false;
        for(const auto* p=f.slots.data();p<f.slots.data()+f.count;++p) {
            if(p==x||!exact(x->type,p->type))continue;
            if(p>x)return false;
            prev=true;
        }
        return prev;
    }
    // Pattern-only guards. These never prove an actual iterator extent,
    // assignment, comparison, call, or backedge for a concrete selection.
    static bool element(const Frame& f,const Slot* x) {
        return f.guarded&&x&&x->type.kind==Cursor&&
            (!end_parameter(f,x)||(f.moved_end&bit(f,x)));
    }
    unsigned controls(const Frame& f,const Expr* e,unsigned depth) {
        if(!e||depth>24||!s.step(e->location))return 0;
        if(e->kind==ExprKind::Binary) {
            const auto& b=static_cast<const BinaryExpr&>(*e);
            return controls(f,b.left,depth+1)|controls(f,b.right,depth+1);
        }
        if(e->kind==ExprKind::Unary)return controls(f,static_cast<const UnaryExpr*>(e)->operand,depth+1);
        if(e->kind==ExprKind::Paren)return controls(f,static_cast<const ParenExpr*>(e)->inner,depth+1);
        return bit(f,local(f,e));
    }
    bool move_cast(Frame& f,const Expr* expr,const Slot& slot) {
        if(!expr||expr->kind!=ExprKind::Cast)return false;
        const auto& c=static_cast<const CastExpr&>(*expr);
        const auto* t=c.type;
        return c.cast==TokenKind::KW_STATIC_CAST&&t&&t->specifiers.size==1&&t->specifiers[0].kind==DeclSpecKind::Name&&
            s.expected_param_name(t->specifiers[0].name,f.head->parameters[0]->name)&&
            s.cast_reference_declarator(t->declarator,TokenKind::OP_LAND,true,false)&&local(f,c.operand)==&slot;
    }
    bool exchange(Frame& f,const CompoundItems& items) {
        if(items.size!=3||f.count!=2||f.head->count!=1||f.result.kind!=Void||
           !exact(f.slots[0].type,{Mutable})||!exact(f.slots[1].type,{Mutable}))return false;
        const auto* d=static_cast<const SimpleDecl*>(s.iterator_declaration(items[0],DeclKind::Simple));
        if(!d||d->decomposition||d->attributes||d->declarators.size!=1||d->specifiers.size!=1||
           d->specifiers[0].kind!=DeclSpecKind::Name||
           !s.expected_param_name(d->specifiers[0].name,f.head->parameters[0]->name))return false;
        const auto& a=d->declarators[0];const auto* init=a.initializer;
        if(!init||init->kind!=InitializerKind::Parenthesized||init->expression||init->arguments.size!=1||
           !move_cast(f,init->arguments[0],f.slots[0])||!s.iterator_name(a.declarator,false)||
           !a.declared||a.declared->declared_in!=f.block||a.declared->kind!=BindingKind::Variable||
           !s.same_type(a.declared->type,f.head->parameters[0]->type)||
           !f.bind(a.declarator->name->last().identifier,{Cursor}))return false;
        for(unsigned i=0;i<2;++i) {
            const auto* op=s.iterator_binary(s.iterator_statement(items[i+1]),TokenKind::OP_ASS,ExprKind::Assign);
            if(!op||local(f,op->left)!=&f.slots[i]||!move_cast(f,op->right,f.slots[i+1]))return false;
        }
        return true;
    }
    bool pointer_operation(Frame& f,const CompoundItems& items) {
        if(items.size!=1||!items[0]||f.head->count!=1||f.count!=2)return false;
        if(f.result.kind==Extent) {
            if(!exact(f.slots[0].type,{Pointer})||!exact(f.slots[1].type,{Pointer})||
               items[0]->kind!=StmtKind::Return)return false;
            const auto* e=static_cast<const ValueStmt*>(items[0])->value;
            if(!e||e->kind!=ExprKind::Conditional)return false;
            const auto& cond=static_cast<const ConditionalExpr&>(*e);
            const auto* eq=s.iterator_binary(cond.condition,TokenKind::OP_EQ);
            const auto* cast=cond.else_expr&&cond.else_expr->kind==ExprKind::Cast?
                static_cast<const CastExpr*>(cond.else_expr):nullptr;
            const auto* sub=cast?s.iterator_binary(cast->operand,TokenKind::OP_MINUS):nullptr;
            return eq&&sub&&s.iterator_literal(cond.then_expr,"0")&&cast->cast==TokenKind::KW_STATIC_CAST&&
                extent(f,s.invocation_name(cast->type),f.fn->type->element)&&
                local(f,eq->left)==&f.slots[0]&&local(f,eq->right)==&f.slots[1]&&
                local(f,sub->left)==&f.slots[1]&&local(f,sub->right)==&f.slots[0];
        }
        if(!exact(f.slots[0].type,{PointerRef})||f.slots[1].type.kind!=Extent||
           f.result.kind!=Void||items[0]->kind!=StmtKind::If)return false;
        const auto& branch=static_cast<const IfStmt&>(*items[0]);
        const auto* test=s.iterator_binary(branch.condition.expression,TokenKind::OP_NE);
        const auto* move=s.iterator_binary(s.iterator_statement(branch.then_branch),TokenKind::OP_PLUSASS,ExprKind::Assign);
        return test&&move&&!branch.condition.declaration&&!branch.is_constexpr&&!branch.else_branch&&
            local(f,test->left)==&f.slots[1]&&s.iterator_literal(test->right,"0")&&
            local(f,move->left)==&f.slots[0]&&local(f,move->right)==&f.slots[1];
    }
    bool order(Frame& f,const Expr* e,unsigned a,unsigned b) {
        if(!e||e->kind!=ExprKind::Call)return false;
        const auto& c=static_cast<const CallExpr&>(*e);
        return c.arguments.size==2&&local(f,c.callee)==&f.slots[3]&&
            local(f,c.arguments[0])==&f.slots[a]&&local(f,c.arguments[1])==&f.slots[b];
    }
    bool select(Frame& f,const CompoundItems& items) {
        if(items.size!=1||!items[0]||items[0]->kind!=StmtKind::Return||f.count>4||
           !exact(f.result,{Constant}))return false;
        for(unsigned i=0;i<f.count;++i)
            if(!exact(f.slots[i].type,i==3?Shape{Cursor,1}:Shape{Constant}))return false;
        const auto* expr=static_cast<const ValueStmt*>(items[0])->value;
        if(!expr)return false;
        if(f.count==3) {
            if(f.head->count!=1||expr->kind!=ExprKind::Call)return false;
            const auto& c=static_cast<const CallExpr&>(*expr);
            if(c.arguments.size!=4||!c.arguments[3]||c.arguments[3]->kind!=ExprKind::FunctionalCast)return false;
            for(unsigned i=0;i<3;++i)if(local(f,c.arguments[i])!=&f.slots[i])return false;
            return exact(call(f,c,0),f.result);
        }
        if(expr->kind!=ExprKind::Conditional)return false;
        const auto& e=static_cast<const ConditionalExpr&>(*expr);
        if(local(f,e.then_expr)!=&f.slots[1])return false;
        if(f.count==2) {
            const auto* cmp=s.iterator_binary(e.condition,TokenKind::OP_LT);
            if(!cmp||f.head->count!=1||local(f,e.else_expr)!=&f.slots[0])return false;
            const auto* left=local(f,cmp->left);const auto* right=local(f,cmp->right);
            return left&&right&&left!=right;
        }
        if(!order(f,e.condition,0,1)||!e.else_expr||e.else_expr->kind!=ExprKind::Conditional)return false;
        const auto& other=static_cast<const ConditionalExpr&>(*e.else_expr);
        return f.head->count==2&&order(f,other.condition,2,0)&&local(f,other.then_expr)==&f.slots[2]&&
            local(f,other.else_expr)==&f.slots[0];
    }
    Shape dispatch(Frame& f,const Name* n,const Shape* args,unsigned count) {
        const auto* owner=qualified(f,n,1);
        if(owner!=f.fn->owner)return {};
        const auto* entry=s.graph_.names.find(owner,n->last().identifier);
        Shape result;
        for(const auto* v=entry?entry->functions:nullptr;v;v=v->next) {
            if(!s.step(n->location)||!v->binding||v->binding->introduced_by_using)return {};
            const auto* target=s.function(v->binding);
            if(!target||target->owner!=owner||target->name!=n->last().identifier||!target->definition_location||
               !target->type||target->type->kind!=TypeKind::Function)return {};
            if(target->definition_location>f.fn->definition_location)continue;
            if(target->type->param_count!=count)continue;
            auto it=primaries_.find(target);
            const bool recursive=target==f.fn;
            if(recursive) {
                if(f.exits==0||!f.calls)return {};
            }else if(it==primaries_.end())return {};
            auto r=recursive?f.result:it->second;
            if(r.kind==Cursor||r.kind==Constant||r.kind==Pair) {
                const auto* h=HeadOf(target);
                if(!h||r.pos>=h->count)return {};
                unsigned i=0;
                while(i<count) {
                    const auto* arg=target->type->params[i];
                    if(r.kind==Constant&&arg->kind==TypeKind::LValueReference)arg=arg->element->unqualified;
                    if(s.same_type(arg,h->parameters[r.pos]->type))break;
                    ++i;
                }
                if(i==count||(r.kind==Constant?!exact(args[i],f.result):!cursor(args[i])))return {};
                r.pos=args[i].pos;
            }
            if(result.kind&&!exact(r,result))return {};
            result=r;
        }
        if(result.kind)++f.calls;
        return result;
    }
    Shape call(Frame& f,const CallExpr& c,unsigned depth) {
        const auto* n=direct(c.callee);
        const auto count=c.arguments.size;
        if(!n||count<1||count>6)return {};
        Shape args[6];
        for(unsigned i=0;i<count;++i) {
            args[i]=expression(f,c.arguments[i],depth+1);
            if(!args[i].actual())return {};
        }
        if(n->qualified()) {
            if(count==1&&args[0].kind==Element&&f.fn->owner->parent&&
               s.exchange_move(c.callee,f.fn->owner->parent,f.block))return {Element,args[0].pos};
            return dispatch(f,n,args,count);
        }
        const auto* pred=f.find(n->last().identifier);
        if(!pred||count>2||(pred->type.kind!=Cursor&&pred->type.kind!=Mutable)||pred->type.pos==0)return {};
        for(unsigned i=0;i<count;++i)if(!place(args[i]))return {};
        return {Boolean};
    }
    Shape construct(Frame& f,const FunctionalCastExpr& cast) {
        if(cast.compound_type||cast.compound_storage||cast.aggregate||!cast.arguments.empty()||
           !empty_list(cast.braced)||cast.type.size!=1||cast.type[0].kind!=DeclSpecKind::Name)return {};
        const auto* n=cast.type[0].name;
        if(!Source::plain_name(n)||f.find(n->last().identifier)||
           s.graph_.names.find(f.fn->template_parameters,n->last().identifier)||
           !comparator_class(f.fn->owner,n))return {};
        return {Predicate};
    }
    Shape arithmetic(Frame& f,const BinaryExpr& op,unsigned depth) {
        const auto a=expression(f,op.left,depth+1);
        const bool guarded=f.guarded;
        if((op.op==TokenKind::OP_LAND||op.op==TokenKind::OP_LOR)&&controls(f,op.left,0))f.guarded=true;
        const auto b=expression(f,op.right,depth+1);
        f.guarded=guarded;
        if(!a.actual()||!b.actual()||op.alternative)return {};
        switch(op.op) {
        case TokenKind::OP_LT:case TokenKind::OP_GT:case TokenKind::OP_EQ:case TokenKind::OP_NE:
            if(local(f,op.left)&&local(f,op.left)==local(f,op.right))return {};
            return exact(a,b)||(place(a)&&place(b))||(count(a)&&count(b))?Shape{Boolean}:Shape{};
        case TokenKind::OP_LAND:case TokenKind::OP_LOR:
            return test(a)&&test(b)?Shape{Boolean}:Shape{};
        case TokenKind::OP_MINUS:
            if(cursor(a)&&exact(a,b))return {Difference};
            if(a.count()&&b.count())return {Extent};
            return {};
        case TokenKind::OP_PLUS:
            if(cursor(a)&&b.kind==Extent)return a;
            if(a.count()&&b.count())return {Extent};
            return {};
        case TokenKind::OP_DIV:case TokenKind::OP_STAR:
            if(a.kind==Extent&&s.expected_literal(op.right,"2"))return {Extent};
            return {};
        default:return {};
        }
    }
    Shape expression(Frame& f,const Expr* e,unsigned depth) {
        if(!e||depth>48||!s.step(e->location))return {};
        switch(e->kind) {
        case ExprKind::Paren:return expression(f,static_cast<const ParenExpr*>(e)->inner,depth+1);
        case ExprKind::Id:{
            const auto* p=local(f,e);
            if(!p||(e->facts&&e->facts->entity&&e->facts->entity->kind!=EntityKind::Parameter&&
                    e->facts->entity->kind!=EntityKind::Variable))return {};
            return p?p->type:Shape{};
        }
        case ExprKind::KeywordLiteral:{
            const auto k=static_cast<const KeywordLiteralExpr*>(e)->keyword;
            return (k==TokenKind::KW_TRUE||k==TokenKind::KW_FALSE)?Shape{Boolean}:Shape{};
        }
        case ExprKind::Literal:
            if(s.expected_literal(e,"0")||s.expected_literal(e,"1")||s.expected_literal(e,"2"))return {Index};
            return {};
        case ExprKind::Binary:return arithmetic(f,*static_cast<const BinaryExpr*>(e),depth);
        case ExprKind::Conditional:{
            const auto& q=static_cast<const ConditionalExpr&>(*e);
            if(!test(expression(f,q.condition,depth+1)))return {};
            const auto a=expression(f,q.then_expr,depth+1);
            const auto b=expression(f,q.else_expr,depth+1);
            return a.count()&&b.count()?Shape{Extent}:Shape{};
        }
        case ExprKind::FunctionalCast:return construct(f,*static_cast<const FunctionalCastExpr*>(e));
        case ExprKind::Call:return call(f,*static_cast<const CallExpr*>(e),depth);
        case ExprKind::Subscript:{
            const auto& x=static_cast<const SubscriptExpr&>(*e);
            const auto* slot=local(f,x.base);
            if(!element(f,slot)||x.extended_subscript||!x.multi_arguments.empty()||
               !expression(f,x.index,depth+1).count())return {};
            return {Element,slot->type.pos};
        }
        case ExprKind::Unary:{
            const auto& u=static_cast<const UnaryExpr&>(*e);
            if(u.alternative)return {};
            if(u.op==TokenKind::OP_LNOT)return test(expression(f,u.operand,depth+1))?Shape{Boolean}:Shape{};
            const auto* slot=local(f,u.operand);
            if(!slot)return {};
            if(u.op==TokenKind::OP_STAR&&element(f,slot)) {
                return {Element,slot->type.pos};
            }
            if((u.op==TokenKind::OP_INC||u.op==TokenKind::OP_DEC)&&(writable(slot)||
               (f.result.kind==Void&&slot->type.kind==Mutable&&slot==&f.slots[0]&&u.op==TokenKind::OP_INC))) {
                if(end_parameter(f,slot)) {
                    if(u.op!=TokenKind::OP_DEC||!f.guarded||(f.moved_end&bit(f,slot)))return {};
                    f.moved_end|=bit(f,slot);
                }
                ++f.changes[slot-f.slots.data()];
                ++f.movement;
                return slot->type;
            }
            return {};
        }
        case ExprKind::Cast:{
            const auto& cast=static_cast<const CastExpr&>(*e);
            if(cast.cast!=TokenKind::KW_STATIC_CAST||!extent(f,s.invocation_name(cast.type),nullptr)||
               expression(f,cast.operand,depth+1).kind!=Difference)return {};
            return {Extent};
        }
        case ExprKind::BracedInit:{
            const auto& list=static_cast<const BracedInitList&>(*e);
            if(!f.pair||list.elements.size!=2||list.designators||list.has_c_designators)return {};
            for(auto* x:list.elements)if(!exact(expression(f,x,depth+1),{Cursor}))return {};
            return {Pair};
        }
        default:return {};
        }
    }
    Shape reverse_predicate(Frame& f,const LambdaExpr& lambda) {
        if(!lambda.has_default||lambda.capture_default!=TokenKind::OP_AMP||!lambda.has_declarator||
           !lambda.captures.empty()||lambda.is_mutable||lambda.is_constexpr||lambda.is_consteval||
           lambda.has_noexcept||lambda.has_throw||lambda.explicit_template_parameter_count||
           lambda.trailing||lambda.attributes||lambda.constraints||!lambda.body||lambda.body->items.size!=1||
           !lambda.parameters||lambda.parameters->parameters.size!=2||lambda.parameters->ellipsis||
           lambda.parameters->has_defaults)return {};
        const Identifier* names[2]={};
        for(unsigned i=0;i<2;++i) {
            const auto* p=lambda.parameters->parameters[i];
            if(!p||p->default_argument||p->explicit_object||p->specifiers.size!=2||
               p->specifiers[0].kind!=DeclSpecKind::Keyword||p->specifiers[0].keyword!=TokenKind::KW_CONST||
               p->specifiers[1].kind!=DeclSpecKind::Keyword||p->specifiers[1].keyword!=TokenKind::KW_AUTO||
               !s.cast_reference_declarator(p->declarator,TokenKind::OP_AMP,false,false))return {};
            names[i]=p->declarator->name->last().identifier;
        }
        const auto* ret=lambda.body->items[0];
        if(!ret||ret->kind!=StmtKind::Return||!names[0]||!names[1]||names[0]==names[1])return {};
        const auto* v=static_cast<const ValueStmt*>(ret)->value;
        if(!v||v->kind!=ExprKind::Call)return {};
        const auto& c=static_cast<const CallExpr&>(*v);
        const auto* pred=local(f,c.callee);
        if(!pred||pred->name==names[0]||pred->name==names[1]||pred->type.kind!=Cursor||
           !pred->type.pos||c.arguments.size!=2||!s.iterator_id(c.arguments[0],names[1])||
           !s.iterator_id(c.arguments[1],names[0]))return {};
        return {Predicate};
    }
    bool declaration_statement(Frame& f,const Decl* decl) {
        if(!decl||decl->kind!=DeclKind::Simple||!s.step(decl->location))return false;
        const auto& d=static_cast<const SimpleDecl&>(*decl);
        if(d.decomposition||d.attributes||d.declarators.size!=1||d.specifiers.empty()||d.specifiers.size>2)return false;
        const auto& var=d.declarators[0];const auto* init=var.initializer;
        if(!s.iterator_name(var.declarator,false)||!init||init->kind!=InitializerKind::Assign||!init->expression||
           !init->arguments.empty()||init->array_copy||init->array_element||init->explicit_c_extension)return false;
        const auto* id=var.declarator->name->last().identifier;
        const auto* b=var.declared;
        if(!b||b->kind!=BindingKind::Variable||!b->declared_in||b->declared_in->kind!=ScopeKind::Block||
           b->name!=id||!b->entity||b->entity->kind!=EntityKind::Variable||b->entity->owner!=b->declared_in||
           b->entity->name!=id||f.find(id))return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(v->is_static||v->is_extern||v->is_thread_local||v->member||v->is_constexpr||v->alignment_request)return false;
        const bool constant=d.specifiers.size==2;
        if(constant&&(d.specifiers[0].kind!=DeclSpecKind::Keyword||d.specifiers[0].keyword!=TokenKind::KW_CONST))return false;
        const auto& spec=d.specifiers[constant?1:0];
        if(spec.kind==DeclSpecKind::Keyword&&spec.keyword==TokenKind::KW_AUTO&&!constant&&
           init->expression->kind==ExprKind::Lambda)
            return f.bind(id,reverse_predicate(f,*static_cast<const LambdaExpr*>(init->expression)),true);
        const auto* actual=b->type;
        if(!actual||actual->cv!=(constant?kConst:0)||!s.same_type(actual,v->type))return false;
        const auto init_shape=expression(f,init->expression,0);
        if(!init_shape.actual())return false;
        Shape part;
        if(spec.kind==DeclSpecKind::Name&&spec.name&&spec.name->qualified()&&spec.name->typename_keyword)
            part=projection(f,spec.name,actual->unqualified);
        else part=shape(f,d.specifiers,constant?1:0,var.declarator,actual->unqualified);
        if(!exact(part,init_shape)&&!(part.count()&&init_shape.count()))return false;
        return f.bind(id,part,constant);
    }
    bool statement_expression(Frame& f,const Expr* e) {
        if(!e)return false;
        if(e->kind==ExprKind::Call)return expression(f,e,0).kind==Void;
        if(e->kind==ExprKind::Unary) {
            const auto& u=static_cast<const UnaryExpr&>(*e);
            return (u.op==TokenKind::OP_INC||u.op==TokenKind::OP_DEC)&&expression(f,e,0).actual();
        }
        if(e->kind==ExprKind::Binary) {
            const auto& both=static_cast<const BinaryExpr&>(*e);
            if(both.op!=TokenKind::OP_COMMA||!both.left||!both.right||
               both.left->kind!=ExprKind::Unary||both.right->kind!=ExprKind::Unary)return false;
            const auto& a=static_cast<const UnaryExpr&>(*both.left);
            const auto& b=static_cast<const UnaryExpr&>(*both.right);
            return a.op==TokenKind::OP_INC&&b.op==a.op&&local(f,a.operand)!=local(f,b.operand)&&
                expression(f,both.left,0).actual()&&expression(f,both.right,0).actual();
        }
        if(e->kind!=ExprKind::Assign)return false;
        const auto& x=static_cast<const BinaryExpr&>(*e);
        const auto r=expression(f,x.right,0);
        if(!r.actual()||x.alternative)return false;
        const auto* slot=local(f,x.left);
        if(slot) {
            if(!writable(slot)||end_parameter(f,slot)||(slot==local(f,x.right)&&x.op==TokenKind::OP_ASS))return false;
            ++f.changes[slot-f.slots.data()];
            if(x.op==TokenKind::OP_ASS)return exact(slot->type,r)||(slot->type.count()&&r.count());
            if(!slot->type.count()||!r.count()||(x.op!=TokenKind::OP_PLUSASS&&x.op!=TokenKind::OP_MINUSASS))return false;
            ++f.movement;
            return true;
        }
        const auto* u=x.left&&x.left->kind==ExprKind::Unary?static_cast<const UnaryExpr*>(x.left):nullptr;
        if(x.op!=TokenKind::OP_ASS||!u||u->op!=TokenKind::OP_STAR||u->alternative||
           !element(f,local(f,u->operand))||(!place(r)&&r.kind!=Boolean))return false;
        return true;
    }
    bool returned(Frame& f,const Expr* e) {
        if(!e)return f.result.kind==Void;
        const auto value=expression(f,e,0);
        if(!value.actual())return false;
        return exact(value,f.result);
    }
    bool statement(Frame& f,const Stmt* stmt,unsigned depth,unsigned loop) {
        if(!stmt||depth>24||!s.step(stmt->location))return false;
        const auto start=f.slots.size();
        switch(stmt->kind) {
        case StmtKind::Compound:{
            const auto& block=static_cast<const CompoundStmt&>(*stmt);
            if(block.selection_init||block.items.empty()||block.items.size>32)return false;
            for(auto* item:block.items)if(!statement(f,item,depth+1,loop))return false;
            f.slots.resize(start);
            return true;
        }
        case StmtKind::Return:
            ++f.exits;
            return returned(f,static_cast<const ValueStmt*>(stmt)->value);
        case StmtKind::Expression:{
            const auto& st=static_cast<const ExpressionStmt&>(*stmt);
            return !st.contract_assertion&&statement_expression(f,st.expression);
        }
        case StmtKind::Declaration:
            return declaration_statement(f,static_cast<const DeclarationStmt*>(stmt)->declaration);
        case StmtKind::Break:{
            const auto& br=static_cast<const JumpStmt&>(*stmt);
            return loop&&!br.label&&!br.target;
        }
        case StmtKind::If:{
            const auto& branch=static_cast<const IfStmt&>(*stmt);
            if(branch.is_constexpr||branch.consteval_kind!=IfStmt::Consteval::None||branch.condition.declaration||
               !test(expression(f,branch.condition.expression,0)))return false;
            const auto old=f.guarded;
            const auto moved=f.moved_end;
            if(controls(f,branch.condition.expression,0))f.guarded=true;
            if(!statement(f,branch.then_branch,depth+1,loop))return false;
            f.slots.resize(start);
            f.moved_end=moved;
            if(branch.else_branch&&!statement(f,branch.else_branch,depth+1,loop))return false;
            f.slots.resize(start);
            f.moved_end=moved;
            if(branch.then_branch->kind!=StmtKind::Return)f.guarded=old;
            return true;
        }
        case StmtKind::For:case StmtKind::While:{
            const Condition* condition;
            const Stmt* body;
            const Expr* next=nullptr;
            if(stmt->kind==StmtKind::For) {
                const auto& l=static_cast<const ForStmt&>(*stmt);
                if(l.init_expression||(l.init_declaration&&!declaration_statement(f,l.init_declaration)))return false;
                condition=l.condition;body=l.body;next=l.iteration;
            }else{
                const auto& l=static_cast<const ConditionalLoopStmt&>(*stmt);
                condition=&l.condition;body=l.body;
            }
            ++f.loops;
            if(!condition||condition->declaration||!condition->expression||
               condition->expression->kind!=ExprKind::Binary)return false;
            const auto& gate=static_cast<const BinaryExpr&>(*condition->expression);
            if(gate.op!=TokenKind::OP_NE&&gate.op!=TokenKind::OP_LT&&gate.op!=TokenKind::OP_GT&&
               (gate.op!=TokenKind::OP_LAND||!s.iterator_binary(gate.left,TokenKind::OP_NE)||
                !s.iterator_binary(gate.right,TokenKind::OP_NE)))return false;
            const auto mask=controls(f,condition->expression,0);
            const auto previous=f.changes_to(mask);
            const auto guarded=f.guarded;
            const auto moved=f.moved_end;
            if(!mask||!test(expression(f,condition->expression,0)))return false;
            f.guarded=true;
            if(!statement(f,body,depth+1,loop+1)||(next&&!statement_expression(f,next))||
               f.changes_to(mask)<=previous)return false;
            f.guarded=guarded;
            f.moved_end=moved;
            f.slots.resize(start);
            return true;
        }
        default:return false;
        }
    }
    bool check_body(Frame& f,const CompoundStmt* root) {
        const auto& items=root->items;
        if(items.empty()||!items[items.size-1])return false;
        if(f.result.kind==Constant)return select(f,items);
        const auto first=f.slots[0].type;
        if(first.kind==Pointer||first.kind==PointerRef)return pointer_operation(f,items);
        if(!exact(first,{Cursor})&&!exact(first,{Mutable}))return false;
        if(first.kind==Mutable&&f.slots[1].type.kind==Mutable)return exchange(f,items);
        if(first.kind==Mutable&&(f.count!=2||f.slots[1].type.kind!=Extent||f.result.kind!=Void))return false;
        for(unsigned i=1;i<f.count;++i)
            if(f.slots[i].type.kind==Pointer||f.slots[i].type.kind==PointerRef)return false;
        if(f.result.kind!=Void&&items[items.size-1]->kind!=StmtKind::Return)return false;
        if(!statement(f,root,0,0)||(!f.loops&&!f.calls))return false;
        return f.calls||f.movement;
    }
    // Only a consumed scalar initializer can project a reference result.
    // A constexpr call can be odr-used during evaluation. Reconcile the
    // exact demand and cache entity once. This does not authorize any
    // runtime call or emitted definition, including another use of this key.
    std::unordered_set<const FunctionEntity*> projected_;
    bool sequence(const Expr* e,const Type* t,ConversionForm mode,bool temp=false,bool read=false) {
        const auto* c=e&&e->facts?e->facts->conversion:nullptr;
        return c&&c->form==mode&&c->rank==ConversionRank::Exact&&c->temporary==temp&&
            c->first==(read?LvalueTransform::LvalueToRvalue:LvalueTransform::None)&&
            c->second==ValueConversion::None&&!c->ambiguous&&!c->qualification&&!c->constructor&&!c->argument&&
            !c->after&&!c->rvalue_reference&&!c->function_lvalue&&!c->implicit_object&&!c->initializer_list&&
            !c->array_list&&c->c_array_extension==CArrayPointerExtension::None&&(read?s.value_identity(c->target,t):s.same_type(c->target,t))&&
            s.same_type(c->result,mode==ConversionForm::Reference?t->element:t);
    }
    bool literal(const Expr* e,const Type* ref) {
        if(!e||e->kind!=ExprKind::Literal||!e->facts||e->facts->entity||e->facts->category!=ValueCategory::PRValue||
           (e->facts->flags&~kNullLiteral)||!s.same_type(e->facts->type,ref->element->unqualified)||
           !sequence(e,ref,ConversionForm::Reference,true)||!s.scalar_constant(e->facts->type,e->facts->value))return false;
        const auto& v=static_cast<const LiteralExpr&>(*e);
        return !v.floating&&!v.imaginary&&!v.bit_int&&!v.has_string_value&&
            e->facts->value<=(Source::uint32(e->facts->type)?UINT32_MAX:INT32_MAX);
    }
    static bool dependent_flags(const Expr* e) {
        return e&&e->facts&&!(e->facts->flags&~(kDependentUse|kValueDependentUse));
    }
    bool bound(const Expr* e,const Binding* b,const Type* referred,bool read) {
        return dependent_flags(e)&&e->kind==ExprKind::Id&&e->facts->entity==b->entity&&!e->adl_only&&s.unqualified_id(e,b->name)&&
            e->facts->category==ValueCategory::LValue&&s.same_type(e->facts->type,referred)&&
            (read?sequence(e,referred->unqualified,ConversionForm::Standard,false,true):!e->facts->conversion);
    }
    bool source_projection(const FunctionEntity* f,const Type* ref,uint64_t a,uint64_t b,uint64_t value) {
        const auto* x=f->scope->bindings;
        const auto* y=x?x->next:nullptr;
        // Clones retain the pattern's dependent-name lookup flags.
        // Match concrete signature, binding identity and cloned uses.
        const auto* parameters=f->primary->scope->bindings;
        if(!x||!y||y->next||!x->name||!y->name||x->name==y->name||
           !parameters||!parameters->next||parameters->name!=x->name||parameters->next->name!=y->name||
           !s.exchange_parameter(f->scope,x,x->name,ref)||!s.exchange_parameter(f->scope,y,y->name,ref))return false;
        const auto& items=f->body->body->items;
        if(items.size!=1||!items[0]||items[0]->kind!=StmtKind::Return)return false;
        const auto* v=static_cast<const ValueStmt*>(items[0])->value;
        const auto* t=ref->element;
        if(!dependent_flags(v)||v->kind!=ExprKind::Conditional||v->facts->category!=ValueCategory::LValue||
           v->facts->entity||!s.same_type(v->facts->type,t)||!sequence(v,ref,ConversionForm::Reference))return false;
        const auto& q=static_cast<const ConditionalExpr&>(*v);
        const auto* cmp=s.expected_binary(q.condition,TokenKind::OP_LT);
        if(!bound(q.then_expr,y,t,false)||!bound(q.else_expr,x,t,false)||!cmp||cmp->alternative||!dependent_flags(cmp)||
           cmp->facts->entity||cmp->facts->category!=ValueCategory::PRValue||
           !fundamental(cmp->facts->type,FundamentalType::Bool)||!sequence(cmp,cmp->facts->type,ConversionForm::Standard))return false;
        const bool ascending=bound(cmp->left,x,t,true)&&bound(cmp->right,y,t,true);
        if(!ascending&&!(bound(cmp->left,y,t,true)&&bound(cmp->right,x,t,true)))return false;
        return value==((ascending?a<b:b<a)?b:a);
    }
private:
    // A cursor return alone says nothing about whether dereferencing it is
    // valid. Witness the first candidate and every update before admitting
    // a descriptor reduction. These sets describe primaries only.
    using Witnesses=std::unordered_set<const FunctionEntity*>;
    Witnesses nonempty_,searches_,reductions_;
    static const Expr* unary(const Expr* e,TokenKind op) {
        if(!e||e->kind!=ExprKind::Unary||e->facts)return nullptr;
        const auto& u=static_cast<const UnaryExpr&>(*e);
        return u.op==op&&!u.alternative?u.operand:nullptr;
    }
    static const CallExpr* invoke(const Expr* e,unsigned n) {
        return e&&e->kind==ExprKind::Call&&!e->facts&&static_cast<const CallExpr*>(e)->arguments.size==n?
            static_cast<const CallExpr*>(e):nullptr;
    }
    bool compare_ids(const Expr* e,TokenKind op,const Identifier* x,const Identifier* y,bool advance=false) {
        const auto* cmp=s.iterator_binary(e,op);
        return cmp&&s.iterator_id(advance?unary(cmp->left,TokenKind::OP_INC):cmp->left,x)&&
            s.iterator_id(cmp->right,y);
    }
    bool range_test(const Expr* e,const Identifier* pred,const Identifier* x,const Identifier* y) {
        const auto* c=invoke(e,2);
        return c&&s.iterator_id(c->callee,pred)&&
            s.iterator_id(unary(c->arguments[0],TokenKind::OP_STAR),x)&&
            s.iterator_id(unary(c->arguments[1],TokenKind::OP_STAR),y);
    }
    bool witnessed(const FunctionEntity* from,const CallExpr* c,const Witnesses& set,bool same) {
        const auto* n=direct(c->callee);
        if(!n||!n->qualified()||(same&&from->name!=n->last().identifier))return false;
        const auto* owner=qualified(make_frame(from),n,1);
        if(!owner||owner!=from->owner)return false;
        const auto* e=s.graph_.names.find(owner,n->last().identifier);
        bool found=false;
        for(auto* node=e?e->functions:nullptr;node;node=node->next) {
            if(!s.step(c->location))return false;
            const auto* b=node->binding;
            const auto* t=s.function(b);
            if(!t||t->name!=n->last().identifier||!t->definition_location||!t->type||
               t->type->kind!=TypeKind::Function||t->type->variadic||t->default_arguments||
               b->invisible||b->hidden)return false;
            // Source locations can be in different files. Definition
            // order and visibility use the binding's declaration ordinal.
            if(!b->ordinal||!from->definition_ordinal||!t->definition_ordinal)return false;
            if(b->ordinal>from->definition_ordinal||t->type->param_count!=c->arguments.size)continue;
            if(t->definition_ordinal>from->definition_ordinal)return false;
            // An imported scalar overload taking two const references
            // cannot deduce the same type for a list and a predicate.
            if(!set.contains(t)) {
                auto it=primaries_.find(t);
                if(&set!=&reductions_||it==primaries_.end()||it->second.kind!=Constant||
                   !s.same_type(t->type->params[0],t->type->params[1]))return false;
                continue;
            }
            if(found||!primaries_.contains(t))return false;
            found=true;
        }
        return found;
    }
    bool known_predicate(const FunctionEntity* from,const Expr* e,TokenKind operation) {
        if(!e||e->kind!=ExprKind::FunctionalCast||e->facts)return false;
        const auto& cast=static_cast<const FunctionalCastExpr&>(*e);
        if(cast.compound_type||cast.compound_storage||cast.aggregate||!cast.arguments.empty()||
           !empty_list(cast.braced)||cast.type.size!=1||cast.type[0].kind!=DeclSpecKind::Name)return false;
        const auto* n=cast.type[0].name;
        if(!Source::plain_name(n)||!n->qualified()||n->typename_keyword)return false;
        const auto* owner=qualified(make_frame(from),n,1);
        if(!owner)return false;
        const auto* entry=s.graph_.names.find(owner,n->last().identifier);
        const auto* tag=entry&&entry->type==entry->tag&&!entry->value?entry->tag:nullptr;
        if(!tag||tag->introduced_by_using||tag->declared_in!=owner||!tag->entity||
           tag->entity->kind!=EntityKind::Class)return false;
        const auto it=predicates_.find(static_cast<const ClassEntity*>(tag->entity));
        return it!=predicates_.end()&&it->second==operation;
    }
    bool nonempty(const Frame& f,const CompoundItems& items) {
        if(f.count!=3||f.head->count!=2||!exact(f.result,{Cursor})||f.slots.size()!=3||
           !exact(f.slots[0].type,{Cursor})||!exact(f.slots[1].type,{Cursor})||
           !exact(f.slots[2].type,{Cursor,1}))return false;
        const auto* a=f.slots[0].name;const auto* z=f.slots[1].name;const auto* cmp=f.slots[2].name;
        // The whole body has passed check_body, including local variable
        // storage and the capture and parameter rules of reverse_predicate.
        if(items.size!=2&&items.size!=4)return false;
        const auto* local=static_cast<const SimpleDecl*>(s.iterator_declaration(items[items.size==2?0:1],DeclKind::Simple));
        if(!local||local->declarators.size!=1)return false;
        const auto& var=local->declarators[0];
        if(!var.declared||!var.initializer||!var.initializer->expression)return false;
        const auto* name=var.declared->name;
        const auto* init=var.initializer->expression;
        if(items.size==2) {
            const auto* call=invoke(s.inert_return(items[1]),3);
            if(!call||init->kind!=ExprKind::Lambda||!s.iterator_id(call->arguments[0],a)||
               !s.iterator_id(call->arguments[1],z)||!s.iterator_id(call->arguments[2],name))return false;
            const auto& lambda=static_cast<const LambdaExpr&>(*init);
            if(!lambda.body||lambda.body->items.size!=1)return false;
            const auto* test=invoke(s.inert_return(lambda.body->items[0]),2);
            return test&&s.iterator_id(test->callee,cmp)&&witnessed(f.fn,call,nonempty_,false);
        }
        const auto* guard=s.inert_branch(items[0]);
        const auto* loop=items[2]&&items[2]->kind==StmtKind::While?static_cast<const ConditionalLoopStmt*>(items[2]):nullptr;
        const auto* inner=loop?s.inert_branch(loop->body):nullptr;
        const auto* set=inner?s.iterator_binary(s.iterator_statement(inner->then_branch),TokenKind::OP_ASS,ExprKind::Assign):nullptr;
        return guard&&compare_ids(guard->condition.expression,TokenKind::OP_EQ,a,z)&&
            s.iterator_id(s.inert_return(guard->then_branch),z)&&s.iterator_id(init,a)&&
            set&&compare_ids(loop->condition.expression,TokenKind::OP_NE,a,z,true)&&
            range_test(inner->condition.expression,cmp,name,a)&&s.iterator_id(set->left,name)&&
            s.iterator_id(set->right,a)&&s.iterator_id(s.inert_return(items[3]),name);
    }
    const Binding* cursor_copy(const Stmt* stmt,const Frame& f,const Identifier* source) {
        const auto* d=static_cast<const SimpleDecl*>(s.iterator_declaration(stmt,DeclKind::Simple));
        if(!d||d->attributes||d->decomposition||d->declarators.size!=1||d->specifiers.size!=1||
           d->specifiers[0].kind!=DeclSpecKind::Keyword||d->specifiers[0].keyword!=TokenKind::KW_AUTO||
           d->specifiers[0].operand)return nullptr;
        const auto& var=d->declarators[0];
        const auto* b=var.declared;
        const auto* v=b&&b->entity&&b->entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(b->entity):nullptr;
        const auto* init=var.initializer;
        if(!v||!v->owner||v->owner->kind!=ScopeKind::Block||v->owner->directives||
           v->member||v->is_extern||v->is_static||v->is_constexpr||v->is_thread_local||v->alignment_request||
           v->constructor||v->c_scope_cleanup||v->structured_binding||b->name!=v->name||f.find(b->name)||
           b->kind!=BindingKind::Variable||b->declared_in!=v->owner||!b->dependent||b->type!=v->type||
           !s.iterator_name(var.declarator,false)||var.declarator->name->last().identifier!=b->name||
           !init||init->kind!=InitializerKind::Assign||!init->arguments.empty()||init->explicit_c_extension||
           init->array_copy||init->array_element||!s.iterator_id(init->expression,source))return nullptr;
        return b;
    }
    static const CompoundStmt* loop_body(const ForStmt* loop,unsigned length) {
        if(!loop||loop->init_declaration||loop->init_expression||!loop->body||
           loop->body->kind!=StmtKind::Compound)return nullptr;
        const auto* body=static_cast<const CompoundStmt*>(loop->body);
        return !body->selection_init&&body->items.size==length?body:nullptr;
    }
    static const ForStmt* loop_at(const Stmt* stmt) {
        return stmt&&stmt->kind==StmtKind::For?static_cast<const ForStmt*>(stmt):nullptr;
    }
    // The nested loop has no condition. Prove that both copies are tested
    // before each dereference and advanced on the sole back edge. A failed
    // predicate retries at the next starting position, never after it.
    bool search(const Frame& f,const CompoundStmt* root) {
        if((f.count!=5&&f.count!=4)||f.head->count!=f.count-2||f.slots.size()!=f.count||
           !exact(f.result,{Cursor})||root->selection_init||f.default_compare)return false;
        for(unsigned i=0;i<f.count;++i)if(!exact(f.slots[i].type,{Cursor,i/2}))return false;
        const auto& items=root->items;
        if(f.count==4) {
            const auto* c=items.size==1?invoke(s.inert_return(items[0]),5):nullptr;
            if(!c||!witnessed(f.fn,c,searches_,true)||
               !known_predicate(f.fn,c->arguments[4],TokenKind::OP_EQ))return false;
            for(unsigned i=0;i<4;++i)if(!s.iterator_id(c->arguments[i],f.slots[i].name))return false;
            return true;
        }
        if(items.size!=3)return false;
        const auto* a=f.slots[0].name;const auto* z=f.slots[1].name;
        const auto* p=f.slots[2].name;const auto* q=f.slots[3].name;
        const auto* guard=s.inert_branch(items[0]);
        const auto* outer=loop_at(items[1]);
        const auto* trial=loop_body(outer,3);
        if(!guard||!compare_ids(guard->condition.expression,TokenKind::OP_EQ,p,q)||
           !s.iterator_id(s.inert_return(guard->then_branch),a)||!s.iterator_id(s.inert_return(items[2]),z)||
           !trial||!outer->condition||outer->condition->declaration||
           !compare_ids(outer->condition->expression,TokenKind::OP_NE,a,z)||
           !s.iterator_id(unary(outer->iteration,TokenKind::OP_INC),a))return false;
        const auto* pos=cursor_copy(trial->items[0],f,a);
        const auto* pattern=cursor_copy(trial->items[1],f,p);
        const auto* inner=loop_at(trial->items[2]);
        const auto* body=loop_body(inner,4);
        if(!pos||!pattern||pos->name==pattern->name||pos->declared_in!=pattern->declared_in||
           pos->next!=pattern||pattern->next||!body||inner->condition||inner->iteration)return false;
        const auto* exhausted=s.inert_branch(body->items[0]);
        const auto* unequal=s.inert_branch(body->items[1]);
        const auto* done=s.inert_branch(body->items[2]);
        const auto* leave=unequal&&unequal->then_branch->kind==StmtKind::Break?
            static_cast<const JumpStmt*>(unequal->then_branch):nullptr;
        if(!exhausted||!leave||leave->label||leave->target||!done||
           !compare_ids(exhausted->condition.expression,TokenKind::OP_EQ,pos->name,z)||
           !s.iterator_id(s.inert_return(exhausted->then_branch),z)||
           !range_test(unary(unequal->condition.expression,TokenKind::OP_LNOT),f.slots[4].name,pos->name,pattern->name)||
           !compare_ids(done->condition.expression,TokenKind::OP_EQ,pattern->name,q,true)||
           !s.iterator_id(s.inert_return(done->then_branch),a)||!s.iterator_increment(body->items[3],pos->name,true))
            return false;
        return searches_.insert(f.fn).second;
    }
public:
    bool register_view(const FunctionEntity* f) {
        // No result shape is available to the range dispatcher. These
        // declarations are audited, never treated as range call targets.
        return primaries_.emplace(f,Shape{}).second;
    }
    bool extremum(const FunctionEntity* f,const CallExpr* call) {
        return call&&call->arguments.size==3&&witnessed(f,call,nonempty_,false)&&reductions_.insert(f).second;
    }
    bool default_extremum(const FunctionEntity* f,const CallExpr* call) {
        return call&&call->arguments.size==2&&witnessed(f,call,reductions_,true)&&
            known_predicate(f,call->arguments[1],TokenKind::OP_LT);
    }
    bool active() const {return !primaries_.empty();}
    bool selected(const Entity* e) const {
        if(!e||e->kind!=EntityKind::Function)return false;
        const auto* f=static_cast<const FunctionEntity*>(e);
        return primaries_.contains(f)||primaries_.contains(f->primary)||primaries_.contains(PatternOf(f));
    }
    std::unordered_set<const FunctionEntity*> matched_;
    bool consume_projection(const DemandList* node) {
        const auto* f=node->function;
        return node->call&&projected_.contains(f)&&node==f->demand_node&&matched_.erase(f)&&projected_.erase(f);
    }
    bool complete() const {return projected_.empty()&&matched_.empty();}
    bool specialization(const SpecializationKey& key,const Entity* e) {
        if(!selected(key.primary)&&!selected(e))return true;
        if(!e||e->kind!=EntityKind::Function||key.count!=1||!key.arguments)return false;
        const auto* f=static_cast<const FunctionEntity*>(e);
        return projected_.contains(f)&&key.primary==f->primary&&s.same_type(key.arguments[0],ArgumentsOf(f)[0])&&matched_.insert(f).second;
    }
    bool constant_selection(const CallExpr& c,const FunctionEntity* f,const sema::Constant& init) {
        const auto* p=f?f->primary:nullptr;
        const auto pos=primaries_.find(p);
        if(!s.function_||s.function_->inline_member||!p||pos==primaries_.end()||pos->second.kind!=Constant||p->type->param_count!=2||
           HeadOf(p)->count!=1||!s.step(c.location))return false;
        if(!f->demand_node||!f->demand_node->call||f->demand_node->function!=f||!f->instantiated||f->templated||f->member||!f->defined||!f->is_constexpr||f->is_consteval||
           f->owner!=p->owner||f->name!=p->name||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->constraint_predicate||PatternOf(f)||f->default_arguments||f->contracts||
           !f->definition_demanded||f->instantiation!=FactState::Done||f->unanalyzed_body||f->used||
           !f->scope||f->scope->kind!=ScopeKind::Function||f->scope->entity!=f||
           !f->body||!f->body->body||f->body->try_block||f->body->ctor_initializer||f->body->reserved_call||
           f->body==p->body||f->body->body==p->body->body||f->demands||f->last_demand||
           !f->type||!f->type->canonical||f->type->canonical->kind!=TypeKind::Function||
           !s.explicit_abi_supported(f)||!s.concrete_arguments(f,c.location))return false;
        const auto* type=ArgumentsOf(f)[0];
        const auto* fn=f->type->canonical;
        const auto* ref=fn->element;
        if(type->cv||!(Source::int32(type)||Source::uint32(type))||fn->param_count!=2||fn->variadic||
           !fn->params||!ref||ref->kind!=TypeKind::LValueReference||!ref->element||ref->element->cv!=kConst||
           !s.same_type(type,ref->element->unqualified)||!s.same_type(ref,fn->params[0])||!s.same_type(ref,fn->params[1]))return false;
        if(!c.facts||c.facts->flags!=kDirectCall||c.facts->category!=ValueCategory::LValue||
           !s.same_type(c.facts->type,ref->element)||!c.callee||c.callee->kind!=ExprKind::Id||
           !c.callee->facts||c.callee->facts->entity!=f||c.callee->facts->conversion||
           !s.same_type(c.callee->facts->type,fn)||!sequence(&c,type,ConversionForm::Standard,false,true)||
           !s.value_identity(init.type,type)||
           c.arguments.size!=2||!literal(c.arguments[0],ref)||!literal(c.arguments[1],ref))return false;
        if(!source_projection(f,ref,c.arguments[0]->facts->value,c.arguments[1]->facts->value,init.bits))return false;
        projected_.insert(f);
        ++s.out_.constant_call_checks;++s.out_.selected_call_checks;
        ++s.out_.template_call_checks;++s.out_.lookup_identity_checks;
        return true;
    }
};
}
