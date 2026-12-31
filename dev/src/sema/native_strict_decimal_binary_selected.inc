// SPDX-License-Identifier: Apache-2.0
// Validate only methods instantiated by the dormant conversion records.
// The assertion, selected storage, bit operations and repeated call
// observations must agree independently for each scalar representation.
    static unsigned binary_index(const Type* t) {
        if(!t||t->cv||t->kind!=TypeKind::Fundamental)return 2;
        return t->fundamental==FundamentalType::Float?0:t->fundamental==FundamentalType::Double?1:2;
    }
    bool binary_scalar(const Type* t,unsigned index,bool floating) {
        if(!checked_type(t)||t->cv||t->target!=target_model::Target::Linux||t->transparent_union()||
           t->kind!=TypeKind::Fundamental||index>=2||
           (floating?binary_index(t)!=index:!same_type(t,index?expansion_.wide:expansion_.word)))return false;
        uint64_t bytes=0,align=0;
        return analyzer_.object_layout(t,bytes,align)&&bytes==(index?8u:4u)&&bytes==align;
    }
    bool binary_store(const SpecializationKey& key,const Entity* e) {
        const auto* flag=key.arguments[0];
        if(!e||e->kind!=EntityKind::Class||!checked_type(flag)||flag->entity||flag->bound>1||
           !search_type(flag->element,SearchType::Bool))return false;
        const unsigned index=unsigned(!flag->bound);
        auto& stage=binary_.instances[index];
        const auto* cls=static_cast<const ClassEntity*>(e);
        const auto* m=cls->templ;
        const auto selector=bool_selector_patterns_.find(binary_.choice->templ->pattern);
        if(stage.choice||selector==bool_selector_patterns_.end()||!selector->second.partial||
           !m||m->pattern!=key.primary||m->arguments!=key.arguments||m->argument_count!=3||
           m->role!=TemplateRole::Specialization||m->dependent||m->explicit_specialization||
           m->explicit_instantiation||m->extern_instantiation||m->alias_stand_in||m->dependent_repeats||
           m->specialization_location||m->partial!=(index?selector->second.partial:nullptr)||m->definition_state!=FactState::Done||
           !cls->complete||!cls->empty||cls->members||cls->member_count||cls->bases||cls->base_count||
           !cls->scope||cls->dynamic||cls->polymorphic||cls->user_declared_constructor||
           !same_type(checked_remove_pointer_member(cls,selector->second.member),key.arguments[1+index]))
            return false;
        stage.choice=cls;
        ++out_.lookup_identity_checks;
        return true;
    }
    // The assertion forwards through the existing variable specialization
    // and the inherited bool member of the independently checked trait.
    bool binary_same(const SpecializationKey& key,const Entity* e) {
        const auto* first=key.arguments[0];
        const auto* second=key.arguments[1];
        const unsigned i=binary_index(first),j=binary_index(second);
        if(i>1||j>1||!binary_scalar(first,i,true)||!binary_scalar(second,j,true)||
           !e||e->kind!=EntityKind::Variable||!binary_.same||!binary_.same->templ||
           !binary_.same->templ->initializer||!inert_shape_values_.contains(binary_.same))return false;
        auto& row=binary_.instances[i];
        const auto* v=static_cast<const VariableEntity*>(e);
        const auto* t=v->templ;
        if((row.traits&(1u<<j))||!t||t->pattern!=binary_.same||t->argument_count!=2||
           t->arguments!=key.arguments||t->specialization_repeats||t->demanded||t->explicit_definition||
           t->bound||t->auto_type||t->head||t->partials||t->partial_positions||t->next_partial||
           !t->binding||t->binding->entity!=v||!t->binding->hidden||t->binding->declared_in!=v->owner||
           !v->defined||!v->is_constexpr||v->constant!=ConstantState::Value||v->value.bits!=uint64_t(i==j)||
           v->constructor||v->is_static||v->is_extern||v->is_thread_local||v->member||
           v->owner!=binary_.same->owner||v->name!=binary_.same->name||!same_type(v->type,binary_.same->type)||
           !same_type(t->binding->type,v->type)||t->state!=FactState::Done||!t->initializer||
           t->initializer->kind!=InitializerKind::Assign||!t->initializer->arguments.empty()||
           !t->scope||t->scope->kind!=ScopeKind::TemplateParameters||t->scope->parent!=v->owner)return false;
        const auto* n=expected_id(binary_.same->templ->initializer->expression);
        if(!n||n->components.size!=2)return false;
        const auto* name=graph_.names.find(v->owner,n->components[0].identifier);
        const auto* primary=name&&name->type?name->type->entity:nullptr;
        if(!primary||primary->kind!=EntityKind::Class)return false;
        const auto* target=static_cast<const ClassEntity*>(primary);
        const auto known=same_type_patterns_.find(target);
        const auto* cls=analyzer_.existing_binary_class_specialization(target,first,second);
        const auto* m=cls?cls->templ:nullptr;
        if(known==same_type_patterns_.end()||!known->second.partial||!m||m->pattern!=target||m->dependent||
           m->role!=TemplateRole::Specialization||m->argument_count!=2||!m->arguments||
           m->specialization_location!=n->components[0].location||m->dependent_repeats||
           !same_type(m->arguments[0],first)||!same_type(m->arguments[1],second)||
           m->partial!=(i==j?known->second.partial:nullptr)||m->explicit_instantiation||
           m->extern_instantiation||m->explicit_specialization||m->alias_stand_in||!cls->complete||
           !expected_inherited(t->initializer->expression,cls,same_type_base(cls,i==j),i==j))return false;
        row.traits|=1u<<j;
        ++out_.constant_value_checks;
        ++out_.lookup_identity_checks;
        return true;
    }
    // Replay the constraint through its actual selected classes.
    // The first three matches must be false, the fourth true.  No
    // specialization is needed for the short-circuited fifth arm.
    bool binary_width_predicate(const SpecializationKey& key,const Entity* e) {
        using F=FundamentalType;
        if(!key.primary||key.primary->kind!=EntityKind::Class||key.count!=2||!key.arguments||
           !same_type(key.arguments[0],expansion_.wide))return true;
        const auto* probe=key.arguments[1];
        if(!probe||probe->kind!=TypeKind::Fundamental||probe->cv)return true;
        const F unsigneds[]={F::UnsignedChar,F::UnsignedShortInt,F::UnsignedInt,F::UnsignedLongInt};
        unsigned i=0;
        while(i<4&&probe->fundamental!=unsigneds[i])++i;
        if(i==4||!bits_.predicate)return true;
        const auto* expr=bits_.predicate->definition;
        for(unsigned k=4;k>i;--k) {
            const auto* part=expected_binary(expr,TokenKind::OP_LOR);
            if(!part)return false;
            expr=part->left;
        }
        const auto* slot=i?expected_binary(expr,TokenKind::OP_LOR):nullptr;
        const auto* arm=i?(slot?slot->right:nullptr):expr;
        const auto* n=expected_id(arm);
        if(!n||n->components.size!=4||!invoke_component(n->components[2],2)||
           !bit_unsigned(n->components[2].arguments[1].type,i))return false;
        const auto* scope=invoke_namespace(invoke_namespace(graph_.global,n->components[0]),n->components[1]);
        const auto* entry=scope?graph_.names.find(scope,n->components[2].identifier):nullptr;
        if(!entry||!entry->tag||!entry->tag->entity||entry->tag->entity->kind!=EntityKind::Class)return false;
        if(entry->tag->entity!=key.primary)return true;
        const auto* primary=static_cast<const ClassEntity*>(key.primary);
        const auto found=same_type_patterns_.find(primary);
        const auto* actual=analyzer_.existing_binary_class_specialization(primary,expansion_.wide,probe);
        const auto* m=actual?actual->templ:nullptr;
        const bool equal=i==3;
        if((binary_.width_traits&(1u<<i))||found==same_type_patterns_.end()||!found->second.partial||
           !m||!checked_type(probe)||probe->target!=target_model::Target::Linux||actual!=e||!actual->complete||
           m->role!=TemplateRole::Specialization||m->argument_count!=2||m->arguments!=key.arguments||
           m->pattern!=primary||m->partial!=(equal?found->second.partial:nullptr)||m->dependent||
           m->specialization_location!=n->components[2].location||m->dependent_repeats||
           m->explicit_specialization||m->explicit_instantiation||m->extern_instantiation||
           m->alias_stand_in||!checked_inherited_predicate_value(actual,same_type_base(actual,equal),equal))
            return false;
        binary_.width_traits|=1u<<i;
        ++out_.constant_value_checks;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool binary_width_body(const FunctionEntity* fn,const Binding* input) {
        using K=TokenKind;
        const auto* block=fn->scope->children;
        const auto& body=fn->body->body->items;
        const auto* h=HeadOf(bits_.width);
        bool width=false;
        if(!bits_.predicate||!block||block->kind!=ScopeKind::Block||block->next_sibling||block->directives||
           !bit_count_loop(body,block,h->parameters[0]->name,input,width)||!width)return false;
        const auto* counter=block->bindings;
        const auto* init=bit_local(block,body[0],counter,BitLocal::Counter);
        const auto& loop=static_cast<const ConditionalLoopStmt&>(*body[1]);
        const auto& pair=static_cast<const CompoundStmt&>(*loop.body).items;
        const auto* id=loop.condition.expression;
        const auto* increment=bit_stmt(pair[0]);
        const auto* operand=bit_op(increment,K::OP_INC);
        const auto* update=expected_binary(bit_stmt(pair[1]),K::OP_ASS,ExprKind::Assign);
        const auto* cast=update?bit_cast_expr(update->right):nullptr;
        const auto* shift=cast?expected_binary(cast->operand,K::OP_RSHIFT):nullptr;
        const auto* result=inert_return(body[2]);
        if(!render_value(init)||!int32(init->facts->type)||!render_value(id)||!writer_id(id,input->entity,true)||
           !id->facts->conversion||id->facts->conversion->second!=ValueConversion::Boolean||
           !render_value(increment)||increment->facts->entity||!render_value(operand)||
           !writer_id(operand,counter->entity,true)||!shift||!render_value(update)||update->facts->entity||
           !render_value(update->left)||!writer_id(update->left,input->entity,true)||
           !render_value(cast)||!same_type(cast->facts->type,expansion_.wide)||
           !render_value(shift)||shift->facts->entity||!same_type(shift->facts->type,expansion_.wide)||
           !render_value(shift->left)||!writer_id(shift->left,input->entity,true)||!render_value(shift->right)||
           !render_value(result)||result->facts->entity!=counter->entity||!int32(result->facts->type))return false;
        return true;
    }
    bool binary_definition(const FunctionEntity* f,const FunctionEntity* primary,bool member) {
        if(!f||!primary||!primary->body||!primary->type||!f->body||!f->body->body||f->body->body==primary->body->body||
           f->definition_location!=primary->definition_location||f->name!=primary->name||
           f->parameters!=primary->parameters||f->member!=member||f->constructor!=primary->constructor||
           !f->defined||f->implicit||f->templated||f->template_parameters||!f->instantiated||
           !f->definition_demanded||!f->demand_node||!f->odr_use_observations||f->odr_use_observations==UINT8_MAX||
           f->instantiation!=FactState::Done||!f->is_inline||!f->inline_member||!f->is_constexpr||f->is_consteval||
           f->is_virtual||f->is_operator||f->deleted||f->defaulted||f->destructor||f->c_linkage||f->contracts||
           f->nothrow!=primary->nothrow||f->exception_spec!=primary->exception_spec||f->noexcept_pending||
           f->explicit_object||f->default_arguments||f->noreturn||f->naked||f->used||f->always_inline||
           f->gnu_inline||f->unavailable||f->overloadable||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->scope==nullptr||f->scope->entity!=f||f->scope->kind!=ScopeKind::Function||
           f->scope->directives||f->body->try_block||f->body->reserved_call||f->unanalyzed_body||
           bool(f->body->ctor_initializer)!=f->constructor||graph_.asm_label(f)||graph_.symbol_attributes(f)||
           !explicit_abi_supported(f))return false;
        const auto* t=f->type;
        return checked_type(t)&&t->kind==TypeKind::Function&&!t->cv&&!t->variadic&&
            t->function_cv==primary->type->function_cv&&t->param_count==primary->type->param_count&&
            (!t->param_count||t->params)&&checked_type(t->element)&&!t->element->cv;
    }
    bool binary_cast_body(const FunctionEntity* f,const Binding* b,unsigned index) {
        const auto* arg=f->type->params[0];
        const auto* actual=ArgumentsOf(f);
        if(!binary_scalar(actual[0],index,false)||!binary_scalar(actual[1],index,true)||
           !same_type(f->type->element,actual[0])||arg->kind!=TypeKind::LValueReference||
           !checked_type(arg->element)||arg->element->cv!=kConst||!same_type(arg->element->unqualified,actual[1]))
            return false;
        const auto* body=expansion_block(f->body->body,1);
        const auto* e=body?inert_return((*body)[0]):nullptr;
        if(!render_value(e)||e->facts->entity||!same_type(e->facts->type,actual[0])||
           !bit_builtin(e,HeadOf(bits_.cast)->parameters[0]->name,b->name))return false;
        const auto* operand=static_cast<const BuiltinTraitExpr&>(*bare(e)).operand;
        if(!render_value(operand)||!writer_id(operand,b->entity,true)||
           !same_type(operand->facts->type,arg->element))return false;
        const auto* cv=operand->facts->conversion;
        return cv&&cv->form==ConversionForm::Standard&&cv->first==LvalueTransform::LvalueToRvalue&&
            cv->second==ValueConversion::None&&same_type(cv->result,actual[1]);
    }
    bool binary_bit_instance(const SpecializationKey& key,const Entity* e) {
        const bool width=key.primary==bits_.width;
        const auto* p=width?bits_.width:bits_.cast;
        if(!e||e->kind!=EntityKind::Function||!p||key.count!=(width?1u:2u)||!key.arguments)return false;
        const auto* f=static_cast<const FunctionEntity*>(e);
        const ConstraintPredicate* constraint=nullptr;
        if(!p->scope||!p->scope->bindings||!binary_definition(f,p,false)||f->primary!=p||PatternOf(f)||ArgumentsOf(f)!=key.arguments||
           f->is_static||f->owner!=p->owner||!f->nothrow||!f->exception_spec||f->demands||f->last_demand||
           f->type->param_count!=1||!checked_type(f->type->params[0])||
           !NativeStrictTemplateAudit::constraint(analyzer_,p,constraint)||!constraint||
           constraint!=f->constraint_predicate||!inert_functions_.contains(p)||
           inert_functions_.at(p).role!=InertRole::BitAlgorithm)return false;
        const auto* input=f->scope->bindings;
        if(!input||input->next||!input->name||input->name!=p->scope->bindings->name||
           !exchange_parameter(f->scope,input,input->name,f->type->params[0]))return false;
        if(width) {
            if(binary_.width||!binary_scalar(key.arguments[0],1,false)||!int32(f->type->element)||
               !same_type(input->type,expansion_.wide)||!binary_width_body(f,input))return false;
            binary_.width=f;
        }else {
            const unsigned i=binary_index(key.arguments[1]);
            if(i>1||binary_.instances[i].cast||!binary_cast_body(f,input,i))return false;
            binary_.instances[i].cast=f;
        }
        return binary_.checked_bits.insert(f).second;
    }
    bool binary_field_binding(BinaryMethods& record,const Binding* b) {
        const auto* c=record.instance;
        const auto* m=c->members;
        if(!b||!m||m->next||m->packed||m->bit_field||m->overlapping||m->ordinal||m->offset||
           m->access!=Access::Public||b->name!=binary_.raw->name||b->kind!=BindingKind::Variable||
           !b->entity||b->entity->kind!=EntityKind::Variable||m->variable!=b->entity)return false;
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(!v->member||v->data_member!=m||v->alignment_request||v->is_static||v->bit_field||v->is_mutable||
           v->is_thread_local||v->is_extern||v->is_constexpr||v->is_constinit||v->constructor||
           v->member_initializer||!same_type(v->type,record.storage))return false;
        record.raw=v;
        return true;
    }
    bool binary_method_binding(BinaryMethods& record,const Binding* b,unsigned i) {
        const auto* c=record.instance;
        const auto* primary=binary_.methods[i];
        const auto* f=function(b);
        const auto* slot=graph_.names.find(c->scope,b->name);
        if(!binary_definition(f,primary,true)||f->primary||PatternOf(f)!=primary||ArgumentsOf(f)||
           f->constraint_predicate||f->is_static!=(i<7)||f->has_implicit_object()!=(i>=7)||
           f->owner!=c->scope||f->scope->parent!=c->scope||f->is_explicit!=(i==8)||
           !slot||slot->value!=b||!slot->functions||slot->functions->next||slot->functions->binding!=b)return false;
        const auto* result=i==4||i==5||i==6||i==10?record.storage:primary->type->element;
        if(!same_type(f->type->element,result)||!expansion_block(f->body->body,i==8?0:1)||
           (i==8?!same_type(f->type->params[0],record.number):f->scope->bindings!=nullptr)||
           !binary_.selected.insert(f).second)return false;
        record.methods[i]=f;
        return true;
    }
    bool binary_group(const SpecializationKey& key,const Entity* e) {
        if(!e||e->kind!=EntityKind::Class||key.count!=1||!key.arguments)return false;
        const auto* c=static_cast<const ClassEntity*>(e);
        const auto* m=c->templ;
        const unsigned formed=render_binary_forms(c);
        if(!m||!formed||!checked_type(key.arguments[0])||formed!=unsigned(m->dependent_repeats)+1||
           key.arguments!=m->arguments||
           m->argument_count!=1||m->pattern!=rounding_.binary||m->role!=TemplateRole::Specialization||
           m->partial||m->definition||m->explicit_instantiation||m->explicit_specialization||
           m->extern_instantiation||m->alias_stand_in||!checked_type(c->type)||ClassOf(c->type)!=c||
           c->type->cv||c->owner!=m->pattern->owner||c->name!=m->pattern->name)return false;
        if(m->dependent) {
            // Nested hex template after owner substitution: T rebinds
            // at depth zero, distinct from the primary's depth one.
            if(binary_.rebound||formed>2||!m->primary_arguments||c->complete||c->members||c->scope||
               c->layout!=FactState::NotStarted||m->definition_state!=FactState::NotStarted||
               key.arguments[0]->kind!=TypeKind::TemplateParameter||
               !same_type(key.arguments[0],binary_.parameter->type))return false;
            binary_.rebound=c;
            return true;
        }
        const auto* arg=key.arguments[0];
        const unsigned index=binary_index(arg);
        if(formed!=5||index>1||!binary_scalar(arg,index,true)||m->primary_arguments||
           m->definition_state!=FactState::Done||!c->complete||!c->scope||c->scope->entity!=c||
           c->scope->kind!=ScopeKind::Class||c->scope->directives||c->key!=TokenKind::KW_STRUCT||
           !c->user_declared_constructor||c->declared_copy_kinds||c->inherits_constructors||c->alignment_request||
           c->bases||c->base_count||c->dependent_bases||c->dynamic||c->polymorphic||c->is_final||c->storage||
           c->contains_volatile_or_union||c->has_conversion_functions||c->pack||c->packed||c->may_alias||
           c->member_count!=1||c->members_initialized||c->layout!=FactState::NotStarted||
           c->default_constructor||!c->copy_constructor||!rendering_.copies.contains(c->copy_constructor))return false;
        for(const auto* f:{c->move_constructor,c->copy_assignment,c->move_assignment,c->destructor})
            if(f&&(!f->implicit||f->deleted||!f->trivial||f->used||f->owner!=c->scope||f->definition_demanded||
                   f->odr_use_observations||f->demand_node||f->demands))return false;
        auto& row=binary_.instances[index];
        if(row.instance)return false;
        row.instance=c;
        row.number=arg;
        row.storage=index?expansion_.wide:expansion_.word;
        const auto* b=c->scope->bindings;
        for(unsigned i=0;i<15;++i) {
            if(i==1)continue;
            if(!b||!b->entity||!b->name||b->name!=b->entity->name||b->declared_in!=c->scope||
               b->entity->owner!=c->scope||b->access!=Access::Public||b->hidden||b->invisible||
               b->introduced_by_using||!binding_identity(b)||!same_type(b->type,b->entity->type))return false;
            if(!i) {
                if(b->name!=binary_.bits->name||b->kind!=BindingKind::TypeAlias||
                   b->entity->kind!=EntityKind::Typedef||b->aligned_alias||!same_type(b->type,row.storage)||
                   !same_type(checked_remove_pointer_member(c,b->name),row.storage))return false;
            }else if(i==7) {
                if(!binary_field_binding(row,b))return false;
            }else if(!binary_method_binding(row,b,i))return false;
            b=b->next;
        }
        return !b;
    }
    bool binary_call(const FunctionEntity* caller,const Expr* e,const FunctionEntity* target,bool cast) {
        if(!e||!e->facts||!caller||!target||writer_selected(e)!=target||e->kind!=ExprKind::Call||
           e->facts->category!=ValueCategory::PRValue||!same_type(e->facts->type,target->type->element)||
           binary_.calls.size()>=34)return false;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* name=call.callee;
        const auto* tag=name?name->facts:nullptr;
        const bool member=target->has_implicit_object();
        const uint32_t implicit=member?uint32_t(kImplicitThis):0;
        const uint32_t carried=kDependentUse|kValueDependentUse;
        if(call.arguments.size!=unsigned(cast)||!tag||tag->entity!=target||name->adl_only||
           name->explicit_c_extension||(e->facts->flags&~carried)!=(implicit|kDirectCall)||
           (tag->flags&~carried)!=(implicit|(member?uint32_t(kBoundMember):0))||
           (!cast&&!unqualified_id(name,target->name)))return false;
        const auto* ref=tag->conversion;
        if(member) {
            const auto* c=target->owner->entity;
            if(!ref||ref->form!=ConversionForm::Reference||!ref->implicit_object||ref->temporary||
               ref->ambiguous||ref->argument||ref->constructor||ref->after||!checked_type(ref->result)||
               ref->result->cv!=kConst||ref->result->kind!=TypeKind::Class||ClassOf(ref->result)!=c||
               caller->owner!=target->owner||!caller->has_implicit_object())return false;
        }else if(ref||tag->category!=ValueCategory::LValue)return false;
        const auto* cv=e->facts->conversion;
        if(cv&&(cv->form!=ConversionForm::Standard||cv->argument||cv->constructor||cv->after||
                cv->ambiguous||cv->temporary||cv->first!=LvalueTransform::None||
                (cv->second!=ValueConversion::None&&cv->second!=ValueConversion::IntegralConversion&&
                 cv->second!=ValueConversion::Boolean)))return false;
        binary_.calls.push_back({caller,target,true,e});
        return true;
    }
    bool binary_selected_term(const BinaryMethods& row,const FunctionEntity* f,const Expr* e,
                              const ExpansionTerm*& next,const ExpansionTerm* end) {
        using P=Part;
        e=bare(e);
        if(next==end||!e||!step(e->location)||e->explicit_c_extension||e->adl_only)return false;
        const auto& node=*next++;
        const auto p=node.part;
        if(node.kind==ExpansionTerm::Name&&p>=P::Fraction&&p<=P::BinaryExponent) {
            const unsigned ids[]={2,3,4,5,6,10,11};
            return binary_call(f,e,row.methods[ids[unsigned(p)-unsigned(P::Fraction)]],false);
        }
        if(!render_value(e))return false;
        if(node.kind==ExpansionTerm::Literal)return expected_literal(e,node.text);
        if(node.kind==ExpansionTerm::Operation) {
            const auto* x=expected_binary(e,node.op);
            return x&&!x->alternative&&!e->facts->entity&&
                binary_selected_term(row,f,x->left,next,end)&&binary_selected_term(row,f,x->right,next,end);
        }
        if(p==P::Raw)return writer_id(e,row.raw,true)&&(e->facts->flags&kImplicitThis)&&
            e->facts->type->cv==kConst&&same_type(e->facts->type->unqualified,row.storage);
        if(e->facts->entity)return false;
        if(p==P::ByteSize)return bit_size(e,binary_.parameter->name)&&
            !static_cast<const SizeofExpr*>(e)->operand&&
            same_type(e->facts->type,decimal_.size)&&e->facts->value==(binary_index(row.number)?8u:4u);
        if(p==P::Select) {
            if(e->kind!=ExprKind::Conditional)return false;
            const auto& x=static_cast<const ConditionalExpr&>(*e);
            return binary_selected_term(row,f,x.condition,next,end)&&
                binary_selected_term(row,f,x.then_expr,next,end)&&binary_selected_term(row,f,x.else_expr,next,end);
        }
        if(p==P::Complement)return binary_selected_term(row,f,bit_op(e,TokenKind::OP_COMPL),next,end);
        if(e->kind!=ExprKind::FunctionalCast)return false;
        const auto& x=static_cast<const FunctionalCastExpr&>(*e);
        if(x.compound_type||x.compound_storage||x.list()||x.arguments.size!=1||x.type.size!=1)return false;
        if(p==P::BitOne)
            return view_named(x.type[0],binary_.bits->name)&&same_type(e->facts->type,row.storage)&&
                expected_literal(x.arguments[0],"1")&&render_value(x.arguments[0]);
        return p==P::ToInt&&int32(e->facts->type)&&search_word(x.type[0],TokenKind::KW_INT)&&
            binary_selected_term(row,f,x.arguments[0],next,end);
    }
    bool binary_rule(const ExpansionFrame& env,const Expr* e,const BinaryMethods* row,ExpansionRule rule) {
        if(!row)return expansion_expr(env,e,rule);
        const auto* next=rule.begin();
        return binary_selected_term(*row,env.f,e,next,rule.end())&&next==rule.end();
    }
    bool binary_numeric(const BinaryMethods& row,const Expr* e,bool digits) {
        const auto* sub=expected_binary(e,TokenKind::OP_MINUS);
        if(!sub||sub->alternative||!render_value(e)||e->facts->entity||
           !expected_literal(sub->right,"1")||!render_value(sub->right)||!render_value(sub->left))return false;
        const auto* v=sub->left->facts->entity;
        if(!numeric_read(sub->left,v))return false;
        const auto* owner=static_cast<const ClassEntity*>(v->owner->entity);
        const auto* t=owner->templ;
        return t&&t->pattern==fp_traits_[0].family&&t->argument_count==1&&t->arguments&&
            same_type(t->arguments[0],row.number)&&fp_numeric_value(owner,v->name,
                digits?FpNumeric::Digits:FpNumeric::MaxExponent,!binary_index(row.number));
    }
    bool binary_selected_constructor(const BinaryMethods& row) {
        const auto* f=row.methods[8];
        const auto* arg=f->scope->bindings;
        const auto& fields=f->body->ctor_initializer->initializers;
        if(!arg||!arg->name||arg->next||!f->parameters||!f->parameters->parameters[0]||
           !probe_name(f->parameters->parameters[0]->declarator,arg,f->scope,false)||
           !exchange_parameter(f->scope,arg,arg->name,row.number)||fields.size!=1)return false;
        const auto& init=fields[0];
        if(init.braced||init.list||init.pack||init.arguments.size!=1||
           !expected_param_name(init.name,row.raw->name)||!binary_call(f,init.arguments[0],row.cast,true))return false;
        const auto& call=static_cast<const CallExpr&>(*init.arguments[0]);
        const auto* n=expected_id(call.callee);
        const auto* value=call.arguments[0];
        if(!n||n->last().identifier!=bits_.cast->name||!invoke_component(n->last(),1)||
           !selector_written_type_arg(n->last().arguments[0],binary_.bits->name)||
           !writer_id(value,arg->entity,true)||!render_value(value)||!same_type(value->facts->type,row.number))
            return false;
        const auto* cv=value->facts->conversion;
        return cv&&cv->form==ConversionForm::Reference&&same_type(cv->target,row.cast->type->params[0]);
    }
    bool binary_bodies(const BinaryMethods& row,unsigned i) {
        if(!row.instance)return !row.choice&&!row.cast&&!row.traits;
        if(row.traits!=3||!row.choice||!row.cast||!row.raw||!binary_.width||
           !binary_scalar(row.storage,i,false)||!binary_scalar(row.number,i,true))return false;
        for(unsigned n=2;n<15;++n) {
            if(n==7)continue;
            if(n==8) {
                if(!binary_selected_constructor(row))return false;
                continue;
            }
            const auto* f=row.methods[n];
            const auto* e=inert_return(f->body->body->items[0]);
            if(f->scope->bindings||!e||(n<=3?!binary_numeric(row,e,n==2):!binary_expression(e,n,&row)))
                return false;
        }
        return true;
    }
    // Alias substitutions can hit the same canonical conditional
    // without another class formation.  Count the actual alias head,
    // including the shared pointer-removal projection already checked.
    bool binary_alias_count(unsigned concrete) {
        if(!binary_.alias||!binary_.alias->head||!binary_.choice||!binary_.choice->templ)return false;
        unsigned requests=1u+concrete;
        for(const auto& [source,shape]:remove_pointer_patterns_) {
            if(!step(UINT32_MAX))return false;
            if(shape.selector!=binary_.choice->templ->pattern)continue;
            const auto* spec=source->templ->definition;
            if(!spec||spec->members.size!=1||!spec->members[0]||spec->members[0]->kind!=DeclKind::Alias)return false;
            const auto* name=transform_name(static_cast<const AliasDecl&>(*spec->members[0]).type);
            const auto* entry=name?graph_.names.find(source->owner,name->last().identifier):nullptr;
            if(!entry||!entry->type||entry->type->entity!=binary_.alias||++requests>=UINT8_MAX)return false;
        }
        return binary_.alias->head->alias_requests==requests;
    }
    // Only the actual direct calls in the selected formatting bodies
    // permit the unsigned-width concept to have an evaluation. All
    // normalizations and other keys remain outside the dormant rule.
    const ConceptEntity* binary_width_concept() const {
        if(!rendering_.clients.empty()&&bits_.width)
            for(const auto& edge:rendering_.edges)
                if(edge.target&&edge.target->primary==bits_.width)return bits_.predicate;
        return nullptr;
    }
    bool binary_constraint_requests() {
        const auto* observed=analyzer_.native_constraint_uses();
        const auto* width=binary_.width;
        const auto* pred=binary_width_concept();
        if(!observed||observed->size()>budget_||!pred||!width||!width->constraint_predicate||
           !concepts_.identities.contains(pred)||!bits_.cast)return false;
        budget_-=observed->size();
        const auto* guard=width->constraint_predicate;
        const auto* cast=NativeStrictTemplateAudit::dormant_condition(analyzer_,HeadOf(bits_.cast));
        const auto* qualified=NativeStrictTemplateAudit::satisfied(analyzer_,budget_,pred,ArgumentsOf(width),1);
        if(!cast||cast==guard||!qualified||guard->type_constraint_count!=1||
           !guard->type_constraints||!guard->type_constraints[0].name)return false;
        const auto location=guard->type_constraints[0].name->location;
        // Function predicate requests use the compiler's zero location.
        // Each must have one uniquely identified caller and one reviewed
        // direct call of the matching specialization in that caller.
        struct Ticket {
            const FunctionEntity* caller;
            const ConstraintPredicate* predicate;
            const ConceptEvaluation* evaluation;
        };
        std::vector<Ticket> pending;
        for(const auto* f:binary_.checked_bits) {
            const auto* p=f==width?guard:cast;
            const auto* q=NativeStrictTemplateAudit::satisfied(analyzer_,budget_,p,ArgumentsOf(f),f==width?1:2);
            if(!q||f->constraint_predicate!=p)return false;
            const auto& calls=f==width?rendering_.edges:binary_.calls;
            for(const auto& call:calls) {
                if(call.target!=f)continue;
                if(!call.caller||!call.expression||!call.call||pending.size()>=4)return false;
                for(const auto& known:pending)
                    if(known.caller==call.caller&&known.predicate==p)return false;
                pending.push_back({call.caller,p,q});
            }
        }
        // A miss on the width guard evaluates its sole type constraint
        // immediately. A later hit shares that exact evaluation and must
        // not cause a second concept-id, even if the key is identical.
        bool first=true,nested=false;
        for(const auto& use:*observed) {
            if(nested) {
                if(use.predicate!=pred||use.evaluation!=qualified||use.caller||
                   use.location!=location||use.hit)return false;
                nested=false;
                continue;
            }
            if(use.predicate==pred)return false;
            if(use.predicate!=guard&&use.predicate!=cast)continue;
            if(use.location||!use.caller||use.hit!=(use.predicate==guard&&!first))return false;
            bool matched=false;
            for(auto& ticket:pending) {
                if(ticket.caller!=use.caller||ticket.predicate!=use.predicate||
                   ticket.evaluation!=use.evaluation)continue;
                ticket=pending.back();
                pending.pop_back();
                matched=true;
                break;
            }
            if(!matched)return false;
            if(first&&use.predicate==guard) {
                first=false;
                nested=true;
            }
            ++out_.lookup_identity_checks;
        }
        return !first&&!nested&&pending.empty();
    }
    bool binary_calls_finish() {
        if(!binary_.rebound)return !binary_width_concept()&&rendering_.forms.empty()&&binary_.selected.empty()&&binary_.checked_bits.empty();
        const unsigned count=unsigned(binary_.instances[0].instance!=nullptr)+unsigned(binary_.instances[1].instance!=nullptr);
        if(!binary_alias_count(count)||
           binary_.width_traits!=(count?15u:0u)||rendering_.forms.size()!=1u+count||binary_.checked_bits.size()!=count+unsigned(count!=0)||
           binary_.selected.size()!=12u*count||!binary_bodies(binary_.instances[0],0)||
           !binary_bodies(binary_.instances[1],1)||binary_.calls.size()!=17u*count)return false;
        ViewSet all=binary_.selected;
        for(const auto* op:binary_.checked_bits)if(!all.insert(op).second)return false;
        if(all.empty())return !binary_width_concept();
        if(!binary_constraint_requests())return false;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||uses->size()>budget_)return false;
        budget_-=uses->size();
        std::unordered_map<const FunctionEntity*,ViewSet> demands;
        std::unordered_map<const FunctionEntity*,unsigned> incoming;
        for(const auto& edge:*uses) {
            if(!all.contains(edge.caller)) {
                if(all.contains(edge.target)) {
                    if(!render_observed(edge))return false;
                    ++incoming[edge.target];
                }
                continue;
            }
            if(!edge.expression||!all.contains(edge.target))return false;
            bool found=false;
            for(auto& expected:binary_.calls) {
                if(!step(UINT32_MAX))return false;
                if(!render_same(expected,edge))continue;
                ++incoming[edge.target];
                demands[edge.caller].insert(edge.target);
                expected=binary_.calls.back();
                binary_.calls.pop_back();
                found=true;
                break;
            }
            if(!found)return false;
        }
        if(!binary_.calls.empty())return false;
        for(const auto* node=graph_.root_demands;node;node=node->next)
            if(!step(UINT32_MAX)||!node->function||all.contains(node->function))return false;
        for(const auto* f:all) {
            if(!incoming[f]||incoming[f]!=f->odr_use_observations||
               !view_demand_list(f->demands,demands[f],false))return false;
            out_.dormant_decimal_methods.push_back(f);
        }
        return true;
    }
