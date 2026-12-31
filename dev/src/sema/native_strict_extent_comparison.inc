// SPDX-License-Identifier: Apache-2.0
// A free comparison may read the checked const subscript declaration.
// Neither a concrete comparison nor any dependent element operator is
// authorized. Count every shared signature formation in the normal audit.
    struct ExtentReader {
        const Type* width;
        unsigned operations=0;
    };
    std::unordered_map<const ClassEntity*,ExtentReader> extent_readers_;
    struct ExtentOperands {
        const FunctionEntity* f;
        const TemplateParameterEntity *element,*extent;
        const Identifier *left=nullptr,*right=nullptr;
        const ClassEntity *primary=nullptr,*form=nullptr;
    };
    bool extent_operand(ExtentOperands& x,unsigned i,const Binding* b) {
        const auto* f=x.f;
        const auto* d=f->parameters->parameters[i];
        const auto* t=f->type->params[i];
        if(!d||d->default_argument||d->explicit_object||d->specifiers.size!=2||
           d->specifiers[0].kind!=DeclSpecKind::Keyword||d->specifiers[0].keyword!=TokenKind::KW_CONST||
           d->specifiers[1].kind!=DeclSpecKind::Name||!cast_reference_declarator(d->declarator,TokenKind::OP_AMP,false,false)||
           !checked_type(t)||!same_type(t,f->signature->params[i])||t->kind!=TypeKind::LValueReference||t->cv||
           !checked_type(t->element)||t->element->cv!=kConst||t->element->kind!=TypeKind::Class)return false;
        const auto* id=d->declarator->name->last().identifier;
        if(!exchange_parameter(f->scope,b,id,t)||!b->dependent||graph_.names.find(f->template_parameters,id))return false;
        const auto* form=ClassOf(t->element);
        const auto* facts=form?form->templ:nullptr;
        const auto* c=facts?facts->pattern:nullptr;
        const auto* n=d->specifiers[1].name;
        if(!c||!extent_readers_.contains(c)||c->owner!=f->owner||!inert_class_templates_.contains(c)||
           !record_form_identity(c,form,true)||!same_type(t->element->unqualified,form->type)||
           !n||n->components.size!=1||n->typename_keyword||n->dependent_qualifier||n->global||
           !sequence_id(n->last(),c,2)||!element_lookup(f->template_parameters,c->owner,c->name,n->location,f->definition_ordinal))
            return false;
        const auto& args=n->last().arguments;
        if(!selector_written_type_arg(args[0],x.element->name)||!sequence_value(args[1],x.extent->name)||
           !same_type(facts->arguments[0],x.element->type)||!value_parameter_identity(facts->arguments[1],x.extent)||
           !same_type(extent_readers_.at(c).width,x.extent->value_type))return false;
        if(!i) {
            if(!record_formations_.contains(form)&&facts->specialization_location!=n->last().location)return false;
            x.primary=c;x.form=form;x.left=id;
        }else {
            if(form!=x.form||id==x.left)return false;
            x.right=id;
        }
        return true;
    }
    static const Expr* extent_negation(const Expr* e) {
        if(!e||e->kind!=ExprKind::Unary||e->facts)return nullptr;
        const auto& u=static_cast<const UnaryExpr&>(*e);
        return u.op==TokenKind::OP_LNOT?bare(u.operand):nullptr;
    }
    static bool extent_operand_at(const Expr* e,const Identifier* side,const Identifier* index) {
        if(!e||e->kind!=ExprKind::Subscript||e->facts)return false;
        const auto& sub=static_cast<const SubscriptExpr&>(*e);
        return !sub.extended_subscript&&sub.multi_arguments.empty()&&iterator_id(sub.base,side)&&iterator_id(sub.index,index);
    }
    static bool extent_conditional(const ExtentOperands& x,const Identifier* index,const Stmt* s,bool reverse,bool equal) {
        const auto* branch=inert_branch(s);
        if(!branch||!inert_bool_literal(inert_return(branch->then_branch),!reverse&&!equal))return false;
        const auto* e=branch->condition.expression;
        const auto* cmp=iterator_binary(equal?extent_negation(e):e,equal?TokenKind::OP_EQ:TokenKind::OP_LT);
        return cmp&&extent_operand_at(cmp->left,reverse?x.right:x.left,index)&&
            extent_operand_at(cmp->right,reverse?x.left:x.right,index);
    }
    bool extent_order_body(const ExtentOperands& x,const CompoundStmt& body,bool less) {
        const auto op=x.f->operator_token;
        const bool equal=op==TokenKind::OP_EQ;
        const auto& rows=body.items;
        if(!equal&&op!=TokenKind::OP_LT) {
            if(!less||rows.size!=1)return false;
            const auto* e=inert_return(rows[0]);
            const auto* cmp=iterator_binary(op==TokenKind::OP_GT?e:extent_negation(e),TokenKind::OP_LT);
            const bool reverse=op!=TokenKind::OP_GE;
            return cmp&&iterator_id(cmp->left,reverse?x.right:x.left)&&iterator_id(cmp->right,reverse?x.left:x.right);
        }
        if(rows.size!=2||!inert_bool_literal(inert_return(rows[1]),equal))return false;
        const auto* step=rows[0];
        if(equal) {
            const auto* guard=step&&step->kind==StmtKind::If?static_cast<const IfStmt*>(step):nullptr;
            if(!extent_size_if(guard,x.extent->name)||guard->else_branch)return false;
            step=guard->then_branch;
        }
        if(!step||step->kind!=StmtKind::For)return false;
        const auto& loop=static_cast<const ForStmt&>(*step);
        const auto* index=extent_iteration(x.f,x.extent,loop,nullptr);
        if(!index||index==x.element->name)return false;
        if(equal)return extent_conditional(x,index,loop.body,false,true);
        if(loop.body->kind!=StmtKind::Compound)return false;
        const auto& pair=static_cast<const CompoundStmt*>(loop.body)->items;
        return pair.size==2&&extent_conditional(x,index,pair[0],false,false)&&extent_conditional(x,index,pair[1],true,false);
    }
    bool extent_comparison(const TemplateDecl& t,const FunctionDecl& d,const FunctionEntity* f,const TemplateHead* h) {
        const auto op=f->operator_token;
        const unsigned mask=op==TokenKind::OP_EQ?1:op==TokenKind::OP_LT?2:op==TokenKind::OP_GT?4:
            op==TokenKind::OP_LE?8:op==TokenKind::OP_GE?16:0;
        const auto* block=f->scope->children;
        if(!block||block->kind!=ScopeKind::Block||block->directives||block->bindings||
           block->parent!=f->scope||block->next_sibling)return false;
        if(!mask||f->demand_mark||f->default_arguments||f->contracts||f->noexcept_pending||f->nothrow||f->exception_spec||
           f->is_explicit||f->explicit_object||!f->definition_ordinal||d.attributes||d.declared->ordinal!=f->definition_ordinal||
           !binding_identity(d.declared)||!sequence_parameters(t,h,f->owner,1,true,false,false,IndexKind::Storage)||
           h->parameters[0]->owner!=f->template_parameters||h->argument_defaults)return false;
        const ConstraintPredicate* condition=nullptr;
        const auto* expr=TemplateConstraint(t);
        if(!NativeStrictTemplateAudit::constraint(analyzer_,f,condition))return false;
        if(mask==1) {
            if(expr||condition)return false;
        }else if(!expr||!condition||condition->head!=h||condition->definition!=expr||condition->owner!=f->owner||
                 condition->parameters!=f->template_parameters||condition->this_type||condition->trailing||
                 condition->type_constraint_count||condition->prototype||condition->normalized||
                 condition->normalization_state!=FactState::NotStarted||
                 !exchange_trait(bare(expr),h->parameters[0]->name,GnuTrait::IsIntegral))return false;
        const auto* fn=d.declarator;
        if(d.specifiers.size!=2||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||d.specifiers[1].kind!=DeclSpecKind::Keyword||
           d.specifiers[1].keyword!=TokenKind::KW_BOOL||
           !fn||fn->attributes||fn->abstract||fn->nested||fn->pack!=PackPosition::None||
           !fn->pointers.empty()||fn->suffixes.size!=1||fn->c_prototype_star||fn->c_nested_type_attributes||
           !fn->name||fn->name->qualified()||fn->name->components.size!=1||
           f->body!=&d.body||!d.body.body||d.body.try_block||d.body.ctor_initializer||d.body.reserved_call||
           d.body.body->function_body_syntax!=kOrdinaryReturn)return false;
        const auto& n=fn->name->last();
        const auto& suffix=fn->suffixes[0];
        if(n.kind!=NameComponentKind::Operator||n.op!=op||n.has_arguments||n.template_keyword||n.alternative||
           suffix.kind!=DeclaratorSuffixKind::Function||!suffix.qualifiers.empty()||!f->parameters||
           suffix.parameters!=f->parameters||f->parameters->parameters.size!=2||f->parameters->ellipsis||
           f->parameters->has_defaults||f->scope->directives)return false;
        const auto* type=f->type;
        const auto* sig=f->signature;
        for(const auto* s:{type,sig})
            if(!checked_type(s)||s->kind!=TypeKind::Function||s->cv||s->function_cv||s->variadic||
               s->param_count!=2||!s->params||!checked_type(s->element))return false;
        if(!same_type(sig,type)||!scalar(type->element)||type->element->cv||
           type->element->fundamental!=FundamentalType::Bool)return false;
        const auto* entry=graph_.names.find(f->owner,f->name);
        bool found=false;
        for(const auto* node=entry?entry->functions:nullptr;node;node=node->next) {
            if(!step(d.location))return false;
            if(function(node->binding)!=f)continue;
            if(found||node->binding!=d.declared)return false;
            found=true;
        }
        const auto* b=f->scope->bindings;
        ExtentOperands x{f,h->parameters[0],h->parameters[1]};
        if(!found||!b||!b->next||b->next->next||!extent_operand(x,0,b)||!extent_operand(x,1,b->next))return false;
        auto& reader=extent_readers_.at(x.primary);
        if((reader.operations&mask)||!extent_order_body(x,*d.body.body,reader.operations&2))return false;
        reader.operations|=mask;
        auto [it,first]=record_formations_.emplace(x.form,1u);
        // Each declaration writes two independent references to one key.
        // The first pair creates that key and records one repeat. The
        // operation mask limits us to at most five pairs per record.
        if(!first)it->second+=2;
        ++out_.lookup_identity_checks;
        return inert_functions_.emplace(f,InertPattern{InertRole::Comparison,x.primary}).second;
    }
