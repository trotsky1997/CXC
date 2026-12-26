// SPDX-License-Identifier: Apache-2.0
#include "native_strict_allocation_source.h"
#include "sema/semantic_graph.h"
#include "sema/semantic_unit.h"
#include "sema/function_records.h"
#include "sema/entity_records.h"
#include "sema/expression_facts.h"
#include "syntax/ast.h"
#include "preprocess/preprocessor.h"
#include "lex/identifier_table.h"
#include <string_view>

namespace sema {
namespace {
using namespace syntax;
bool same(const Type* a,const Type* b) {
    return a&&b&&a->canonical&&b->canonical&&a->canonical==b->canonical;
}
bool exact_fundamental(const Type* t,FundamentalType f) {
    return t&&t->kind==TypeKind::Fundamental&&!t->cv&&t->canonical&&
        t->canonical->canonical==t->canonical&&t->target==target_model::Target::Linux&&t->fundamental==f;
}
bool plain_pointer(const Type* t) {
    return t&&t->kind==TypeKind::Pointer&&!t->cv&&t->canonical&&
        t->canonical->canonical==t->canonical&&t->target==target_model::Target::Linux&&
        exact_fundamental(t->element,FundamentalType::Void);
}
bool plain_function(const SemanticGraph& graph,const FunctionEntity* f) {
    if(!f||!f->type||!f->type->canonical||f->type->canonical->kind!=TypeKind::Function||
       f->type->canonical->variadic||f->owner!=graph.global||f->member||f->templated||
       f->instantiated||f->deleted||!f->nothrow||f->noexcept_pending||
       !f->name||f->naked||f->noreturn||graph.asm_label(f)||
       f->builtin!=BuiltinFunction::None||graph.object_alias_index.find(f)!=PointerMap::kMissing)return false;
    const auto* attributes=graph.symbol_attributes(f);
    return !attributes||!attributes->weak;
}
bool allocation_boundary(const SemanticGraph& graph,const FunctionEntity* f,bool allocating) {
    if(!plain_function(graph,f)||!f->c_linkage||f->internal_linkage||f->defined)return false;
    const auto* t=f->type->canonical;
    if(t->param_count!=1)return false;
    return allocating ?
        plain_pointer(t->element)&&exact_fundamental(t->params[0],FundamentalType::UnsignedLongInt)&&
            FundamentalTypeSize(t->params[0]->fundamental,t->params[0]->target)==8 :
        exact_fundamental(t->element,FundamentalType::Void)&&plain_pointer(t->params[0]);
}
const Expr* bare(const Expr* e) {
    while(e&&e->kind==ExprKind::Paren)e=static_cast<const ParenExpr*>(e)->inner;
    return e;
}
bool converted(const Expr* e,const Type* target,LvalueTransform first,ValueConversion second) {
    if(!e||!e->facts)return false;
    const auto* c=e->facts->conversion;
    return c&&c->form==ConversionForm::Standard&&!c->constructor&&!c->qualification&&
        !c->ambiguous&&c->first==first&&c->second==second&&same(c->target,target)&&same(c->result,target);
}
bool literal(const Expr* e,FundamentalType type,std::uint64_t value) {
    e=bare(e);
    if(!e||e->kind!=ExprKind::Literal||!e->facts||e->facts->entity||
       e->facts->category!=ValueCategory::PRValue||
       !exact_fundamental(e->facts->type,type)||e->facts->value!=value)return false;
    const auto& l=static_cast<const LiteralExpr&>(*e);
    return !l.floating&&!l.imaginary&&!l.bit_int&&!l.has_string_value&&
        converted(e,e->facts->type,LvalueTransform::None,ValueConversion::None);
}
const CallExpr* direct(const Expr* e,const FunctionEntity* target) {
    e=bare(e);
    if(!e||e->kind!=ExprKind::Call||!e->facts||e->facts->entity!=target||
       !(e->facts->flags&kDirectCall)||e->facts->category!=ValueCategory::PRValue||
       !same(e->facts->type,target->type->canonical->element))return nullptr;
    const auto* call=static_cast<const CallExpr*>(e);
    const auto* callee=bare(call->callee);
    if(!callee||callee->kind!=ExprKind::Id||!callee->facts||
       callee->facts->entity!=target||!same(callee->facts->type,target->type)||
       callee->facts->conversion||call->arguments.size!=1)return nullptr;
    return call;
}
bool local_read(const Expr* e,const VariableEntity* local) {
    e=bare(e);
    return e&&e->kind==ExprKind::Id&&e->facts&&e->facts->entity==local&&
        e->facts->category==ValueCategory::LValue&&same(e->facts->type,local->type)&&
        converted(e,local->type,LvalueTransform::LvalueToRvalue,ValueConversion::None);
}
bool return_literal(const Stmt* s,std::uint64_t value) {
    return s&&s->kind==StmtKind::Return&&
        literal(static_cast<const ValueStmt*>(s)->value,FundamentalType::Int,value);
}
}

NativeAllocationRole classify_native_allocation_role(
    const SemanticGraph& graph,const Binding* b,const Declarator* decl,
    const SourcePositions& positions,const std::string& path,const std::string& text,
    std::uint64_t device,std::uint64_t inode)
{
    if(path.empty()||text.empty()||!b||b->kind!=BindingKind::Function||
       !b->entity||b->entity->kind!=EntityKind::Function||b->declared_in!=graph.global||
       b->introduced_by_using||b->dependent||b->invisible||!b->name)return NativeAllocationRole::none;
    const auto* f=static_cast<const FunctionEntity*>(b->entity);
    const std::string_view name(b->name->spelling,b->name->length);
    if(name!="malloc"&&name!="free")return NativeAllocationRole::none;
    const bool allocating=name=="malloc";
    if(!allocation_boundary(graph,f,allocating)||b->name!=f->name||!same(b->type,f->type))return NativeAllocationRole::none;
    const auto* entry=graph.names.find(graph.global,b->name);
    if(!entry||!entry->functions||entry->functions->next||entry->functions->binding!=b)return NativeAllocationRole::none;
    const auto* written=NameOfDeclarator(decl);
    if(!written||written->components.size!=1||written->qualified()||
       written->last().kind!=NameComponentKind::Identifier||written->last().identifier!=b->name)
        return NativeAllocationRole::none;
    WrittenIdentifierRange range;
    if(!positions.written_identifier_range(written->last().location,std::string(name),range)||
       range.file!=path||!range.physical_identity||range.device!=device||range.inode!=inode||range.begin_byte>text.size()||range.end_byte<range.begin_byte||
       range.end_byte>text.size()||range.end_byte-range.begin_byte!=name.size()||
       text.compare(range.begin_byte,name.size(),name.data(),name.size())!=0)return NativeAllocationRole::none;
    return allocating?NativeAllocationRole::allocate:NativeAllocationRole::release;
}

NativeAllocationSourceIdentity check_native_allocation_source(
    const SemanticGraph& graph,const FunctionEntity* f,const FunctionBody& body,
    const FunctionEntity* alloc,const FunctionEntity* free)
{
    if(!allocation_boundary(graph,alloc,true)||!allocation_boundary(graph,free,false)||alloc==free||
       !plain_function(graph,f)||!f->defined||f->body!=&body||!f->scope||
       f->type->canonical->param_count||!exact_fundamental(f->type->canonical->element,FundamentalType::Int)||
       body.ctor_initializer||body.try_block||!body.body||body.body->items.size!=4)return {};
    const auto& items=body.body->items;
    if(!items[0]||items[0]->kind!=StmtKind::Declaration)return {};
    const auto* d=static_cast<const DeclarationStmt*>(items[0])->declaration;
    if(!d||d->kind!=DeclKind::Simple)return {};
    const auto& simple=static_cast<const SimpleDecl&>(*d);
    if(simple.attributes||simple.decomposition||simple.declarators.size!=1)return {};
    const auto& written=simple.declarators[0];
    const auto* b=written.declared;
    if(!b||b->kind!=BindingKind::Variable||!b->entity||b->entity->kind!=EntityKind::Variable||
       !b->name||b->introduced_by_using||b->invisible||!b->declared_in||
       b->declared_in!=b->entity->owner||!plain_pointer(b->type)||!same(b->type,b->entity->type)||
       !written.initializer||written.initializer->kind!=InitializerKind::Assign)return {};
    const auto* local=static_cast<const VariableEntity*>(b->entity);
    if(local->is_static||local->is_extern||local->is_thread_local||local->member||local->is_constexpr||
       local->structured_binding||local->init_capture||local->alignment_request||
       local->name!=b->name||!local->owner||local->owner->kind!=ScopeKind::Block||
       local->owner->parent!=f->scope)return {};
    const auto* entry=graph.names.find(local->owner,b->name);
    if(!entry||entry->value!=b)return {};
    const auto* create=direct(written.initializer->expression,alloc);
    if(!create||!converted(create,local->type,LvalueTransform::None,ValueConversion::None))return {};
    const auto* count=bare(create->arguments[0]);
    if(!count||!count->facts||!count->facts->value||count->facts->value>64||
       !literal(count,FundamentalType::UnsignedLongInt,count->facts->value))return {};
    if(!items[1]||items[1]->kind!=StmtKind::If)return {};
    const auto& branch=static_cast<const IfStmt&>(*items[1]);
    const auto* test=bare(branch.condition.expression);
    if(branch.is_constexpr||branch.consteval_kind!=IfStmt::Consteval::None||branch.condition.declaration||
       branch.else_branch||!return_literal(branch.then_branch,0)||!test||test->kind!=ExprKind::Binary||
       !test->facts||!exact_fundamental(test->facts->type,FundamentalType::Bool)||
       !converted(test,test->facts->type,LvalueTransform::None,ValueConversion::None))return {};
    const auto& cmp=static_cast<const BinaryExpr&>(*test);
    const auto* nil=bare(cmp.right);
    if(cmp.op!=TokenKind::OP_EQ||!local_read(cmp.left,local)||!nil||nil->kind!=ExprKind::KeywordLiteral||
       static_cast<const KeywordLiteralExpr&>(*nil).keyword!=TokenKind::KW_NULLPTR||
       !nil->facts||!exact_fundamental(nil->facts->type,FundamentalType::NullptrT)||
       !converted(nil,local->type,LvalueTransform::None,ValueConversion::NullPointer))return {};
    if(!items[2]||items[2]->kind!=StmtKind::Expression)return {};
    const auto* release=direct(static_cast<const ExpressionStmt*>(items[2])->expression,free);
    if(!release||!local_read(release->arguments[0],local)||!return_literal(items[3],1))return {};
    return {f,alloc,free,local,count->facts->value};
}
}
