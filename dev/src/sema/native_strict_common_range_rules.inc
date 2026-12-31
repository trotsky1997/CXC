// SPDX-License-Identifier: Apache-2.0
// Only the declaration grammar of a pointer range. Expressions in a
// requires-clause must name their own local operand; a substituted call
// or a concept evaluation is a different proof obligation.
    static const RequiresExpr* endpoint_requires(const Expr* e,unsigned arguments,unsigned count) {
        if(!e||e->kind!=ExprKind::Requires||!e->facts||e->facts->flags!=kValueDependentUse||
           e->facts->category!=ValueCategory::PRValue||e->facts->conversion||e->facts->entity)return nullptr;
        const auto* r=static_cast<const RequiresExpr*>(e);
        if(!r->parameters||r->parameters->parameters.size!=arguments||r->parameters->has_defaults||
           r->parameters->ellipsis||r->requirements.size!=count||!r->parameter_packs.empty())return nullptr;
        for(const auto& q:r->requirements)
            if(q.kind!=RequirementKind::Simple||!q.expression||q.expression->facts||q.is_noexcept||
               q.return_constraint||q.type)return nullptr;
        return r;
    }
    static const Identifier* endpoint_subject(const RequiresExpr* r,const TemplateParameterEntity* p) {
        const auto* d=r?r->parameters->parameters[0]:nullptr;
        if(!d||d->explicit_object||d->default_argument||d->specifiers.size!=1||
           !view_named(d->specifiers[0],p->name)||
           !cast_reference_declarator(d->declarator,TokenKind::OP_AMP,false,false))return nullptr;
        const auto* name=d->declarator->name->last().identifier;
        return name!=p->name?name:nullptr;
    }
    static const Expr* endpoint_indirect(const Expr* e) {
        if(!e||e->facts||e->kind!=ExprKind::Unary)return nullptr;
        const auto* op=static_cast<const UnaryExpr*>(e);
        return op->op==TokenKind::OP_STAR&&!op->alternative?op->operand:nullptr;
    }
    bool endpoint_expr(const Expr* e,const ConceptEntity* c,const Identifier* arg,unsigned side) {
        const auto* a=endpoint_argument(e,c->parameters,c->head->ordinal,side);
        return access_.detail->entity->name!=arg&&iterator_id(a,arg);
    }
    bool endpoint_difference(const Expr* e,const ConceptEntity* c,const Identifier* arg) {
        const auto* op=iterator_binary(e,TokenKind::OP_MINUS);
        return op&&endpoint_expr(op->left,c,arg,1)&&endpoint_expr(op->right,c,arg,0);
    }
    bool endpoint_type_use(const TypeId* t,const AliasTemplateEntity* a,const TemplateParameterEntity* p) {
        return endpoint_component(invocation_name(t),a,p);
    }
    bool endpoint_sequence(const ConceptEntity* c) {
        const auto* object=iterator_binary(c->definition,TokenKind::OP_LAND);
        const auto* equal=object?iterator_binary(object->left,TokenKind::OP_LAND):nullptr;
        const auto* pointer=equal?iterator_binary(equal->left,TokenKind::OP_LAND):nullptr;
        const auto* r=pointer?endpoint_requires(pointer->left,1,4):nullptr;
        const auto* p=c->head->parameters[0];
        const auto* id=endpoint_subject(r,p);
        if(!id||!endpoint_expr(r->requirements[0].expression,c,id,0)||
           !endpoint_expr(r->requirements[1].expression,c,id,1)||
           !endpoint_expr(endpoint_indirect(r->requirements[2].expression),c,id,0)||
           !endpoint_difference(r->requirements[3].expression,c,id))return false;
        const auto* start=access_.projections[0];
        const auto* end=access_.projections[1];
        const auto* t=endpoint_type(object->right);
        if(!endpoint_type_use(endpoint_type(pointer->right),start,p)||
           !endpoint_type_use(endpoint_type(equal->right),start,p)||
           !endpoint_type_use(endpoint_type(equal->right,1),end,p)||
           !endpoint_type_use(endpoint_inner(t),start,p))return false;
        const auto* x=NativeStrictTemplateAudit::existing_alias(analyzer_,start,p->type);
        const auto* y=NativeStrictTemplateAudit::existing_alias(analyzer_,end,p->type);
        if(!same_type(x,start->type)||!same_type(y,end->type)||
           !access_check(pointer->right,p->owner,RangeTest::Pointer,x)||
           !access_check(equal->right,p->owner,RangeTest::Same,x,y))return false;
        const auto* element=access_strip(t,p->owner,x,RangeStrip::Pointer);
        return element&&access_check(object->right,p->owner,RangeTest::Object,element);
    }
    bool endpoint_reference(const Expr* e,const ConceptEntity* source,unsigned index) {
        const auto* c=access_.rules[index];
        if(!e||e->kind!=ExprKind::Concept||!e->facts||!c||e->facts->entity!=c||
           !same_type(e->facts->type,c->type)||e->facts->category!=ValueCategory::PRValue||
           e->facts->conversion||e->facts->flags!=kValueDependentUse)return false;
        const auto* n=static_cast<const IdExpr*>(e)->name;
        if(index?concept_id(e,source,1)!=c:
           !endpoint_qualified(n,source->parameters,c->owner,source->head->ordinal,1))return false;
        return sequence_id(n->last(),c,1)&&selector_written_type_arg(n->last().arguments[0],source->head->parameters[0]->name);
    }
    bool endpoint_borrow(const Expr* e,const TemplateParameterEntity* p,bool repeated=false) {
        const auto* either=iterator_binary(bare(e),TokenKind::OP_LOR);
        if(!either||!access_check(either->left,p->owner,RangeTest::Lvalue,p->type,nullptr,repeated))return false;
        const auto* t=endpoint_type(either->right);
        const auto* n=invocation_name(t);
        if(!n||!invoke_component(n->last(),1)||!selector_written_type_arg(n->last().arguments[0],p->name)||
           !selector_written_type_arg(expected_id(either->left)->last().arguments[0],p->name))return false;
        const auto* strip=access_strip(t,p->owner,p->type,RangeStrip::CvRef);
        return strip&&access_check(either->right,p->owner,RangeTest::Borrow,strip,nullptr,repeated);
    }
    const Identifier* endpoint_index(const ParameterDeclaration* d,const TemplateParameterEntity* p,unsigned i) {
        if(!d||d->explicit_object||d->default_argument||d->specifiers.size!=1||!iterator_name(d->declarator,false)||
           d->specifiers[0].kind!=DeclSpecKind::Name||!endpoint_component(d->specifiers[0].name,access_.types[i],p))
            return nullptr;
        const auto* id=d->declarator->name->last().identifier;
        return id!=p->name?id:nullptr;
    }
    bool endpoint_offsets(const Expr* e,const TemplateParameterEntity* p,bool random) {
        const auto* r=random?endpoint_requires(e,2,3):endpoint_requires(e,1,1);
        if(!r)return false;
        const auto* it=endpoint_index(r->parameters->parameters[0],p,0);
        if(!it)return false;
        const auto* x=r->requirements[0].expression;
        if(!random) {
            const auto* op=x->kind==ExprKind::Unary?static_cast<const UnaryExpr*>(x):nullptr;
            return op&&op->op==TokenKind::OP_DEC&&!op->alternative&&iterator_id(op->operand,it);
        }
        const auto* n=endpoint_index(r->parameters->parameters[1],p,4);
        const auto* add=iterator_binary(x,TokenKind::OP_PLUS);
        const auto* sub=iterator_binary(r->requirements[1].expression,TokenKind::OP_MINUS);
        const auto* last=r->requirements[2].expression;
        const auto* at=last->kind==ExprKind::Subscript?static_cast<const SubscriptExpr*>(last):nullptr;
        return n&&n!=it&&it!=access_.types[4]->name&&add&&sub&&at&&!at->extended_subscript&&
            at->multi_arguments.empty()&&iterator_id(add->left,it)&&iterator_id(add->right,n)&&
            iterator_id(sub->left,it)&&iterator_id(sub->right,n)&&iterator_id(at->base,it)&&iterator_id(at->index,n);
    }
    bool endpoint_predicate(const ConceptEntity* c,unsigned index) {
        if(index==0)return endpoint_sequence(c);
        if(index==1)return endpoint_reference(c->definition,c,0);
        if(index==9||index==10)return access_member_rule(c,index==10);
        if(index==11)return access_contiguous(c);
        const auto* both=iterator_binary(c->definition,TokenKind::OP_LAND);
        const auto* p=c->head->parameters[0];
        const unsigned previous[]={0,0,1,1,1,4,5,6,1};
        if(!both||index>8||!endpoint_reference(both->left,c,previous[index]))return false;
        const auto* e=both->right;
        switch(index) {
        case 2:return endpoint_borrow(e,p);
        case 3:return endpoint_type_use(endpoint_type(e),access_.types[0],p)&&
                      endpoint_type_use(endpoint_type(e,1),access_.types[1],p)&&
                      access_check(e,p->owner,RangeTest::Same,access_.placeholders[0],access_.placeholders[1]);
        case 4:return endpoint_type_use(endpoint_type(e),access_.types[2],p)&&
                      access_check(e,p->owner,RangeTest::Lvalue,access_.placeholders[2]);
        case 5:return endpoint_reference(e,c,3);
        case 6:case 7:return endpoint_offsets(e,p,index==7);
        case 8:{
            const auto* r=endpoint_requires(e,1,1);
            const auto* id=endpoint_subject(r,p);
            return id&&endpoint_difference(r->requirements[0].expression,c,id);
        }
        default:return false;
        }
    }
    bool access_concept(const TemplateDecl& t,const Scope* owner) {
        unsigned index;
        const auto phase=access_.phase;
        if(phase==6)index=0;
        else if(phase==10||phase==11)index=phase-9;
        else if(phase>=17&&phase<=22)index=phase-14;
        else if(phase==25||phase==27)index=phase==25?9:10;
        else if(phase==33)index=11;
        else return false;
        if(owner!=(!index||index==9||index==10?access_.detail:access_.owner)||TemplateConstraint(t))return false;
        const auto& d=static_cast<const ConceptDecl&>(*t.declaration);
        const auto* c=local_concept(owner,d.name);
        if(!c||c->definition!=d.constraint||c->location!=d.location||!step(d.location)||
           !probe_head(t,c->head,c->parameters,owner)||!isolated_at(owner,c->head->ordinal))return false;
        if(!endpoint_predicate(c,index))return false;
        access_.rules[index]=c;
        ++access_.phase;
        ++out_.lookup_identity_checks;
        return concepts_.identities.insert(c).second;
    }
