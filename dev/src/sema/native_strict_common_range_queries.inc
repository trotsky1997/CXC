// SPDX-License-Identifier: Apache-2.0
// The operand of each member query has to agree with its requires
// expression and the analyzer's existing type, including lexical scope.
    const Expr* access_query_operand(const TypeId* t,const ConceptEntity* c,const Type*& value) {
        if(!t||t->specifiers.size!=1||t->specifiers[0].kind!=DeclSpecKind::Decltype)return nullptr;
        const auto* operand=t->specifiers[0].operand;
        value=NativeStrictTemplateAudit::existing_operand(analyzer_,operand,c->parameters,budget_);
        const Scope* scope=nullptr;
        if(!value||!operand||endpoint_decltype(value,t,scope)!=operand||scope!=c->parameters)return nullptr;
        return operand;
    }
    bool access_member_operand(const TypeId* t,const ConceptEntity* c,const Identifier* member,const Type*& value,
                               bool primary) {
        if(!t||t->specifiers.size!=1||!selector_empty_declarator(t->declarator)||
           t->specifiers[0].kind!=DeclSpecKind::Decltype)return false;
        const auto* e=primary?access_query_operand(t,c,value):t->specifiers[0].operand;
        const auto* call=loan_call(e,0);
        const auto* m=call?call->callee:nullptr;
        if(!m||m->kind!=ExprKind::Member||m->facts)return false;
        const auto& x=static_cast<const MemberExpr&>(*m);
        return x.op==TokenKind::OP_DOT&&expected_param_name(x.member,member)&&
            endpoint_ref(endpoint_operand(x.base,c->parameters,c->head->ordinal),c->head->parameters[0]->name);
    }
    bool access_member_rule(const ConceptEntity* c,bool data) {
        const auto* member=data?loan_.data:loan_.length;
        const auto* both=iterator_binary(c->definition,TokenKind::OP_LAND);
        const auto* check=both?iterator_binary(both->left,TokenKind::OP_LAND):nullptr;
        const auto* r=check?endpoint_requires(check->left,1,1):nullptr;
        const auto* id=endpoint_subject(r,c->head->parameters[0]);
        const Type* type=nullptr;
        if(!id||!member||!loan_read(r->requirements[0].expression,id,member)||
           !access_member_operand(endpoint_type(check->right),c,member,type,true)||
           !access_check(check->right,c->parameters,data?RangeTest::Pointer:RangeTest::Integral,type))return false;
        const auto* tail=data?both->right:record_negated(both->right);
        const auto* arg=endpoint_type(tail);
        if(!access_member_operand(endpoint_inner(arg),c,member,type,false))return false;
        const auto* strip=access_strip(arg,c->parameters,type,data?RangeStrip::Pointer:RangeStrip::Cv);
        if(!strip)return false;
        if(data)return access_check(tail,c->parameters,RangeTest::Object,strip);
        const auto* second=endpoint_type(tail,1);
        return second&&second->specifiers.size==1&&selector_empty_declarator(second->declarator)&&
            search_word(second->specifiers[0],TokenKind::KW_BOOL)&&
            access_check(tail,c->parameters,RangeTest::Same,strip,access_.permit->type->unqualified);
    }
    bool access_contiguous(const ConceptEntity* c) {
        const auto* both=iterator_binary(c->definition,TokenKind::OP_LAND);
        if(!both||!endpoint_reference(both->left,c,7))return false;
        const Type* type=nullptr;
        const auto* e=access_query_operand(endpoint_type(both->right),c,type);
        const auto* call=loan_call(e,1);
        const auto* n=call?expected_id(call->callee):nullptr;
        const auto* p=c->head->parameters[0];
        const auto limit=c->head->ordinal;
        return endpoint_qualified(n,c->parameters,access_.owner,limit,0)&&n->last().identifier==access_.values[3]->name&&
            endpoint_ref(endpoint_operand(call->arguments[0],c->parameters,limit),p->name)&&
            endpoint_type_use(endpoint_type(both->right,1),access_.types[0],p)&&
            access_check(both->right,c->parameters,RangeTest::Same,type,access_.placeholders[0]);
    }
