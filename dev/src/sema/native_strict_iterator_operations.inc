// SPDX-License-Identifier: Apache-2.0
// Deferred iterator operations. The syntax and the analyzer's existing
// lexical, type and template records must agree. No dependent expression
// is evaluated, no default argument is substituted and no call is proved.
    struct IteratorOperation {
        const FunctionEntity* f;
        const TemplateHead* head;
        const Scope* block;
        const Identifier *first=nullptr,*second=nullptr;
        const ClassEntity* primary=nullptr;
        const IteratorTraits* traits=nullptr;
        const Binding *difference=nullptr,*category=nullptr,*width=nullptr;
        const ClassEntity* same=nullptr;
    };
    static bool iterator_id(const Expr* e,const Identifier* id) {
        return e&&e->kind==ExprKind::Id&&!e->facts&&!e->adl_only&&unqualified_id(e,id);
    }
    static bool iterator_literal(const Expr* e,std::string_view value) {
        return e&&e->kind==ExprKind::Literal&&!e->facts&&expected_literal(e,value);
    }
    static const BinaryExpr* iterator_binary(const Expr* e,TokenKind op,ExprKind kind=ExprKind::Binary) {
        return e&&e->kind==kind&&!e->facts&&!static_cast<const BinaryExpr*>(e)->alternative?
            expected_binary(e,op,kind):nullptr;
    }
    static const Expr* iterator_statement(const Stmt* s) {
        return s&&s->kind==StmtKind::Expression?static_cast<const ExpressionStmt*>(s)->expression:nullptr;
    }
    static const Decl* iterator_declaration(const Stmt* s,DeclKind kind) {
        const auto* d=s&&s->kind==StmtKind::Declaration?static_cast<const DeclarationStmt*>(s)->declaration:nullptr;
        return d&&d->kind==kind?d:nullptr;
    }
    static bool iterator_name(const Declarator* d,bool function) {
        return d&&!d->nested&&!d->abstract&&!d->attributes&&d->pack==PackPosition::None&&
            d->pointers.empty()&&d->suffixes.size==(function?1u:0u)&&!d->c_prototype_star&&!d->c_nested_type_attributes&&
            plain_name(d->name)&&!d->name->qualified()&&!d->name->typename_keyword;
    }
    bool iterator_lookup(const IteratorOperation& op,const Identifier* id) {
        for(const auto* s=op.block;s!=op.f->owner;s=s->parent)
            if(!s||s->directives||!step(op.f->definition_location-1)||graph_.names.find(s,id))return false;
        const auto* e=graph_.names.find(op.f->owner,id);
        return e&&e->type==e->tag&&e->tag&&!e->value&&!e->tag->introduced_by_using&&e->tag->declared_in==op.f->owner;
    }
    bool iterator_projection(IteratorOperation& op,const Name* n,const Type* type,bool member,bool character=false) {
        if(!n||n->global||n->typename_keyword!=member||n->dependent_qualifier||n->components.size!=(member?2u:1u))return false;
        const auto& id=n->components[0];
        if(id.kind!=NameComponentKind::Identifier||id.template_keyword||!id.has_arguments||id.arguments.size!=1||
           !iterator_lookup(op,id.identifier))return false;
        const auto* b=graph_.names.find(op.f->owner,id.identifier)->tag;
        if(!IsClassTemplate(b)||!b->entity||b->entity->kind!=EntityKind::Class)return false;
        const auto* primary=static_cast<const ClassEntity*>(b->entity);
        const auto found=iterator_traits_.find(primary);
        if(found==iterator_traits_.end()||!found->second.partial||(op.primary&&op.primary!=primary))return false;
        op.primary=primary;
        op.traits=&found->second;
        const auto& arg=id.arguments[0];
        if(member&&(n->last().kind!=NameComponentKind::Identifier||n->last().identifier!=op.traits->names[0]||
           n->last().template_keyword||n->last().has_arguments))return false;
        if(character) {
            const auto* x=arg.type;
            return !arg.pack&&!arg.expression&&x&&x->specifiers.size==1&&x->specifiers[0].kind==DeclSpecKind::Keyword&&
                x->specifiers[0].keyword==TokenKind::KW_CHAR&&cast_reference_declarator(x->declarator,TokenKind::OP_STAR,true,false)&&
                wide_signed(type)&&!type->cv;
        }
        const auto* p=op.head->parameters[0];
        if(!selector_written_type_arg(arg,p->name))return false;
        if(member)return same_type(dependent_member_argument(type,primary,op.traits->names[0]),p->type);
        const auto* instance=ClassOf(type);
        const auto* f=instance?instance->templ:nullptr;
        return f&&!type->cv&&same_type(type,instance->type)&&f->pattern==primary&&f->role==TemplateRole::Specialization&&
            f->dependent&&f->argument_count==1&&f->arguments&&same_type(f->arguments[0],p->type);
    }
    bool iterator_aliases(IteratorOperation& op,const CompoundItems& items,bool advance) {
        const auto* b=op.block->bindings;
        const auto* qualifier=b?b->name:nullptr;
        for(unsigned i=0;i<4;++i) {
            const auto* a=static_cast<const AliasDecl*>(iterator_declaration(items[i],DeclKind::Alias));
            if(!a||!step(a->location)||a->attributes||!a->type||!a->name||!b||b!=a->declared||b->name!=a->name||
               b->kind!=BindingKind::TypeAlias||b->aligned_alias||!b->dependent||b->declared_in!=op.block||
               !b->entity||b->entity->kind!=EntityKind::Typedef||b->entity->owner!=op.block||
               !same_type(b->type,b->entity->type))return false;
            const auto* entry=graph_.names.find(op.block,a->name);
            const auto* n=transform_name(a->type);
            if(!entry||entry->type!=b||entry->value)return false;
            if(!i) {
                if(!iterator_projection(op,n,b->type,false))return false;
            }else if(i==3) {
                if(advance?!iterator_difference(a->type,b->type):!iterator_projection(op,n,b->type,true,true))return false;
                op.width=b;
            }else {
                const auto* name=op.traits->names[i==1?0:4];
                if(!plain_name(n)||n->global||!n->typename_keyword||n->components.size!=2||
                   n->components[0].identifier!=qualifier||n->last().identifier!=name||
                   !same_type(dependent_member_argument(b->type,op.primary,name),op.head->parameters[0]->type))return false;
                if(i==1)op.difference=b;else op.category=b;
            }
            b=b->next;
        }
        return advance?(b&&!b->next):!b;
    }
    bool iterator_predicate(IteratorOperation& op,const Expr* e,const Identifier* left,const Identifier* right) {
        if(!e||e->kind!=ExprKind::Id||e->facts||e->adl_only)return false;
        const auto* n=expected_id(e);
        const auto* cls=expected_predicate(n,op.f->owner,2,left);
        const auto it=same_type_patterns_.find(cls);
        if(it==same_type_patterns_.end()||!it->second.partial||(op.same&&op.same!=cls)||
           !iterator_lookup(op,cls->name)||n->last().identifier!=predicate_value_name(cls))return false;
        op.same=cls;
        const auto& arg=n->components[0].arguments[1];
        if(right)return selector_written_type_arg(arg,right);
        const auto* x=arg.type;
        return !arg.pack&&!arg.expression&&x&&x->specifiers.size==1&&x->specifiers[0].kind==DeclSpecKind::Keyword&&
            x->specifiers[0].keyword==TokenKind::KW_INT&&selector_empty_declarator(x->declarator);
    }
    bool iterator_category(IteratorOperation& op,const Expr* e,const ClassEntity* tag) {
        return tag&&iterator_lookup(op,tag->name)&&graph_.names.find(op.f->owner,tag->name)->tag->entity==tag&&
            iterator_predicate(op,e,op.category->name,tag->name);
    }
    static const Expr* iterator_assertion(const Stmt* s) {
        const auto* a=static_cast<const StaticAssertDecl*>(iterator_declaration(s,DeclKind::StaticAssert));
        return a&&!a->user_defined_message&&!a->independent_condition&&!a->condition_checked?a->condition:nullptr;
    }
    bool iterator_requirements(IteratorOperation& op,const CompoundItems& items,InertRole role) {
        if(!iterator_aliases(op,items,role==InertRole::Advance)||
           !iterator_predicate(op,iterator_assertion(items[4]),op.difference->name,op.width->name))return false;
        if(role==InertRole::Advance) {
            const auto* test=iterator_binary(iterator_assertion(items[5]),TokenKind::OP_LOR);
            const auto* id=op.head->parameters[1]->name;
            if(!test||!iterator_predicate(op,test->left,id,nullptr)||!iterator_predicate(op,test->right,id,op.width->name))return false;
        }
        const auto* e=iterator_assertion(items[role==InertRole::Advance?6:5]);
        const auto* tag=op.traits->tag;
        for(unsigned i=role==InertRole::Previous?2:4;i>1;--i) {
            const auto* either=iterator_binary(e,TokenKind::OP_LOR);
            if(!either||!iterator_category(op,either->right,tag))return false;
            tag=type_tags_.at(tag);
            e=either->left;
        }
        return iterator_category(op,e,tag);
    }
    static const Expr* iterator_difference_cast(const Expr* e,const Identifier* id) {
        if(!e||e->kind!=ExprKind::Cast||e->facts)return nullptr;
        const auto& cast=static_cast<const CastExpr&>(*e);
        const auto* t=cast.type;
        if(cast.cast!=TokenKind::KW_STATIC_CAST||!t||t->specifiers.size!=1||
           t->specifiers[0].kind!=DeclSpecKind::Name||!expected_param_name(t->specifiers[0].name,id)||
           !selector_empty_declarator(t->declarator))return nullptr;
        return cast.operand;
    }
    // The analyzer does not resolve dependent calls. For the one permitted
    // non-dependent call, check the compiler's builtin registry without
    // asking semantic analysis to declare or instantiate anything.
    bool iterator_trap(const Stmt* s,const Scope* block,uint32_t limit=0) {
        const auto* e=iterator_statement(s);
        if(!e||e->kind!=ExprKind::Call||e->facts)return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* n=expected_id(call.callee);
        if(!call.arguments.empty()||!plain_name(n)||n->qualified()||!iterator_id(call.callee,n->last().identifier))return false;
        const auto* id=n->last().identifier;
        GnuBuiltinEntry info{};
        if(!FindGnuBuiltin(id->spelling,id->length,info)||info.builtin!=GnuBuiltin::Trap)return false;
        for(const auto* scope=block;scope!=graph_.global;scope=scope->parent)
            if(!isolated_at(scope,limit)||!step(e->location)||graph_.names.find(scope,id))return false;
        if(limit&&!isolated_at(graph_.global,limit))return false;
        const auto* g=graph_.names.find(graph_.global,id);
        if(!g)return true;
        const auto* list=g->functions;
        const auto* f=list&&list->binding?function(list->binding):nullptr;
        return f&&!list->next&&!list->binding->introduced_by_using&&f->builtin==BuiltinFunction::Trap;
    }
    static bool iterator_increment(const Stmt* stmt,const Identifier* name,bool up) {
        const auto* e=iterator_statement(stmt);
        if(!e||e->kind!=ExprKind::Unary||e->facts)return false;
        const auto& u=static_cast<const UnaryExpr&>(*e);
        return !u.alternative&&u.op==(up?TokenKind::OP_INC:TokenKind::OP_DEC)&&iterator_id(u.operand,name);
    }
    static bool iterator_sign(const Expr* e,const Identifier* id,TokenKind cmp) {
        const auto* op=iterator_binary(e,cmp);
        return op&&iterator_id(op->left,id)&&iterator_literal(op->right,"0");
    }
    static const CompoundItems* iterator_block(const Stmt* s,uint32_t count) {
        const auto* b=s&&s->kind==StmtKind::Compound?static_cast<const CompoundStmt*>(s):nullptr;
        return b&&!b->selection_init&&b->items.size==count?&b->items:nullptr;
    }
    static bool iterator_move_loop(const Stmt* s,const Identifier* position,const Identifier* count,bool positive,bool reverse) {
        if(!s||s->kind!=StmtKind::While)return false;
        const auto& loop=static_cast<const ConditionalLoopStmt&>(*s);
        const auto* body=iterator_block(loop.body,2);
        return body&&!loop.condition.declaration&&iterator_sign(loop.condition.expression,count,positive?TokenKind::OP_GT:TokenKind::OP_LT)&&
            iterator_increment((*body)[0],position,positive!=reverse)&&iterator_increment((*body)[1],count,!positive);
    }
    const IfStmt* iterator_branch(IteratorOperation& op,const Stmt* s,const ClassEntity* tag) {
        if(!s||s->kind!=StmtKind::If||!step(s->location))return nullptr;
        const auto* x=static_cast<const IfStmt*>(s);
        return x->is_constexpr&&!x->constexpr_value&&x->consteval_kind==IfStmt::Consteval::None&&
            !x->condition.declaration&&iterator_category(op,x->condition.expression,tag)?x:nullptr;
    }
    const Binding* iterator_count(const IteratorOperation& op,const Stmt* s,bool distance) {
        const auto* d=static_cast<const SimpleDecl*>(iterator_declaration(s,DeclKind::Simple));
        if(!d||d->attributes||d->decomposition||d->specifiers.size!=1||d->specifiers[0].kind!=DeclSpecKind::Name||
           !expected_param_name(d->specifiers[0].name,op.difference->name)||d->declarators.size!=1)return nullptr;
        const auto& x=d->declarators[0];
        const auto* b=x.declared;
        const auto* v=b&&b->entity&&b->entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(b->entity):nullptr;
        const auto* init=x.initializer;
        if(!v||!v->name||!v->owner||v->owner->kind!=ScopeKind::Block||v->is_static||v->is_extern||v->is_thread_local||
           v->is_constexpr||v->member||v->structured_binding||v->constructor||v->c_scope_cleanup||!b->dependent||
           b->next||b->declared_in!=v->owner||b->kind!=BindingKind::Variable||b->name!=v->name||
           !same_type(b->type,v->type)||!same_type(b->type,op.difference->type)||
           !iterator_name(x.declarator,false)||x.declarator->name->last().identifier!=v->name||
           !init||init->kind!=InitializerKind::Assign||!init->arguments.empty())return nullptr;
        const auto* entry=graph_.names.find(v->owner,v->name);
        if(!entry||entry->value!=b||v->name==op.first||v->name==op.second||v->name==op.difference->name)return nullptr;
        if(distance) {
            if(v->owner==op.block||b!=v->owner->bindings||!iterator_literal(init->expression,"0"))return nullptr;
        }else if(v->owner!=op.block||b!=op.width->next||
                 !iterator_id(iterator_difference_cast(init->expression,op.difference->name),op.second))return nullptr;
        return b;
    }
    bool iterator_movement(IteratorOperation& op,const CompoundItems& items,bool reverse) {
        const auto* count=op.second;
        if(!reverse) {
            const auto* local=iterator_count(op,items[7],false);
            if(!local)return false;
            count=local->name;
        }
        const auto* zero=inert_branch(items[reverse?6:8]);
        if(!zero||!iterator_sign(zero->condition.expression,count,TokenKind::OP_EQ)||
           zero->then_branch->kind!=StmtKind::Return)return false;
        const auto* result=inert_return(zero->then_branch);
        if(reverse?(!iterator_id(result,op.first)||!iterator_id(inert_return(items[8]),op.first)):result!=nullptr)return false;
        const auto* tag=op.traits->tag;
        const auto* random=iterator_branch(op,items[reverse?7:9],tag);
        const auto* fast=random?iterator_block(random->then_branch,1):nullptr;
        const auto* update=fast?iterator_binary(iterator_statement((*fast)[0]),
            reverse?TokenKind::OP_MINUSASS:TokenKind::OP_PLUSASS,ExprKind::Assign):nullptr;
        if(!update||!iterator_id(update->left,op.first)||!iterator_id(update->right,count))return false;
        const auto* bidir=iterator_branch(op,random->else_branch,type_tags_.at(tag));
        const auto* moves=bidir?iterator_block(bidir->then_branch,2):nullptr;
        if(!moves||!iterator_move_loop((*moves)[0],op.first,count,true,reverse)||
           !iterator_move_loop((*moves)[1],op.first,count,false,reverse))return false;
        if(reverse)return !bidir->else_branch;
        const auto* rest=iterator_block(bidir->else_branch,2);
        const auto* guard=rest?inert_branch((*rest)[0]):nullptr;
        return guard&&iterator_sign(guard->condition.expression,count,TokenKind::OP_LT)&&
            iterator_trap(guard->then_branch,op.block)&&iterator_move_loop((*rest)[1],op.first,count,true,false);
    }
    bool iterator_distance(IteratorOperation& op,const CompoundItems& items,const Binding*& local) {
        const auto* random=iterator_branch(op,items[6],op.traits->tag);
        const auto* fast=random?iterator_block(random->then_branch,2):nullptr;
        const auto* equal=fast?inert_branch((*fast)[0]):nullptr;
        const auto* same=equal?iterator_binary(equal->condition.expression,TokenKind::OP_EQ):nullptr;
        const auto* subtraction=fast?iterator_binary(inert_return((*fast)[1]),TokenKind::OP_MINUS):nullptr;
        if(!same||!iterator_id(same->left,op.first)||!iterator_id(same->right,op.second)||
           !iterator_literal(inert_return(equal->then_branch),"0")||!subtraction||
           !iterator_id(subtraction->left,op.second)||!iterator_id(subtraction->right,op.first))return false;
        const auto* slow=iterator_block(random->else_branch,3);
        local=slow?iterator_count(op,(*slow)[0],true):nullptr;
        if(!local||!iterator_id(inert_return((*slow)[2]),local->name))return false;
        const auto* s=(*slow)[1];
        if(!s||s->kind!=StmtKind::While)return false;
        const auto& loop=static_cast<const ConditionalLoopStmt&>(*s);
        const auto* ne=iterator_binary(loop.condition.expression,TokenKind::OP_NE);
        const auto* body=iterator_block(loop.body,3);
        const auto* guard=body?inert_branch((*body)[0]):nullptr;
        const auto* check=guard?iterator_binary(guard->condition.expression,TokenKind::OP_EQ):nullptr;
        return !loop.condition.declaration&&ne&&iterator_id(ne->left,op.first)&&iterator_id(ne->right,op.second)&&
            check&&iterator_id(check->left,local->name)&&
            iterator_literal(iterator_difference_cast(check->right,op.difference->name),"9223372036854775807L")&&
            iterator_trap(guard->then_branch,local->declared_in)&&iterator_increment((*body)[1],op.first,true)&&
            iterator_increment((*body)[2],local->name,true);
    }
    bool iterator_next(const IteratorOperation& op,const CompoundItems& body) {
        const auto* e=iterator_statement(body[0]);
        if(!e||e->kind!=ExprKind::Call||e->facts||op.block->bindings||op.block->children)return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* n=expected_id(call.callee);
        if(!call.callee||call.callee->kind!=ExprKind::Id||call.callee->facts||call.callee->adl_only||
           !plain_name(n)||!direct_namespace_qualification(n,op.f->owner,op.block,e->location)||
           call.arguments.size!=2||!iterator_id(call.arguments[0],op.first)||!iterator_id(call.arguments[1],op.second)||
           !iterator_id(inert_return(body[1]),op.first))return false;
        const auto* entry=graph_.names.find(op.f->owner,n->last().identifier);
        const auto* list=entry?entry->functions:nullptr;
        if(!list||list->next||!list->binding||list->binding->introduced_by_using)return false;
        const auto* helper=function(list->binding);
        const auto it=inert_functions_.find(helper);
        return helper&&helper->owner==op.f->owner&&helper->name==n->last().identifier&&
            it!=inert_functions_.end()&&it->second.role==InertRole::Advance&&it->second.projection==op.primary;
    }
    bool iterator_lexical_blocks(const IteratorOperation& op,const Binding* local) {
        // No shadowing, hidden declarations or unexamined nested scopes.
        const auto* root=op.block;
        bool found=false;
        for(const auto* s=root->children;s;) {
            if(!step(op.f->definition_location-1)||s->kind!=ScopeKind::Block||s->directives)return false;
            if(s->bindings) {
                if(!local||found||s->bindings!=local||local->declared_in!=s)return false;
                found=true;
            }
            if(s->children) {
                if(s->children->parent!=s)return false;
                s=s->children;
                continue;
            }
            while(s!=root&&!s->next_sibling) {
                if(!step(op.f->definition_location-1)||!s->parent)return false;
                s=s->parent;
            }
            if(s==root)break;
            if(s->next_sibling->parent!=s->parent)return false;
            s=s->next_sibling;
        }
        return found==bool(local);
    }
    bool iterator_signature(IteratorOperation& op,const FunctionDecl& d,InertRole role) {
        const auto* f=op.f;
        const auto* t=f->type;
        const auto* fn=d.declarator;
        if(!t||t->kind!=TypeKind::Function||t->cv||t->variadic||t->target!=target_model::Target::Linux||
           t->param_count!=2||!t->params||!t->element||t->element->cv||!same_type(t,f->signature)||
           d.attributes||d.specifiers.size!=2||d.specifiers[0].kind!=DeclSpecKind::Keyword||
           d.specifiers[0].keyword!=TokenKind::KW_CONSTEXPR||!iterator_name(fn,true)||
           fn->name->last().identifier!=f->name)return false;
        const bool advance=role==InertRole::Advance;
        const bool distance=role==InertRole::Distance;
        const bool default_one=!advance&&!distance;
        const auto& suffix=fn->suffixes[0];
        const auto* params=suffix.parameters;
        if(suffix.kind!=DeclaratorSuffixKind::Function||!suffix.qualifiers.empty()||!params||params!=f->parameters||
           params->has_defaults!=default_one||bool(f->default_arguments)!=default_one||params->ellipsis||
           params->parameters.size!=2||(default_one&&f->default_arguments[0]))return false;
        const auto& result=d.specifiers[1];
        const auto* p=op.head->parameters[0];
        if(advance) {
            if(result.kind!=DeclSpecKind::Keyword||result.keyword!=TokenKind::KW_VOID||!IsVoid(t->element)||
               !scalar(t->element,true))return false;
        }else if(result.kind!=DeclSpecKind::Name)return false;
        else if(distance) {
            if(!iterator_projection(op,result.name,t->element,true))return false;
        }else if(!expected_param_name(result.name,p->name)||!same_type(t->element,p->type))return false;
        const auto* b=f->scope->bindings;
        for(unsigned i=0;i<2;++i) {
            const auto* param=params->parameters[i];
            const auto* type=t->params[i];
            if(!type||type->cv||!param||param->explicit_object||param->specifiers.size!=1||
               param->specifiers[0].kind!=DeclSpecKind::Name)return false;
            const auto* name=param->specifiers[0].name;
            const auto* decl=param->declarator;
            if(advance&&!i) {
                if(!cast_reference_declarator(decl,TokenKind::OP_AMP,false,false)||
                   !expected_param_name(name,p->name)||type->kind!=TypeKind::LValueReference||
                   !same_type(type->element,p->type))return false;
            }else {
                if(!iterator_name(decl,false))return false;
                if(default_one&&i) {
                    const auto* init=param->default_argument;
                    if(!iterator_projection(op,name,type,true)||!init||init->kind!=InitializerKind::Assign||
                       !init->arguments.empty()||init->expression!=f->default_arguments[i]||
                       !iterator_literal(init->expression,"1"))return false;
                }else {
                    const auto* arg=advance?op.head->parameters[1]:p;
                    if(!expected_param_name(name,arg->name)||!same_type(type,arg->type))return false;
                }
            }
            const auto* id=decl->name->last().identifier;
            if(!id||(!(default_one&&i)&&param->default_argument)||
               !exchange_parameter(f->scope,b,id,type)||!b->dependent)return false;
            if(i)op.second=id;else op.first=id;
            b=b->next;
        }
        return !b&&op.first!=op.second;
    }
    bool iterator_algorithm(const FunctionDecl& d,const FunctionEntity* f,const TemplateHead* head) {
        const auto& body=d.body;
        const auto* scope=f->scope->children;
        if(f->body!=&body||body.try_block||body.ctor_initializer||body.reserved_call||!body.body||
           body.body->function_body_syntax!=kOrdinaryReturn||!scope||scope->kind!=ScopeKind::Block||
           scope->parent!=f->scope||scope->next_sibling||scope->directives)return false;
        const auto* entry=graph_.names.find(f->owner,f->name);
        if(!entry||!entry->functions||entry->functions->next||entry->functions->binding!=d.declared)return false;
        const auto& items=body.body->items;
        InertRole role;
        if(head->count==2&&items.size==10)role=InertRole::Advance;
        else if(head->count!=1)return false;
        else if(items.size==2)role=InertRole::Next;
        else if(items.size==9)role=InertRole::Previous;
        else if(items.size==7)role=InertRole::Distance;
        else return false;
        IteratorOperation op{f,head,scope};
        if(!iterator_signature(op,d,role))return false;
        const Binding* local=nullptr;
        if(role==InertRole::Next) {
            if(!iterator_next(op,items))return false;
        }else {
            if(!iterator_requirements(op,items,role))return false;
            if(role==InertRole::Distance) {
                if(!iterator_distance(op,items,local))return false;
            }else if(!iterator_movement(op,items,role==InertRole::Previous))return false;
        }
        if(!iterator_lexical_blocks(op,local))return false;
        return inert_functions_.emplace(f,InertPattern{role,nullptr,op.primary}).second;
    }
