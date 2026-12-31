// SPDX-License-Identifier: Apache-2.0
// A declaration-only family with a discriminated union and an integral
// partial. Observe pattern identity and the *already formed* dependent
// keys. Never ask for a layout, candidate selection or constraint result.
// In particular, accepting the patterns cannot authorize construction,
// dereference, an unchecked access or an exception path.
    struct DormantOptional {
        const ClassEntity *primary=nullptr,*formation=nullptr,*partial=nullptr;
        const ClassEntity *owner_test=nullptr,*array_test=nullptr,*storage=nullptr;
        const ClassEntity *empty_tag=nullptr,*place_tag=nullptr;
        const ClassEntity* leaf=nullptr;
        const Identifier* has_value=nullptr;
        const Scope* detail=nullptr;
        unsigned directions=0;
        bool owner_defined=false,exceptions=false;
        NativeStrictTemplateAudit::Formations forms;
        std::unordered_set<const Entity*> members;
    } opt_;
    bool opt_formation(const ClassEntity* primary,const ClassEntity* c,unsigned loc,unsigned repeats) {
        const auto* f=c?c->templ:nullptr;
        if(!primary||!f||f->pattern!=primary||f->role!=TemplateRole::Specialization||!f->dependent||
           !f->arguments||f->argument_count!=1||!checked_type(f->arguments[0])||
           f->partial||f->definition||f->definition_parameters||f->definition_state!=FactState::NotStarted||
           f->alias_stand_in||f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||
           f->specialization_location!=loc||f->dependent_repeats!=repeats||c->complete||c->scope||
           c->layout!=FactState::NotStarted||c->members||c->bases||c->member_count||
           c->owner!=primary->owner||c->name!=primary->name||!checked_type(c->type)||
           analyzer_.existing_unary_class_specialization(primary,f->arguments[0])!=c)return false;
        return opt_.forms.emplace(c,repeats).second;
    }
    bool opt_forward(const TemplateDecl& t,const Scope* owner,const DeclSpecifier& spec) {
        const auto* n=spec.name;
        if(opt_.primary||spec.keyword!=TokenKind::KW_CLASS||!plain_name(n)||n->qualified())return false;
        const auto* c=alloc_tag(owner,n->last().identifier);
        const auto* f=c?c->templ:nullptr;
        const auto* h=f?f->head:nullptr;
        if(!h||!h->parameters||h->count!=1||!h->parameters[0]||!f->partials||!f->partials->templ||
           f->partials->templ->next_partial||f->partials->templ->pattern!=c||
           !f->definition||!f->definition_parameters||!c->complete||c->member_count!=2||
           c->key!=TokenKind::KW_CLASS||f->role!=TemplateRole::Template||f->pattern||f->partial_positions||
           !probe_head(t,h,h->parameters[0]->owner,owner))return false;
        if(f->definition->members.size!=45&&f->definition->members.size!=49)return false;
        const auto* form=analyzer_.existing_unary_class_specialization(c,h->parameters[0]->type);
        if(!form||!inert_class_templates_.insert(c).second)return false;
        opt_.primary=c;
        opt_.formation=form;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool opt_predicate(const ClassEntity* c,const Name* n) {
        const auto* f=c->templ;const auto* p=f->head->parameters[0];
        const auto* target=opt_.primary;
        if(opt_.owner_test||c->owner->parent!=allocator_rt()||!invoke_component(n->last(),1)||
           !element_namespace(f->definition_parameters,n,target->owner,1)||
           !selector_written_type_arg(n->last().arguments[0],p->name)||!invoke_tag(target,target->owner,n->last())||
           !opt_formation(target,opt_.formation,n->last().location,2)||
           !same_type(opt_.formation->templ->arguments[0],p->type)||
           !inert_class_templates_.insert(f->pattern).second)return false;
        opt_.owner_test=f->pattern;
        opt_.detail=c->owner;
        return true;
    }
    // Observe every constraint expression without normalizing it.
    bool opt_head(const TemplateDecl& t,const TemplateHead* h,const Scope* scope,const Scope* owner,
                  unsigned count,bool pack,bool constrained) {
        if(!h||h->count!=count||!h->parameters||h->trailing_pack+unsigned(pack)!=count||
           h->argument_defaults||!scope||scope->kind!=ScopeKind::TemplateParameters||scope->parent!=owner||
           scope->directives||!t.parameters||t.parameters->parameters.size!=count||
           bool(TemplateConstraint(t))!=constrained)return false;
        const auto* q=NativeStrictTemplateAudit::dormant_condition(analyzer_,h);
        if(bool(q)!=constrained||(q&&(q->normalized||q->normalization_state!=FactState::NotStarted||
           q->type_constraint_count||q->definition!=TemplateConstraint(t)||q->head!=h)))return false;
        if(q)opt_.members.insert(q);
        for(unsigned i=0;i<count;++i) {
            const auto* p=h->parameters[i];const auto* a=t.parameters->parameters[i];
            if(!p||!a||p->index!=i||!p->name||p->owner!=scope||p->non_type||p->template_template||
               !p->canonical||p->name!=a->name||p->pack!=a->pack||p->pack!=(i>=h->trailing_pack)||
               a->kind!=TemplateParameterKind::Type||!checked_type(p->type)||p->type->kind!=TypeKind::TemplateParameter||
               a->default_type||a->default_value||(h->defaults&&h->defaults[i])||
               (h->default_values&&h->default_values[i]))return false;
        }
        return true;
    }
    // Bind an occurrence of predicate<arg>::value to an already checked,
    // Boolean class family. A declaration cannot add a hidden overload or
    // request even one additional dependent template-id with the same key.
    const NameComponent* opt_test(const Expr* e,const Scope* from,const Scope* target,
                                  unsigned arity,const ClassEntity*& family) {
        const auto* n=expected_id(e);
        const unsigned depth=target==opt_.detail?3:2;
        if(!n||!element_namespace(from,n,target,depth,2)||n->last().kind!=NameComponentKind::Identifier||
           n->last().has_arguments||n->last().template_keyword)return nullptr;
        const auto& x=n->components[depth];
        if(!invoke_component(x,arity))return nullptr;
        family=alloc_tag(target,x.identifier);
        if(!family)return nullptr;
        const auto* base=same_type_base(family,false);
        return base&&base->templ&&n->last().identifier==trivial_copy_value_member(base->templ->pattern)?&x:nullptr;
    }
    const VariableEntity* initialized_private_field(const ClassEntity* c,const Decl* d,const DataMember* m) {
        if(!d||d->kind!=DeclKind::Simple||!step(d->location))return nullptr;
        const auto& s=static_cast<const SimpleDecl&>(*d);
        if(s.attributes||s.decomposition||s.declarators.size!=1)return nullptr;
        const auto& x=s.declarators[0];
        const auto* b=x.declared;
        if(!x.initializer||!x.initializer->expression||x.initializer->expression->facts||
           !probe_name(x.declarator,b,c->scope,false)||!binding_identity(b)||b->access!=Access::Private||
           b->kind!=BindingKind::Variable||!b->entity||b->entity->kind!=EntityKind::Variable)return nullptr;
        const auto* e=graph_.names.find(c->scope,b->name);
        const auto* v=static_cast<const VariableEntity*>(b->entity);
        if(!e||e->value!=b||!b->name||v->name!=b->name||v->owner!=c->scope||
           v->member!=bool(m)||v->is_static==bool(m)||v->is_constexpr==bool(m)||v->is_mutable||
           v->member_initializer!=x.initializer||v->alignment_request||v->data_member!=m||
           v->is_thread_local||v->constructor||!checked_type(v->type)||
           (m&&(m->variable!=v||m->access!=Access::Private||m->packed||m->overlapping||m->bit_field)))return nullptr;
        return v;
    }
    const VariableEntity* opt_field(const ClassEntity* c,const Decl* d,const DataMember* m) {
        const auto* v=initialized_private_field(c,d,m);
        return v&&opt_.members.insert(v).second?v:nullptr;
    }
    static bool opt_bool(const Type* t,bool constant=false) {
        return t&&t->kind==TypeKind::Fundamental&&t->cv==(constant?kConst:0)&&t->fundamental==FundamentalType::Bool;
    }
    bool opt_flags(const ClassEntity* c,const ClassSpecifier& w,const Identifier* p) {
        const auto* bounds=expected_binary(alloc_condition(w.members[1]),TokenKind::OP_LAND);
        const auto* size=bounds?expected_binary(bounds->left,TokenKind::OP_LE):nullptr;
        if(!size||!expected_literal(size->right,"1024")||!alloc_extent(size->left,p)||
           !expected_size_pattern(bounds->right,p,true))return false;
        const Identifier* flags[4]{};
        for(unsigned i=0;i<4;++i) {
            const auto* v=opt_field(c,w.members[i+2],nullptr);
            if(!v||!opt_bool(v->type,true)||v->constant!=ConstantState::Unknown||
               v->member_initializer->kind!=InitializerKind::Assign)return false;
            const auto* trait=invoke_trait(v->member_initializer->expression,
                i<2?GnuTrait::IsConstructible:GnuTrait::IsAssignable,2);
            if(!trait||(i<2?!expected_param_name(transform_name(trait->types[0]),p):
                 !expected_written_ref(trait->types[0],p,false)))return false;
            const auto* a=trait->types[1];
            if(i%2?!expected_written_ref(a,p,true):!a||a->specifiers.size!=1||
               a->specifiers[0].kind!=DeclSpecKind::Name||!expected_param_name(a->specifiers[0].name,p)||
               !cast_reference_declarator(a->declarator,TokenKind::OP_LAND,true,false))return false;
            flags[i]=v->name;
        }
        const auto* all=expected_binary(alloc_condition(w.members[6]),TokenKind::OP_LAND);
        const auto* both=all?expected_binary(all->left,TokenKind::OP_LAND):nullptr;
        const auto* build=both?expected_binary(both->left,TokenKind::OP_LOR):nullptr;
        const auto* assign=both?expected_binary(both->right,TokenKind::OP_LOR):nullptr;
        const auto* skip=assign?expected_binary(assign->left,TokenKind::OP_LOR):nullptr;
        return build&&skip&&expected_param_name(expected_id(slot_unary(build->left,TokenKind::OP_LNOT)),flags[0])&&
            expected_param_name(expected_id(slot_unary(skip->left,TokenKind::OP_LNOT)),flags[0])&&
            expected_param_name(expected_id(slot_unary(skip->right,TokenKind::OP_LNOT)),flags[2])&&
            exchange_trait(build->right,p,GnuTrait::IsNothrowConstructible)&&
            exchange_trait(assign->right,p,GnuTrait::IsNothrowAssignable)&&
            exchange_trait(all->right,p,GnuTrait::IsNothrowDestructible);
    }
    bool opt_cv(const TemplateArgument& value,const Scope* from,const Identifier* p) {
        const auto* cv=value.type?transform_name(value.type):expected_id(value.expression);
        if(!cv||!element_namespace(from,cv,allocator_rt(),2)||!invoke_component(cv->last(),1)||
           !selector_written_type_arg(cv->last().arguments[0],p))return false;
        const auto* q=graph_.names.find(allocator_rt(),cv->last().identifier);
        auto it=transform_forward_aliases_.find(q?q->type:nullptr);
        if(it==transform_forward_aliases_.end()||!cv_compositions_.contains(it->second)||
           cv_compositions_.at(it->second).ref_first)return false;
        return true;
    }
    bool opt_storage(const ClassEntity* c,const ClassSpecifier& w,const TemplateParameterEntity* p) {
        const auto* from=c->scope;
        const auto* field=slot_field(c,w.members[7],c->members,Access::Private);
        if(!field||field->type->kind!=TypeKind::Class)return false;
        const auto* form=ClassOf(field->type);
        const auto* storage=form&&form->templ?form->templ->pattern:nullptr;
        const auto& s=static_cast<const SimpleDecl&>(*w.members[7]);
        const auto* n=s.specifiers.size==1&&s.specifiers[0].kind==DeclSpecKind::Name?s.specifiers[0].name:nullptr;
        if(!storage||!inert_class_templates_.contains(storage)||storage->key!=TokenKind::KW_UNION||
           storage->owner!=opt_.detail||!storage->templ||!storage->templ->definition||
           storage->templ->definition->members.size!=4||!element_namespace(from,n,opt_.detail,3)||
           !invoke_component(n->last(),1)||!selector_written_type_arg(n->last().arguments[0],p->name)||
           !invoke_tag(storage,opt_.detail,n->last())||!opt_formation(storage,form,n->last().location,0)||
           !same_type(form->templ->arguments[0],p->type))return false;
        opt_.storage=storage;
        const Expr* expr=alloc_condition(w.members[0]);
        const ClassEntity* family=nullptr;
        for(unsigned i=4;i>0;--i) {
            const auto* term=expected_binary(expr,TokenKind::OP_LAND);
            if(!term)return false;
            const auto* arg=i==1?term->right:slot_unary(term->right,TokenKind::OP_LNOT);
            const auto* x=opt_test(arg,from,i==4?opt_.detail:allocator_rt(),i==4?1:2,family);
            if(!x||!selector_written_type_arg(x->arguments[0],p->name))return false;
            if(i==4) {
                const auto* a=analyzer_.existing_unary_class_specialization(family,p->type);
                if(!array_declarations_.contains(family)||!opt_formation(family,a,x->location,0))return false;
                opt_.array_test=family;
            }else {
                if(!same_type_patterns_.contains(family)||!same_type_patterns_.at(family).partial)return false;
                const auto& value=x->arguments[1];
                if(i==1) {
                    if(!opt_cv(value,from,p->name))return false;
                }else {
                    const auto* tag=i==2?opt_.empty_tag:opt_.place_tag;
                    if(!tag||!selector_written_type_arg(value,tag->name)||
                       !element_lookup(from,c->owner,tag->name,x->location))return false;
                }
            }
            expr=term->left;
        }
        const auto* name=expected_id(slot_unary(expr,TokenKind::OP_LNOT));
        if(!name||!element_namespace(from,name,allocator_rt(),2,2))return false;
        const auto& test=name->components[2];
        if(!invoke_component(test,1)||!selector_written_type_arg(test.arguments[0],p->name))return false;
        const auto it=reference_or_patterns_.find(alloc_tag(allocator_rt(),test.identifier));
        return it!=reference_or_patterns_.end()&&name->last().identifier==trivial_copy_value_member(it->second.bool_primary);
    }
    struct OptionalRecord {
        const ClassEntity* cls;
        const VariableEntity* engaged;
        const VariableEntity* data;
        const TemplateParameterEntity* param;
        // Bound methods indexed by the two checked declaration layouts;
        // 49 is the maximum, with all four throwing accessors present.
        const FunctionEntity* methods[49]{};
        unsigned constructors=0,friends=0;
        bool integral=false,exceptions=false;
    };
    // Two written converting constructors share one remove-cvref result.
    // The two heterogeneous comparisons share a second predicate key.
    bool opt_constraint(const TemplateDecl& t,const FunctionEntity* f,bool converting,bool first) {
        const Expr* e=bare(TemplateConstraint(t));
        unsigned conjunctions=0;
        while(const auto* op=expected_binary(e,TokenKind::OP_LAND)) {
            if(++conjunctions>4||!step(op->location))return false;
            e=bare(op->left);
        }
        const auto* h=HeadOf(f);
        const auto* p=h->parameters[converting?0:1];
        if(conjunctions!=(converting?(first?4:3):2))return false;
        const ClassEntity* test=nullptr;
        const auto* call=opt_test(slot_unary(e,TokenKind::OP_LNOT),f->template_parameters,opt_.detail,1,test);
        if(!call||test!=opt_.owner_test)return false;
        const auto& a=call->arguments[0];
        const Type* input=p->type;
        if(converting) {
            const auto* n=a.type?transform_name(a.type):expected_id(a.expression);
            if(!n||!element_namespace(f->template_parameters,n,allocator_rt(),2)||!invoke_component(n->last(),1)||
               !selector_written_type_arg(n->last().arguments[0],p->name))return false;
            const auto* entry=graph_.names.find(allocator_rt(),n->last().identifier);
            const auto* b=entry?entry->type:nullptr;
            auto it=transform_forward_aliases_.find(b);
            if(!b||!b->entity||b->entity->kind!=EntityKind::AliasTemplate||it==transform_forward_aliases_.end()||
               !cv_compositions_.contains(it->second)||!cv_compositions_.at(it->second).ref_first)return false;
            input=NativeStrictTemplateAudit::existing_alias(analyzer_,static_cast<const AliasTemplateEntity*>(b->entity),p->type);
            if(!input)return false;
        }else if(!selector_written_type_arg(a,p->name))return false;
        const auto* form=analyzer_.existing_unary_class_specialization(test,input);
        return first?opt_formation(test,form,call->location,1):form&&opt_.forms.contains(form);
    }
    const FunctionEntity* opt_function(const Decl* d,OptionalRecord* row,bool hidden,bool priv) {
        if(!d||!step(d->location))return nullptr;
        const auto* t=d->kind==DeclKind::Template||d->kind==DeclKind::ConstrainedTemplate?
            static_cast<const TemplateDecl*>(d):nullptr;
        if(t)d=t->declaration;
        const auto* owner=row?row->cls->scope:opt_.primary->owner;
        const Binding* b=nullptr;
        const FunctionBody* body=nullptr;
        const Initializer* init=nullptr;
        if(!d)return nullptr;
        if(d->kind==DeclKind::SpecialMember) {
            const auto& sm=static_cast<const SpecialMemberDecl&>(*d);
            if(sm.attributes||!sm.declarator||sm.declarator->attributes||sm.definition==bool(sm.initializer))return nullptr;
            b=sm.declared;body=&sm.body;init=sm.initializer;
        }else if(d->kind==DeclKind::Function) {
            const auto& fn=static_cast<const FunctionDecl&>(*d);
            if(fn.attributes||!fn.declarator||fn.declarator->attributes)return nullptr;
            b=fn.declared;body=&fn.body;
        }else return nullptr;
        const auto* f=function(b);
        const auto* home=hidden?opt_.primary->owner:owner;
        if(!f||!b||b->kind!=BindingKind::Function||b->access!=(priv?Access::Private:Access::Public)||
           b->entity!=f||b->declared_in!=home||b->hidden||b->invisible!=hidden||b->introduced_by_using||
           !binding_identity(b)||!f->name||f->name!=b->name||f->owner!=home||!f->defined||
           f->member!=bool(row&&!hidden)||f->templated!=bool(t)||f->implicit||f->is_virtual||f->is_static||
           f->is_consteval||f->is_constexpr!=(row?row->integral:true)||f->default_arguments||f->contracts||
           f->deleted||f->explicit_object||f->primary||PatternOf(f)||ArgumentsOf(f)||f->instantiated||
           f->instantiation!=FactState::NotStarted||!alloc_quiet(f)||f->c_linkage||f->internal_linkage||!explicit_abi_supported(f)||
           graph_.symbol_attributes(f)||graph_.asm_label(f)||graph_.throw_specification(f)||
           !checked_type(f->type)||f->type->kind!=TypeKind::Function||f->type->variadic||f->type->param_count>2||
           !f->parameters||f->parameters->parameters.size!=f->type->param_count||f->parameters->has_defaults||
           f->parameters->ellipsis||!checked_type(f->type->element)||bool(f->befriending)!=hidden||
           (hidden&&(f->befriending->entity!=row->cls||f->befriending->next))||
           body->try_block||body->reserved_call||!opt_.members.insert(f).second)return nullptr;
        if(init) {
            if(init->kind!=InitializerKind::Default||!f->defaulted||!f->constructor||!f->nothrow||
               f->type->param_count||f->body||f->scope||t||body->body||body->ctor_initializer)return nullptr;
            return f;
        }
        if(!body->body||f->body!=body||!f->scope||f->scope->kind!=ScopeKind::Function||f->scope->entity!=f||
           f->scope->parent!=(t?f->template_parameters:owner)||f->defaulted||f->implicit||
           (body->ctor_initializer&&(!f->constructor||!row||!row->integral))||body->body->items.size>4)return nullptr;
        if(t) {
            const auto* h=HeadOf(f);
            if(!h||!opt_head(*t,h,f->template_parameters,owner,row?1:2,row&&h->trailing_pack==0,
                !row||!priv||f->constructor))return nullptr;
            if(!row||(f->constructor&&h->trailing_pack)) {
                if(!opt_constraint(*t,f,row,row?!row->integral:!opt_.directions))return nullptr;
            }
        }
        auto* arg=f->scope->bindings;
        for(unsigned i=0;i<f->type->param_count;++i,arg=arg->next) {
            if(!arg||arg->kind!=BindingKind::Parameter||!arg->entity||arg->entity->owner!=f->scope||
               arg->entity->kind!=EntityKind::Parameter||!same_type(arg->type,arg->entity->type)||
               !f->type->params||!checked_type(f->type->params[i])||!same_type(arg->type,f->type->params[i])||
               (arg->name?!exchange_parameter(f->scope,arg,arg->name,arg->type):bool(arg->declared_in)))return nullptr;
        }
        return arg?nullptr:f;
    }
    bool opt_methods(OptionalRecord& row,const ClassSpecifier& w,unsigned begin,unsigned access) {
        if(!slot_public(w.members[access]))return false;
        const auto* alias=alloc_member_alias(row.cls,w.members[access+1]);
        if(!alias||!same_type(alias->declared->type,row.param->type))return false;
        for(unsigned i=begin;i<w.members.size;++i) {
            if(i==access||i==access+1)continue;
            const bool hidden=row.integral?i+6>=w.members.size:i>=37&&i<43;
            const auto* f=opt_function(w.members[i],&row,hidden,i<access);
            if(!f||f->defaulted!=(i==access+2)||
               f->constructor!=(i>=access+2&&i<access+(row.integral?6u:10u))||
               f->destructor!=(!row.integral&&i==23)||
               (f->body&&bool(f->body->ctor_initializer)!=(row.integral&&(i==access+4||i==access+5))))return false;
            const auto* q=NativeStrictTemplateAudit::dormant_condition(analyzer_,f);
            const bool trailing=!row.integral&&((i>=18&&i<=22&&i!=20)||i==25||i==26||(hidden&&i!=42));
            if(bool(q&&q->trailing)!=trailing||
               (q&&(q->normalized||q->normalization_state!=FactState::NotStarted)))return false;
            if(q)opt_.members.insert(q);
            row.methods[i]=f;
            if(hidden)++row.friends;
            else if(f->constructor) {
                if(row.constructors==1||row.constructors==2) {
                    const bool empty=row.constructors==1;
                    if(f->type->param_count!=(empty?1u:2u)||!f->type->params||!f->type->params[0]||
                       f->type->params[0]->kind!=TypeKind::Class)return false;
                    const auto* tag=ClassOf(f->type->params[0]);
                    auto& target=empty?opt_.empty_tag:opt_.place_tag;
                    if(!tag||tag->owner!=row.cls->owner||tag->templ||!tag->empty||!tag->complete||
                       (row.integral?target!=tag:target!=nullptr)||
                       (empty?!tiny_.tags.contains(tag):!dispatch_tags_.contains(tag)))return false;
                    target=tag;
                }
                ++row.constructors;
            }
            ++out_.lookup_identity_checks;
        }
        return row.constructors==(row.integral?4u:8u)&&row.friends==6;
    }
    static bool opt_id(const Expr* e,const Identifier* id) {
        return id&&e&&!e->facts&&expected_param_name(expected_id(e),id);
    }
    static const Expr* opt_member(const Expr* e,const Identifier* name) {
        e=bare(e);
        if(!e||e->facts||e->kind!=ExprKind::Member)return nullptr;
        const auto& m=static_cast<const MemberExpr&>(*e);
        return m.op==TokenKind::OP_DOT&&expected_param_name(m.member,name)?m.base:nullptr;
    }
    static bool opt_receiver(const Expr* e,const Identifier* id,const Identifier* from=nullptr) {
        return from?opt_id(opt_member(e,id),from):opt_id(e,id);
    }
    bool opt_payload(const OptionalRecord& row,const Expr* e,const Identifier* from=nullptr) {
        if(!row.integral) {
            if(!opt_.storage||!opt_.storage->last_member||!opt_.storage->last_member->variable)return false;
            e=opt_member(e,opt_.storage->last_member->variable->name);
        }
        return opt_receiver(e,row.data->name,from);
    }
    bool opt_assign_tag(const OptionalRecord& row,const Stmt* s,bool value) {
        const auto* set=expected_binary(slot_expression(s),TokenKind::OP_ASS,ExprKind::Assign);
        return set&&opt_id(set->left,row.engaged->name)&&view_keyword(set->right,value?TokenKind::KW_TRUE:TokenKind::KW_FALSE);
    }
    const Expr* opt_forwarded(const FunctionEntity* f,const Expr* e,bool move) {
        const auto* call=alloc_call(e,1);
        const auto* n=call?expected_id(call->callee):nullptr;
        if(!n||!element_namespace(f->scope,n,allocator_rt(),2))return nullptr;
        if(move) {
            if(!plain_name(n))return nullptr;
        }else if(!HeadOf(f)||!invoke_component(n->last(),1)||
                 !selector_written_type_arg(n->last().arguments[0],HeadOf(f)->parameters[0]->name))return nullptr;
        const auto* record=graph_.names.find(allocator_rt(),n->last().identifier);
        unsigned candidates=0;
        for(auto* it=record?record->functions:nullptr;it;it=it->next) {
            if(!step(e->location))return nullptr;
            auto fn=inert_functions_.find(function(it->binding));
            if(fn==inert_functions_.end()||fn->second.role!=(move?InertRole::RemoveReference:InertRole::Forward))
                return nullptr;
            ++candidates;
        }
        return candidates==(move?1u:2u)?call->arguments[0]:nullptr;
    }
    bool opt_guarded(const OptionalRecord& row,const FunctionEntity* f,const Stmt* s,bool throws) {
        const auto* i=search_if(s);
        if(!i||!opt_id(slot_unary(i->condition.expression,TokenKind::OP_LNOT),row.engaged->name)||!i->then_branch)
            return false;
        if(!throws)return iterator_trap(i->then_branch,f->scope);
        if(i->then_branch->kind!=StmtKind::Throw)return false;
        const auto* e=static_cast<const ValueStmt*>(i->then_branch)->value;
        if(!e||e->kind!=ExprKind::FunctionalCast||e->facts)return false;
        const auto& x=static_cast<const FunctionalCastExpr&>(*e);
        if(x.braced||x.aggregate||!x.arguments.empty()||x.type.size!=1||x.type[0].kind!=DeclSpecKind::Name||
           !plain_name(x.type[0].name)||x.type[0].name->qualified())return false;
        const auto* name=x.type[0].name->last().identifier;
        const auto* entry=graph_.names.find(row.cls->owner,name);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||!tag->entity||tag->entity->kind!=EntityKind::Class||tag->introduced_by_using||
           !element_lookup(f->scope,row.cls->owner,name,e->location))return false;
        const auto* leaf=static_cast<const ClassEntity*>(tag->entity);
        if(!interfaces_.contains(leaf)||(opt_.leaf&&opt_.leaf!=leaf))return false;
        opt_.leaf=leaf;
        return true;
    }
    // Match the single placement expression. There is no concrete
    // allocation, address computation, constructor or deallocation here.
    bool opt_build(const OptionalRecord& row,const FunctionEntity* f,const Identifier* accessor) {
        const auto& body=f->body->body->items;
        if(body.size!=2||!f->templated||!IsVoid(f->type->element)||f->type->param_count!=1||
           HeadOf(f)->trailing_pack||!slot_.place||!slot_.release||!opt_assign_tag(row,body[1],true))return false;
        const auto* e=slot_expression(body[0]);
        if(!e||e->facts||e->kind!=ExprKind::New)return false;
        const auto& op=static_cast<const NewExpr&>(*e);
        if(!op.global||!op.has_placement||op.placement.size!=1||op.parenthesized_type||op.constructor||
           op.deallocation||op.count||op.implicit_alignment||!op.initializer||
           !expected_param_name(transform_name(op.type),row.param->name)||
           op.initializer->kind!=InitializerKind::Parenthesized||op.initializer->arguments.size!=1||
           !slot_forward_pack(op.initializer->arguments[0],f)||!op.placement[0]||
           op.placement[0]->kind!=ExprKind::FunctionalCast||op.placement[0]->facts)return false;
        const auto& token=static_cast<const FunctionalCastExpr&>(*op.placement[0]);
        const auto* n=token.type.size==1&&token.type[0].kind==DeclSpecKind::Name?token.type[0].name:nullptr;
        return n&&element_namespace(f->scope,n,slot_.address->owner,3)&&plain_name(n)&&
            n->last().identifier==slot_.address->name&&token.braced&&!token.aggregate&&
            token.braced->elements.size==1&&slot_object_call(token.braced->elements[0],accessor);
    }
    bool opt_clear(const OptionalRecord& row,const FunctionEntity* reset) {
        const auto& body=reset->body->body->items;
        if(!reset->nothrow||reset->type->param_count||!IsVoid(reset->type->element))return false;
        if(row.integral) {
            if(body.size!=2||!opt_assign_tag(row,body[0],false))return false;
            const auto* assign=expected_binary(slot_expression(body[1]),TokenKind::OP_ASS,ExprKind::Assign);
            if(!assign||!opt_payload(row,assign->left)||!assign->right||assign->right->kind!=ExprKind::FunctionalCast)
                return false;
            const auto& x=static_cast<const FunctionalCastExpr&>(*assign->right);
            return x.type.size==1&&view_named(x.type[0],row.param->name)&&x.braced&&x.braced->elements.empty();
        }
        const auto* test=body.size==4?search_if(body[0]):nullptr;
        if(!test||!opt_id(slot_unary(test->condition.expression,TokenKind::OP_LNOT),row.engaged->name)||
           !test->then_branch||test->then_branch->kind!=StmtKind::Return||inert_return(test->then_branch)||
           !opt_payload(row,slot_destructor(slot_expression(body[1]),row.param->name,false))||
           !opt_assign_tag(row,body[2],false))return false;
        const auto* assign=expected_binary(slot_expression(body[3]),TokenKind::OP_ASS,ExprKind::Assign);
        return assign&&opt_id(opt_member(assign->left,opt_.storage->members->variable->name),row.data->name)&&
            expected_literal(assign->right,"0");
    }
    const Expr* opt_cast(const Expr* e,const Identifier* target=nullptr) {
        if(!e||e->kind!=ExprKind::Cast||e->facts)return nullptr;
        const auto& x=static_cast<const CastExpr&>(*e);
        const auto* t=x.type;
        if(x.cast!=TokenKind::KW_STATIC_CAST||!t)return nullptr;
        if(target)return expected_param_name(transform_name(t),target)?x.operand:nullptr;
        return t->specifiers.size==1&&search_word(t->specifiers[0],TokenKind::KW_BOOL)&&
            selector_empty_declarator(t->declarator)?x.operand:nullptr;
    }
    bool opt_cross(const FunctionEntity* f,unsigned bit) {
        const auto* a=f->scope->bindings;
        const auto* source=bit==1?a->name:a->next->name;
        const auto* other=bit==1?a->next->name:a->name;
        const auto* test=expected_binary(inert_return(f->body->body->items[0]),TokenKind::OP_LAND);
        const auto* has=test?alloc_call(test->left,0):nullptr;
        const auto* eq=test?expected_binary(opt_cast(test->right),TokenKind::OP_EQ):nullptr;
        return has&&eq&&opt_id(opt_member(has->callee,opt_.has_value),source)&&
            opt_id(slot_unary(bit==1?eq->left:eq->right,TokenKind::OP_STAR),source)&&opt_id(bit==1?eq->right:eq->left,other);
    }
    bool opt_pointer(const OptionalRecord& r,const FunctionEntity* f,bool cv) {
        if(!f->nothrow||f->templated||f->type->param_count||f->type->function_cv!=(cv?kConst:0)||
           !same_type(alloc_pointee(f->type->element,false,cv),r.param->type)||f->body->body->items.size!=1)
            return false;
        const auto* call=alloc_call(inert_return(f->body->body->items[0]),1);
        return alloc_builtin(call,GnuBuiltin::AddressOf)&&opt_payload(r,call->arguments[0]);
    }
    bool opt_access(const OptionalRecord& r,const FunctionEntity* f,const FunctionEntity* check,
                    unsigned index,bool checked) {
        const auto* t=f->type;
        const bool cv=index%2;
        const bool pointer=index>=4;
        const bool moving=!pointer&&index>=2;
        const auto* result=t->element;
        if(f->nothrow==checked||f->templated||t->param_count||t->function_cv!=(cv?kConst:0)||
           f->is_operator==checked||(!checked&&f->operator_token!=(pointer?TokenKind::OP_ARROW:TokenKind::OP_STAR))||
           t->ref!=(pointer?RefQualifier::None:moving?RefQualifier::RValue:RefQualifier::LValue)||
           result->kind!=(pointer?TypeKind::Pointer:moving?TypeKind::RValueReference:TypeKind::LValueReference)||
           !result->element||result->element->cv!=(cv?kConst:0)||!same_type(result->element->unqualified,r.param->type))
            return false;
        const auto& body=f->body->body->items;
        if(body.size!=2||(checked&&!r.integral?!opt_guarded(r,f,body[0],true):
           !slot_object_call(slot_expression(body[0]),check->name)))return false;
        const auto* ret=inert_return(body[1]);
        if(pointer)return r.integral?opt_payload(r,slot_unary(ret,TokenKind::OP_AMP)):
            slot_object_call(ret,r.methods[9]->name);
        if(moving) {
            if(r.integral) {
                if(!ret||ret->kind!=ExprKind::Cast||ret->facts)return false;
                const auto& cast=static_cast<const CastExpr&>(*ret);
                const auto* id=cast.type;
                if(cast.cast!=TokenKind::KW_STATIC_CAST||!id||id->specifiers.size!=(cv?2u:1u)||
                   (cv&&!search_word(id->specifiers[0],TokenKind::KW_CONST))||
                   !view_named(id->specifiers[cv],r.param->name)||
                   !cast_reference_declarator(id->declarator,TokenKind::OP_LAND,true,false))return false;
                ret=cast.operand;
            }else ret=opt_forwarded(f,ret,true);
        }
        return opt_payload(r,ret);
    }
    bool opt_fallback(const OptionalRecord& r,const FunctionEntity* f,bool moving) {
        if(!f->templated||f->type->param_count!=1||f->type->function_cv!=(moving?0:kConst)||
           f->type->ref!=(r.integral?RefQualifier::None:moving?RefQualifier::RValue:RefQualifier::LValue)||
           !same_type(f->type->element,r.param->type))return false;
        const auto& body=f->body->body->items;
        const Expr* engaged=nullptr;
        const Expr* value=nullptr;
        const Expr* alternative=nullptr;
        if(r.integral) {
            const auto* ret=body.size==1?inert_return(body[0]):nullptr;
            if(!ret||ret->kind!=ExprKind::Conditional)return false;
            const auto& e=static_cast<const ConditionalExpr&>(*ret);
            engaged=e.condition;value=e.then_expr;alternative=e.else_expr;
        }else {
            const auto* yes=body.size==2?inert_branch(body[0]):nullptr;
            if(!yes)return false;
            engaged=yes->condition.expression;value=inert_return(yes->then_branch);alternative=inert_return(body[1]);
        }
        const auto* other=opt_cast(alternative,r.param->name);
        return opt_id(engaged,r.engaged->name)&&opt_payload(r,moving?opt_forwarded(f,value,true):value)&&
            opt_id(opt_forwarded(f,other,false),f->scope->bindings->name);
    }
    bool opt_proof(const OptionalRecord& row,unsigned offset) {
        const auto* const* m=row.methods;
        const auto* test=m[row.integral?2:11];
        if(!test->nothrow||!IsVoid(test->type->element)||test->type->param_count||
           test->body->body->items.size!=1||!opt_guarded(row,test,test->body->body->items[0],false))return false;
        if(!opt_mutators(row,offset))return false;
        const unsigned observe=row.integral?13-offset:29;
        for(unsigned j=0;j<2;++j) {
            const auto* f=m[observe+j];
            if(!f->nothrow||!opt_bool(f->type->element)||f->type->function_cv!=kConst||f->type->param_count||
               f->is_explicit!=(j==0)||f->body->body->items.size!=1||
               !opt_id(inert_return(f->body->body->items[0]),row.engaged->name))return false;
        }
        if(row.integral&&m[observe+1]->name!=opt_.has_value)return false;
        opt_.has_value=m[observe+1]->name;
        const unsigned friends=row.integral?(row.exceptions?26u:21u):37u;
        for(unsigned j=0;j<6;++j) {
            // The integral specialization declares nullopt equality second.
            const unsigned index=!row.integral||!j?j:j==1?5:j-1;
            if(!opt_compare(row,m[friends+j],index))return false;
        }
        for(unsigned j=0;j<6;++j)
            if(!opt_access(row,m[observe+2+j],test,j,false))return false;
        if(row.exceptions) {
            if(row.integral&&(m[3]->body->body->items.size!=1||
               !opt_guarded(row,m[3],m[3]->body->body->items[0],true)))return false;
            const unsigned begin=row.integral?21:43;
            for(unsigned j=0;j<4;++j) {
                const auto* read=m[begin+j];
                if(read->name!=m[begin]->name||!opt_access(row,read,row.integral?m[3]:nullptr,j,true))return false;
            }
        }
        if(row.integral)return opt_fallback(row,m[row.exceptions?25:20],false);
        const unsigned last=row.exceptions?48:44;
        if(m[9]->name!=m[10]->name||!opt_pointer(row,m[9],false)||!opt_pointer(row,m[10],true)||
           !opt_build(row,m[12],m[9]->name)||
           !opt_fallback(row,m[last-1],false)||!opt_fallback(row,m[last],true))return false;
        return true;
    }
    // Establish which source object each path names, but never execute
    // overload resolution for a move, copy or assignment of T.
    bool opt_source(const OptionalRecord& row,const FunctionEntity* f,const Expr* e,const Identifier* id,
                    bool moving,bool self) {
        if(moving)e=opt_forwarded(f,e,true);
        return self?opt_payload(row,e,id):opt_id(e,id);
    }
    bool opt_construct(const OptionalRecord& row,const FunctionEntity* f,unsigned index) {
        const bool pack=index==2;
        const bool converting=index==(row.integral?3u:5u);
        const bool self=!row.integral&&index>=6;
        const bool moving=index==4||index==7;
        if(!f->constructor||f->templated!=(pack||converting)||f->type->param_count!=(pack?2u:1u)||
           f->is_explicit!=pack||f->nothrow!=(index==1||moving)||
           f->noexcept_pending!=(converting||(row.integral&&pack)))return false;
        const auto& body=f->body->body->items;
        auto* arg=f->scope->bindings;
        if(index==1)return body.empty()&&!arg->name;
        if(pack)arg=arg->next;
        if(!arg||!arg->name||arg->next||arg->name==row.data->name||arg->name==row.engaged->name)return false;
        if(pack||converting) {
            const auto* h=HeadOf(f);
            if(!h||h->trailing_pack!=unsigned(!pack))return false;
        }else {
            const auto* a=arg->type;
            if(!a||a->kind!=(moving?TypeKind::RValueReference:TypeKind::LValueReference)||!a->element||
               a->element->cv!=(moving?0:kConst)||!same_type(a->element->unqualified,self?row.cls->type:row.param->type))
                return false;
        }
        const Expr* src=nullptr;
        if(row.integral) {
            const auto* init=f->body->ctor_initializer;
            if(!body.empty()||!init||init->initializers.size!=2)return false;
            const auto& data=init->initializers[0];const auto& active=init->initializers[1];
            if(data.braced||data.pack||data.list||data.arguments.size!=1||
               active.braced||active.pack||active.list||active.arguments.size!=1||
               !expected_param_name(data.name,row.data->name)||!expected_param_name(active.name,row.engaged->name)||
               !view_keyword(active.arguments[0],TokenKind::KW_TRUE))return false;
            src=data.arguments[0];
        }else {
            if(body.size!=1)return false;
            auto* stmt=body[0];
            if(self) {
                const auto* test=inert_branch(stmt);
                if(!test||!opt_receiver(test->condition.expression,row.engaged->name,arg->name))return false;
                stmt=test->then_branch;
            }
            const auto* call=alloc_call(slot_expression(stmt),1);
            if(!call||!opt_id(call->callee,row.methods[12]->name))return false;
            src=call->arguments[0];
        }
        if(pack)return slot_forward_pack(src,f,arg);
        if(converting)return opt_id(opt_forwarded(f,src,false),arg->name);
        return opt_source(row,f,src,arg->name,moving,self);
    }
    static const IfStmt* opt_if_else(const Stmt* stmt) {
        if(!stmt||stmt->kind!=StmtKind::If)return nullptr;
        const auto* q=static_cast<const IfStmt*>(stmt);
        return !q->is_constexpr&&!q->constexpr_value&&q->consteval_kind==IfStmt::Consteval::None&&
            !q->condition.declaration&&q->condition.expression&&q->then_branch&&q->else_branch?q:nullptr;
    }
    static bool opt_return_this(const Stmt* stmt) {
        return view_keyword(slot_unary(inert_return(stmt),TokenKind::OP_STAR),TokenKind::KW_THIS);
    }
    bool opt_assign(const OptionalRecord& row,const FunctionEntity* f,const Identifier* clear,unsigned index) {
        const auto* t=f->type;
        if(!f->is_operator||f->operator_token!=TokenKind::OP_ASS||f->templated||
           t->param_count!=1||f->nothrow!=(index!=1)||!same_type(alloc_pointee(t->element,true),row.cls->type))return false;
        const auto& body=f->body->body->items;
        const auto* arg=f->scope->bindings;
        if(!index)return body.size==2&&same_type(arg->type,opt_.empty_tag->type)&&
            slot_object_call(slot_expression(body[0]),clear)&&opt_return_this(body[1]);
        const bool moving=index==2;
        const auto* name=arg->name;
        const auto* a=arg->type;
        if(!name||a->kind!=(moving?TypeKind::RValueReference:TypeKind::LValueReference)||!a->element||
           a->element->cv!=(moving?0:kConst)||!same_type(a->element->unqualified,row.cls->type)||
           body.size!=3||!opt_return_this(body[2]))return false;
        const auto* self=inert_branch(body[0]);
        const auto* eq=self?expected_binary(self->condition.expression,TokenKind::OP_EQ):nullptr;
        const auto* test=opt_if_else(body[1]);
        const auto* next=test?opt_if_else(test->else_branch):nullptr;
        if(!eq||!view_keyword(eq->left,TokenKind::KW_THIS)||!opt_id(slot_unary(eq->right,TokenKind::OP_AMP),name)||
           !opt_return_this(self->then_branch)||!next||
           !opt_receiver(slot_unary(test->condition.expression,TokenKind::OP_LNOT),row.engaged->name,name)||
           !slot_object_call(slot_expression(test->then_branch),clear)||!opt_id(next->condition.expression,row.engaged->name))
            return false;
        const auto* write=expected_binary(slot_expression(next->then_branch),TokenKind::OP_ASS,ExprKind::Assign);
        const auto* create=alloc_call(slot_expression(next->else_branch),1);
        return write&&opt_payload(row,write->left)&&opt_source(row,f,write->right,name,moving,true)&&
            create&&opt_id(create->callee,row.methods[12]->name)&&opt_source(row,f,create->arguments[0],name,moving,true);
    }
    bool opt_emplace(const OptionalRecord& row,const FunctionEntity* f,const Identifier* clear) {
        const auto& body=f->body->body->items;
        if(!f->templated||f->type->param_count!=1||!same_type(alloc_pointee(f->type->element,true),row.param->type)||
           body.size!=(row.integral?4u:3u)||!slot_object_call(slot_expression(body[0]),clear)||
           !opt_payload(row,inert_return(body[body.size-1])))return false;
        if(!row.integral) {
            const auto* call=alloc_call(slot_expression(body[1]),1);
            return call&&opt_id(call->callee,row.methods[12]->name)&&slot_forward_pack(call->arguments[0],f);
        }
        const auto* write=expected_binary(slot_expression(body[1]),TokenKind::OP_ASS,ExprKind::Assign);
        if(!write||!opt_payload(row,write->left)||!opt_assign_tag(row,body[2],true)||!write->right||
           write->right->kind!=ExprKind::FunctionalCast)return false;
        const auto& x=static_cast<const FunctionalCastExpr&>(*write->right);
        return x.type.size==1&&view_named(x.type[0],row.param->name)&&!x.braced&&x.arguments.size==1&&
            slot_forward_pack(x.arguments[0],f);
    }
    bool opt_mutators(const OptionalRecord& row,unsigned offset) {
        const auto* const* m=row.methods;
        const unsigned first=row.integral?6-offset:15;
        const unsigned assign=row.integral?10-offset:24;
        const auto* reset=m[row.integral?11-offset:27];
        if(!m[first]->defaulted||!opt_clear(row,reset)||
           !opt_emplace(row,m[row.integral?12-offset:28],reset->name))return false;
        for(unsigned i=1;i<row.constructors;++i)
            if(!opt_construct(row,m[first+i],i))return false;
        for(unsigned i=0;i<(row.integral?1u:3u);++i)
            if(!opt_assign(row,m[assign+i],reset->name,i))return false;
        if(!row.integral) {
            const auto* d=m[23];
            if(!d->destructor||!d->nothrow||d->type->param_count||d->body->body->items.size!=1||
               !slot_object_call(slot_expression(d->body->body->items[0]),reset->name))return false;
        }
        return true;
    }
    bool opt_compare(const OptionalRecord& r,const FunctionEntity* f,unsigned index) {
        using K=TokenKind;
        constexpr K ops[]={K::OP_EQ,K::OP_LT,K::OP_GT,K::OP_LE,K::OP_GE};
        const bool empty=index==5;
        const auto op=empty?K::OP_EQ:ops[index];
        const auto* t=f->type;
        if(!f->is_operator||f->operator_token!=op||!opt_bool(t->element)||f->templated||
           f->nothrow!=(r.integral||empty)||t->param_count!=2||f->body->body->items.size!=1||
           !same_type(alloc_pointee(t->params[0],true,true),r.cls->type)||
           (empty?!same_type(t->params[1],opt_.empty_tag->type):
                  !same_type(alloc_pointee(t->params[1],true,true),r.cls->type)))return false;
        const auto* e=inert_return(f->body->body->items[0]);
        const auto* a=f->scope->bindings->name;
        const auto* b=f->scope->bindings->next->name;
        const auto* active=r.engaged->name;
        if(!a||!e||e->facts)return false;
        if(empty) {
            const auto* no=slot_unary(e,K::OP_LNOT);
            if(r.integral)return opt_receiver(no,active,a);
            const auto* call=alloc_call(no,0);
            return call&&opt_id(opt_member(call->callee,opt_.has_value),a);
        }
        if(!b||b==a)return false;
        if(r.integral&&index>1) {
            const auto* order=expected_binary(index==2?e:slot_unary(e,K::OP_LNOT),K::OP_LT);
            return order&&opt_id(order->left,index==4?a:b)&&opt_id(order->right,index==4?b:a);
        }
        const bool weak=index>=3;
        const auto* outer=expected_binary(e,weak?K::OP_LOR:K::OP_LAND);
        const auto* inner=outer?expected_binary(outer->right,weak?K::OP_LAND:K::OP_LOR):nullptr;
        if(!inner)return false;
        if(!index) {
            const auto* eq=expected_binary(outer->left,K::OP_EQ);
            if(!eq||!opt_receiver(eq->left,active,a)||!opt_receiver(eq->right,active,b))return false;
        }else if(weak) {
            if(!opt_receiver(slot_unary(outer->left,K::OP_LNOT),active,index==3?a:b))return false;
        }else if(!opt_receiver(outer->left,active,index==1?b:a))return false;
        const auto* guard=weak?inner->left:slot_unary(inner->left,K::OP_LNOT);
        const auto* payload=expected_binary(r.integral?inner->right:opt_cast(inner->right),op);
        return opt_receiver(guard,active,index==2||index==3?b:a)&&payload&&
            opt_payload(r,payload->left,a)&&opt_payload(r,payload->right,b);
    }
    bool opt_record(const TemplateDecl& t,const ClassSpecifier& w,const ClassEntity* c,bool integral) {
        if(!opt_.owner_test||!c||!c->templ||!c->scope||c->owner!=opt_.primary->owner||
           c->key!=TokenKind::KW_CLASS||w.key!=c->key||!c->complete||c->empty||c->anonymous||c->dynamic||
           c->polymorphic||c->scope->entity!=c||c->scope->parent!=c->templ->definition_parameters||
           c->scope->directives||!c->not_aggregate||!c->user_declared_constructor||!c->has_conversion_functions||
           c->layout!=FactState::NotStarted||c->storage||c->members==nullptr||c->members->ordinal||
           c->members->next!=c->last_member||!c->last_member||c->last_member->ordinal!=1||c->last_member->next||
           c->member_count!=2||c->alignment_request||c->pack||c->packed||c->may_alias||c->bases||c->base_count||
           w.has_base_clause||w.attributes||w.final||w.pack||w.storage||!w.bases.empty()||
           !w.name||w.name->global||w.name->components.size!=1||w.name->last().identifier!=c->name||
           w.name->last().has_arguments!=integral||w.name->last().template_keyword||c->name!=opt_.primary->name||
           !checked_type(c->type)||ClassOf(c->type)!=c||c->templ->explicit_specialization||
           c->templ->extern_instantiation||c->templ->explicit_instantiation||c->templ->alias_stand_in||
           !opt_.members.insert(c).second)return false;
        const auto* f=c->templ;
        const auto* h=f->head;
        if(!h||h->count!=1||!h->parameters||!h->parameters[0])return false;
        const auto* params=integral?f->definition_parameters:h->parameters[0]->owner;
        if(f->definition!=&w||!opt_head(t,h,params,c->owner,1,false,integral))return false;
        const auto* p=h->parameters[0];
        const bool exceptions=w.members.size==(integral?32u:49u);
        if(!exceptions&&w.members.size!=(integral?27u:45u))return false;
        if(integral&&exceptions!=opt_.exceptions)return false;
        opt_.exceptions=exceptions;
        const auto* active=opt_field(c,w.members[integral?1:8],c->last_member);
        if(!active||!opt_bool(active->type)||active->member_initializer->kind!=InitializerKind::Assign||
           !view_keyword(active->member_initializer->expression,TokenKind::KW_FALSE))return false;
        const auto* payload=integral?opt_field(c,w.members[0],c->members):
            slot_field(c,w.members[7],c->members,Access::Private);
        if(!payload)return false;
        OptionalRecord row{c,active,payload,p};
        row.integral=integral;row.exceptions=exceptions;
        if(!opt_methods(row,w,integral?2:9,integral?3+unsigned(exceptions):13))return false;
        if(integral) {
            const auto* bound=expected_binary(TemplateConstraint(t),TokenKind::OP_LAND);
            const auto* init=payload->member_initializer;
            const ClassEntity* same=nullptr;
            const auto* rhs=bound?opt_test(bound->right,params,allocator_rt(),2,same):nullptr;
            if(!rhs||!selector_written_type_arg(rhs->arguments[0],p->name)||!same_type_patterns_.contains(same)||
               !same_type_patterns_.at(same).partial||!opt_cv(rhs->arguments[1],params,p->name))return false;
            if(!opt_.owner_defined||opt_.partial||c!=opt_.primary->templ->partials||
               f->role!=TemplateRole::Partial||f->pattern!=opt_.primary||f->argument_count!=1||!f->arguments||
               !same_type(f->arguments[0],p->type)||!same_type(payload->type,p->type)||
               init->kind!=InitializerKind::Braced||init->expression->kind!=ExprKind::BracedInit||
               !static_cast<const BracedInitList*>(init->expression)->elements.empty()||
               !invoke_component(w.name->last(),1)||!selector_written_type_arg(w.name->last().arguments[0],p->name)||
               !bound||!exchange_trait(bound->left,p->name,GnuTrait::IsIntegral)||!inert_class_templates_.insert(c).second)
                return false;
            if(!opt_proof(row,exceptions?0:1))return false;
            opt_.partial=c;
        }else {
            if(c!=opt_.primary||opt_.owner_defined||!opt_flags(c,w,p->name)||!opt_storage(c,w,p))return false;
            if(!opt_proof(row,0))return false;
            opt_.owner_defined=true;
        }
        return true;
    }
    bool opt_declaration(const TemplateDecl& t,const Scope* home) {
        if(!tag_mode(home)||!slot_.address||!slot_.owner||!t.declaration||!t.parameters)return false;
        if(t.declaration->kind==DeclKind::Class) {
            const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
            if(spec.kind==DeclSpecKind::Elaborated)return opt_forward(t,home,spec);
            const auto* w=alloc_spec(t);
            if(!opt_.primary||home!=opt_.primary->owner||!w||!w->name||w->name->components.size!=1||
               w->name->last().identifier!=opt_.primary->name)return false;
            return opt_record(t,*w,selector_definition(w,t.location),w->name->last().has_arguments);
        }
        if(!opt_.partial||opt_.directions==3||t.declaration->kind!=DeclKind::Function||
           home!=opt_.primary->owner||!TemplateConstraint(t))return false;
        const auto* f=opt_function(&t,nullptr,false,false);
        if(!f||!f->is_operator||f->operator_token!=TokenKind::OP_EQ||!opt_bool(f->type->element)||
           f->type->param_count!=2||f->body->body->items.size!=1)return false;
        const auto* first=alloc_pointee(f->type->params[0],true,true);
        const auto* last=alloc_pointee(f->type->params[1],true,true);
        const auto* u=HeadOf(f)->parameters[1]->type;
        const auto* ot=opt_.formation->type;
        unsigned bit=same_type(first,ot)&&same_type(last,u)?1:same_type(first,u)&&same_type(last,ot)?2:0;
        if(!bit||(opt_.directions&bit)||!opt_cross(f,bit))return false;
        opt_.directions|=bit;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool opt_related(const Entity* e) const {
        if(!e)return false;
        if(opt_.members.contains(e))return true;
        const auto* owner=e->owner;
        if(!owner||owner->kind!=ScopeKind::Class||!owner->entity||owner->entity->kind!=EntityKind::Class)return false;
        const auto* c=static_cast<const ClassEntity*>(owner->entity);
        return c==opt_.primary||c==opt_.partial||(c->templ&&c->templ->pattern==opt_.primary);
    }
    bool opt_function_demand(const FunctionEntity* f) const {
        return f&&(opt_related(f)||opt_related(f->primary)||opt_related(PatternOf(f)));
    }
    bool opt_specialization(const SpecializationKey& key,const Entity* e) const {
        for(auto* x:{key.primary,e}) {
            if(x->kind==EntityKind::Function&&opt_function_demand(static_cast<const FunctionEntity*>(x)))return true;
            if(x->kind==EntityKind::Variable) {
                const auto* v=static_cast<const VariableEntity*>(x);
                if(opt_related(v)||(v->templ&&opt_related(v->templ->pattern)))return true;
            }
        }
        return false;
    }
    bool opt_complete() {
        if(!opt_.primary)return true;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||!opt_.owner_defined||!opt_.storage||!opt_.partial||!opt_.array_test||!opt_.owner_test||
           opt_.directions!=3||opt_.forms.size()!=5||bool(opt_.leaf)!=opt_.exceptions||
           !NativeStrictTemplateAudit::dormant_constraints(analyzer_,budget_,opt_.members))return false;
        for(const auto& u:*uses)
            if(!step(UINT32_MAX)||opt_function_demand(u.caller)||opt_function_demand(u.target))return false;
        for(auto* f:analyzer_.explicit_instantiations())if(!step(UINT32_MAX)||opt_function_demand(f))return false;
        for(auto* v:analyzer_.demanded_variables())
            if(!step(UINT32_MAX)||opt_related(v)||(v&&v->templ&&opt_related(v->templ->pattern)))return false;
        return true;
    }
