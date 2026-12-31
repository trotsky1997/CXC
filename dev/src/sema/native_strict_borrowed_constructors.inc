// SPDX-License-Identifier: Apache-2.0
// Default construction is constrained to dynamic or zero length. Other
// inputs must delegate to the same pointer/count constructor. Its only
// executable statement traps on failure of the checked extent guard.
    bool loan_predicate(const FunctionEntity* f,const ConstraintPredicate* pred,
                        const Expr* trailing,const Expr* requires_head) {
        if(!trailing&&!requires_head)return !pred;
        if(!pred||pred->kind!=EntityKind::ConstraintPredicate||pred->head!=HeadOf(f)||
           pred->owner!=f->owner||pred->parameters!=f->template_parameters||pred->definition!=requires_head||
           pred->trailing!=trailing||pred->type_constraint_count||pred->normalization_state!=FactState::NotStarted||
           pred->normalized||!scalar(pred->type)||pred->type->fundamental!=FundamentalType::Bool)return false;
        if(!trailing)return !pred->this_type&&!pred->prototype;
        const auto* p=pred->prototype;
        const auto* self=pred->this_type;
        return p&&!p->entity&&p->kind==ScopeKind::Function&&p->parent==f->owner&&!p->bindings&&
            checked_type(self)&&self->kind==TypeKind::Pointer&&same_type(self->element,loan_.primary->type);
    }
    bool loan_explicit(const DeclSpecifier& spec,const FunctionEntity* f,const ConstraintPredicate* pred,bool peer) {
        using K=TokenKind;
        const auto* expr=spec.operand;
        const auto* scope=f->template_parameters?f->template_parameters:f->owner;
        if(spec.kind!=DeclSpecKind::Keyword||spec.keyword!=K::KW_EXPLICIT||!expr||
           !NativeStrictTemplateAudit::explicit_condition(analyzer_,f,expr,scope))return false;
        if(peer) {
            const auto* pair=iterator_binary(expr,K::OP_LAND);
            if(!pair||!pred||!loan_compare(pair->right,HeadOf(f)->parameters[1]->name,K::OP_EQ,loan_.sentinel))
                return false;
            expr=pair->left;
        }
        return loan_compare(expr,loan_.size->name,K::OP_NE,loan_.sentinel);
    }
    static bool loan_read(const Expr* e,LoanId object,LoanId op) {
        const auto* call=loan_call(e,0);
        const auto* callee=call?call->callee:nullptr;
        if(!callee||callee->facts||callee->kind!=ExprKind::Member)return false;
        const auto& x=static_cast<const MemberExpr&>(*callee);
        return x.op==TokenKind::OP_DOT&&iterator_id(x.base,object)&&expected_param_name(x.member,op);
    }
    bool loan_initialization(const FunctionEntity* f,const FunctionBody& body,LoanSource source,bool raw) {
        const auto* init=body.ctor_initializer;
        if(!init||!body.body||body.body->items.size!=unsigned(raw)||init->initializers.size!=(raw?2u:1u))return false;
        const auto& first=init->initializers[0];
        if(first.braced||first.pack||first.list||first.arguments.size!=(raw?1u:2u))return false;
        if(raw) {
            const auto& second=init->initializers[1];
            LoanMethod method{f};
            return loan_parameters(method,20)&&!second.braced&&!second.pack&&!second.list&&second.arguments.size==1&&
                expected_param_name(first.name,loan_.ptr)&&expected_param_name(second.name,loan_.count)&&
                iterator_id(first.arguments[0],method.a)&&iterator_id(second.arguments[0],method.b)&&
                loan_invocation(extent_negation(loan_guard(body.body->items[0],f,true)),loan_.valid,method.a,method.b);
        }
        const auto* arg=f->scope->bindings;
        if(!expected_param_name(first.name,loan_.primary->name)||!arg||arg->next||!loan_free_name(arg->name))return false;
        const auto& xs=first.arguments;
        if(source==LoanSource::Buffer) {
            if(!iterator_id(xs[0],arg->name))return false;
        }else if(!loan_read(xs[0],arg->name,loan_.data))return false;
        if(source==LoanSource::Buffer||source==LoanSource::Aggregate)
            return iterator_id(xs[1],HeadOf(f)->parameters[1]->name);
        return loan_read(xs[1],arg->name,loan_.length);
    }
    bool loan_ctor(const Decl* decl,unsigned i) {
        using K=TokenKind;
        const auto* c=loan_.primary;
        const auto* td=decl->kind==DeclKind::ConstrainedTemplate?static_cast<const TemplateDecl*>(decl):nullptr;
        const auto* item=td?td->declaration:decl;
        if(bool(td)!=(i>=21)||!item||item->kind!=DeclKind::SpecialMember)return false;
        const auto& d=static_cast<const SpecialMemberDecl&>(*item);
        const auto* f=function(d.declared);
        const auto* x=d.declarator;
        const bool deleted=i==24||i==25||i==29||i==30;
        const bool explicit_if=i==20||i==26||i==27||i==28||i==31;
        const bool ce=!deleted&&i!=26&&i!=27;
        const LoanSource source=i==21?LoanSource::Buffer:i<=25?LoanSource::Aggregate:i==28?LoanSource::Text:
            i==31?LoanSource::Peer:LoanSource::Resizable;
        if(d.attributes||!view_method_type(d.declared,f,x,false,c,td!=nullptr,ce)||!f->constructor||f->is_static||
           d.declared->access!=Access::Public||d.name!=x->name||!expected_param_name(d.name,c->name)||
           !x->pointers.empty()||d.specifiers.size!=unsigned(ce)+explicit_if||
           (ce&&!search_word(d.specifiers[0],K::KW_CONSTEXPR))||
           f->type->param_count!=(i==19?0u:i==20?2u:1u)||f->type->function_cv||f->parameters->has_defaults||
           f->defaulted!=(i==19)||f->deleted!=deleted||f->nothrow==deleted||f->is_explicit||
           !IsVoid(f->type->element)||!explicit_abi_supported(f)||!loan_.methods.insert(f).second)return false;
        const auto* guard=RequiresClause(&x->suffixes[0]);
        const auto* head=td?TemplateConstraint(*td):nullptr;
        const ConstraintPredicate* pred=nullptr;
        const bool matching_head=NativeStrictTemplateAudit::constraint(analyzer_,f,pred);
        if(td&&!matching_head)return false;
        if(bool(guard)!=(i==19)||bool(head)!=bool(td)||!loan_predicate(f,pred,guard,head))return false;
        if(i==19) {
            const auto* either=iterator_binary(bare(guard),K::OP_LOR);
            if(!either||!loan_compare(either->left,loan_.size->name,K::OP_EQ,loan_.sentinel)||
               !extent_test(either->right,loan_.size->name,K::OP_EQ,"0"))return false;
        }
        if(td) {
            const bool cv=i==23||i==25||i==27||i==30||i==31;
            if(!loan_head(*td,f,source,true))return false;
            if(!loan_requires(head,HeadOf(f),source,cv,deleted))return false;
            if(!loan_source(f,source,cv,deleted,false))return false;
        }
        if(explicit_if&&!loan_explicit(d.specifiers[ce],f,pred,i==31))return false;
        if(i==19||deleted) {
            const auto* init=d.initializer;
            return init&&init->kind==(deleted?InitializerKind::Delete:InitializerKind::Default)&&!init->expression&&
                init->arguments.empty()&&!d.body.ctor_initializer&&!d.body.try_block&&!d.body.body;
        }
        return !d.initializer&&d.definition&&f->body==&d.body&&loan_initialization(f,d.body,source,i==20);
    }
