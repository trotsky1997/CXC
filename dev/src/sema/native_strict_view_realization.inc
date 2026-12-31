// SPDX-License-Identifier: Apache-2.0
// A completed narrow view is admissible only inside a finite set of
// non-emitted functions. Account for every semantic use before the
// normal per-epoch demand lists deduplicate it. No runtime view value,
// pointer, external call or exception edge is licensed by this audit.
    using ViewSet=std::unordered_set<const FunctionEntity*>;
    ViewSet view_instances_,view_projected_;
    const ClassEntity* view_complete_=nullptr;
    std::unordered_map<const FunctionEntity*,const FunctionEntity*> view_roots_;
    enum class ViewOp { Direct,Trap,Copy,Move,Assign,Exact,Policy };
    struct ViewEdge {
        const FunctionEntity* pattern=nullptr;
        ViewOp op=ViewOp::Direct;
    };
    std::unordered_map<const FunctionEntity*,std::vector<ViewEdge>> view_edges_,view_inputs_;
    bool view_spelling(const Scope* scope,const DeclSpecifier& s,const Type* type,bool count) {
        if(count)return unit_size_name(s,scope,type);
        const auto& entry=views_.entries[0];
        const auto* n=s.kind==DeclSpecKind::Name?s.name:nullptr;
        if(!plain_name(n)||!entry.alias||!element_namespace(scope,n,views_.primary->owner,1)||
           n->last().identifier!=entry.alias->name||!same_type(type,entry.instance->type))return false;
        const auto* found=graph_.names.find(views_.primary->owner,n->last().identifier);
        return found&&found->type==entry.alias;
    }
    // A non-template inline projection in a named namespace. The sole
    // statement returns v.method() or v.method(start, count). Validate
    // each parameter identity, the implicit object and the selected method.
    bool view_projection(const FunctionDecl& d,const FunctionEntity* f,const Scope* owner) {
        const auto* c=views_.entries[0].instance;
        if(!c||!c->complete||!c->scope||!f||!f->type||f->type->kind!=TypeKind::Function||
           !f->type->param_count||!f->type->params||!same_type(f->type->params[0],c->type)||
           !owner||owner==graph_.global||!dormant_query_declaration(d,f,owner,3)||
           f->odr_use_observations||f->demand_node||f->definition_demanded||!explicit_abi_supported(f)||
           d.specifiers.size!=2||!search_word(d.specifiers[0],TokenKind::KW_INLINE)||
           !d.declarator->pointers.empty()||d.body.body->items.size!=1)return false;
        const auto* t=f->type;
        const bool length=t->param_count==1;
        if((!length&&t->param_count!=3)||!view_spelling(owner,d.specifiers[1],t->element,length))return false;
        const auto* ret=inert_return(d.body.body->items[0]);
        if(!ret||ret->kind!=ExprKind::Call||!ret->facts||ret->facts->flags!=kDirectCall||
           !ret->facts->entity||ret->facts->entity->kind!=EntityKind::Function||
           ret->facts->category!=ValueCategory::PRValue||!same_type(ret->facts->type,t->element))return false;
        const auto& call=static_cast<const CallExpr&>(*ret);
        const auto* g=static_cast<const FunctionEntity*>(ret->facts->entity);
        if(!call.callee||call.callee->kind!=ExprKind::Member||!call.callee->facts||
           call.callee->facts->entity!=g||
           !same_type(call.callee->facts->type,g->type)||call.arguments.size!=t->param_count-1||
           g->owner!=c->scope||!g->has_implicit_object()||!g->instantiated||!PatternOf(g)||g->is_operator||
           !g->type||g->type->kind!=TypeKind::Function||g->type->function_cv!=kConst||
           !same_type(g->type->element,t->element)||g->type->param_count!=(length?0u:2u))return false;
        const auto* rc=call.callee->facts->conversion;
        if(!rc||rc->form!=ConversionForm::Reference||rc->rank!=ConversionRank::Exact||
           rc->first!=LvalueTransform::None||rc->second!=ValueConversion::None||rc->temporary||
           rc->rvalue_reference||rc->argument||rc->after||rc->constructor||rc->ambiguous||!rc->target||
           rc->target->kind!=TypeKind::LValueReference||!rc->target->element||
           rc->target->element->cv!=kConst||!same_type(rc->target->element,rc->result)||
           !same_type(rc->target->element->unqualified,c->type))return false;
        const auto& access=static_cast<const MemberExpr&>(*call.callee);
        if(access.op!=TokenKind::OP_DOT||!expected_param_name(access.member,g->name))return false;
        auto* b=f->scope->bindings;
        for(unsigned i=0;i<t->param_count;++i) {
            const auto* p=f->parameters->parameters[i];
            const auto* value=i?call.arguments[i-1]:access.base;
            if(!b||!b->name||!p||p->explicit_object||p->default_argument||p->specifiers.size!=1||
               !search_scalar_declarator(p->declarator)||!expected_param_name(p->declarator->name,b->name)||
               !exchange_parameter(f->scope,b,b->name,t->params[i])||!binding_identity(b)||
               !view_spelling(owner,p->specifiers[0],t->params[i],i!=0)||
               !value||value->kind!=ExprKind::Id||!unqualified_id(value,b->name)||named(value)!=b->entity||
               !value->facts||value->facts->flags||value->facts->category!=ValueCategory::LValue||
               !same_type(value->facts->type,t->params[i]))return false;
            const auto* conversion=value->facts->conversion;
            if(!i?conversion!=nullptr:!conversion||conversion->form!=ConversionForm::Standard||
               conversion->first!=LvalueTransform::LvalueToRvalue||conversion->second!=ValueConversion::None||
               conversion->rank!=ConversionRank::Exact||conversion->qualification||conversion->argument||
               conversion->after||conversion->constructor||conversion->ambiguous||
               !same_type(conversion->target,t->params[i]))return false;
            b=b->next;
        }
        return !b&&view_roots_.size()<64&&view_roots_.emplace(f,g).second;
    }

    bool view_substitution(const Type* t,const Type* actual) {
        if(!checked_type(t)||!checked_type(actual)||t->target!=target_model::Target::Linux||
           t->cv!=actual->cv||actual->dependence==2)return false;
        const auto* c=view_complete_;
        if(t->kind==TypeKind::Pointer||t->kind==TypeKind::LValueReference) {
            if(t->kind!=actual->kind||!checked_type(t->element)||!checked_type(actual->element)||
               t->element->cv!=actual->element->cv)return false;
            t=t->element;actual=actual->element;
        }
        const auto* x=t->unqualified;
        const auto* y=actual->unqualified;
        if(!x||!y)return false;
        if(same_type(x,views_.pattern->type))return same_type(y,c->type);
        if(same_type(x,views_.unit->type))return same_type(y,c->templ->arguments[0]);
        if(same_type(x,views_.dependent->type))return same_type(y,units_.narrow->type);
        return x->kind==TypeKind::Fundamental&&same_type(x,y);
    }
    bool view_defaults(const FunctionEntity* f,const FunctionEntity* p) {
        if(!p->parameters)return false;
        if(!p->parameters->has_defaults)return f->parameters==p->parameters&&!f->default_arguments;
        if(!f->parameters||!f->parameters->has_defaults||f->parameters->ellipsis||
           f->parameters->parameters.size!=p->parameters->parameters.size||!f->default_arguments)return false;
        for(unsigned i=0;i<f->type->param_count;++i) {
            const auto* param=f->parameters->parameters[i];
            if(!param||param->explicit_object)return false;
            const auto* x=param->default_argument;
            const auto* y=p->parameters->parameters[i]->default_argument;
            if(!y) {
                if(x||f->default_arguments[i])return false;
                continue;
            }
            if(!x||!y->expression||x->kind!=InitializerKind::Assign||!x->arguments.empty()||!x->expression||
               x->expression->kind!=y->expression->kind||x->expression->location!=y->expression->location||
               !same_type(f->type->params[i],views_.width))return false;
            const auto* value=x->expression;
            if(iterator_literal(y->expression,"0")) {
                if(!iterator_literal(value,"0"))return false;
            }else if(!iterator_id(value,views_.invalid))return false;
        }
        return true;
    }
    bool view_specialized(const FunctionEntity* f,const FunctionEntity* p) {
        if(!f||!p||PatternOf(f)!=p||!f->instantiated||f->implicit||!f->member||
           f->owner!=view_complete_->scope||p->owner!=views_.pattern->scope||f->name!=p->name||
           f->is_static!=p->is_static||f->is_inline!=p->is_inline||f->inline_member!=p->inline_member||
           !f->defined||f->is_constexpr!=p->is_constexpr||f->is_consteval||f->constructor!=p->constructor||
           f->is_operator!=p->is_operator||f->destructor||f->explicit_object||f->defaulted!=p->defaulted||
           f->deleted!=p->deleted||f->nothrow!=p->nothrow||f->noexcept_pending||
           f->definition_location!=p->definition_location||f->used||f->gnu_inline||f->always_inline||
           f->unavailable||f->overloadable||f->is_virtual||f->templated||f->noreturn||f->contracts||f->c_linkage||
           f->explicit_instantiation||f->extern_instantiation||f->explicit_specialization||
           f->unanalyzed_body||f->odr_use_observations==UINT8_MAX||
           (f->definition_demanded!=(f->odr_use_observations!=0))||!explicit_abi_supported(f))return false;
        const auto* t=f->type;
        const auto* original=p->type;
        if(!checked_type(t)||t->kind!=TypeKind::Function||t->cv||t->variadic||
           t->param_count!=original->param_count||t->function_cv!=original->function_cv||
           !view_substitution(original->element,t->element))return false;
        for(unsigned i=0;i<t->param_count;++i)
            if(!t->params||!view_substitution(original->params[i],t->params[i]))return false;
        if(f->deleted||f->defaulted)return f->constructor&&!f->scope&&!f->body&&
            f->instantiation==FactState::NotStarted&&(!f->deleted||!f->definition_demanded);
        if(!view_defaults(f,p)||!f->body||!f->body->body||f->body->try_block||f->body->reserved_call||
           f->definition_ordinal!=views_.pattern->templ->definition_ordinal)return false;
        if(!f->definition_demanded)return !f->scope&&f->instantiation==FactState::NotStarted&&
            f->body->body==p->body->body&&!f->demands&&!f->last_demand;
        return f->scope&&f->scope->entity==f&&f->scope->kind==ScopeKind::Function&&
            f->instantiation==FactState::Done&&f->body->body!=p->body->body&&
            f->body->body->items.size==p->body->body->items.size;
    }
    bool view_record(const ClassEntity* c) {
        const auto* f=c->templ;
        if(!f||f->pattern!=views_.primary||f->partial!=views_.pattern||f->dependent||
           f->definition_state!=FactState::Done||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->dependent_repeats||f->argument_count!=2||!f->arguments||!c->scope||
           !units_.narrow->templ||units_.narrow->templ->argument_count!=1||!units_.narrow->templ->arguments||
           c->scope->entity!=c||c->scope->kind!=ScopeKind::Class||c->scope->directives||!c->complete||
           c->key!=TokenKind::KW_CLASS||c->members==nullptr||c->member_count!=2||c->dynamic||c->is_final||
           c->polymorphic||c->bases||c->base_count||c->has_conversion_functions||c->declared_copy_kinds||
           c->contains_volatile_or_union||c->packed||c->pack||c->may_alias||c->alignment_request||
           !same_type(f->arguments[1],units_.narrow->type)||!same_type(f->arguments[0],units_.narrow->templ->arguments[0]))
            return false;
        const bool layout=c->layout==FactState::Done;
        if(layout?(c->size!=16||c->alignment!=8):(c->layout!=FactState::NotStarted||c->size||c->alignment))return false;
        view_complete_=c;
        const auto* next=c->members;
        const EnumEntity* limit=nullptr;
        const auto* pat=views_.pattern->scope->bindings;
        for(const auto* b=c->scope->bindings;b;b=b->next,pat=pat->next) {
            if(!pat||!b->entity||!pat->entity||!step(UINT32_MAX))return false;
            if(b->kind==BindingKind::Type) {
                if(limit||pat->kind!=BindingKind::Type||b->name||b->declared_in||
                   b->entity->kind!=EntityKind::Enum||pat->entity->kind!=EntityKind::Enum)return false;
                limit=static_cast<const EnumEntity*>(b->entity);
                if(!limit->defined||limit->scoped||!limit->fixed||limit->owner!=c->scope||
                   !same_type(limit->underlying,views_.width))return false;
                continue;
            }
            if(b->declared_in!=c->scope||
               b->entity->owner!=c->scope||b->entity->name!=b->name||pat->name!=b->name||
               pat->kind!=b->kind||pat->access!=b->access||b->hidden||b->invisible||b->introduced_by_using||
               !same_type(b->type,b->entity->type)||!binding_identity(b))return false;
            if(b->kind==BindingKind::Function) {
                const auto* method=function(b);
                if(!view_specialized(method,function(pat)))return false;
                if(method->definition_demanded&&!view_instances_.insert(method).second)return false;
            }else if(b->kind==BindingKind::TypeAlias) {
                if(b->entity->kind!=EntityKind::Typedef||b->aligned_alias)return false;
                if(!pat->type)return false;
                if(pat->type->kind==TypeKind::TemplateParameter&&
                   !same_type(pat->type,views_.unit->type)) {
                    if(!same_type(b->type,f->arguments[0]))return false;
                }else if(!view_substitution(pat->type,b->type))return false;
            }else if(b->kind==BindingKind::Enumerator) {
                if(b->entity->kind!=EntityKind::Enumerator)return false;
                const auto* v=static_cast<const EnumeratorEntity*>(b->entity);
                if(!limit||v->enumeration!=limit||!same_type(v->enumeration->underlying,views_.width)||
                   v->value_dependent||v->extended_value||v->value.bits!=(v->name==views_.limit?UINT64_MAX/2:UINT64_MAX))
                    return false;
            }else {
                if(b->kind!=BindingKind::Variable||b->entity->kind!=EntityKind::Variable||
                   !view_substitution(pat->type,b->type))return false;
                const auto* v=static_cast<const VariableEntity*>(b->entity);
                if(v->is_mutable||v->is_thread_local||v->constructor||v->alignment_request||v->is_extern)return false;
                if(v->is_static) {
                    if(!v->is_constexpr||v->name!=views_.invalid)return false;
                }else {
                    if(!next||next->variable!=v||v->data_member!=next||next->ordinal>1||next->packed||
                       next->overlapping||next->bit_field||next->access!=Access::Private||
                       v->name!=(next->ordinal?views_.count:views_.pointer)->name||
                       next->offset!=(layout&&next->ordinal?64u:0u))return false;
                    next=next->next;
                }
            }
        }
        return !pat&&!next&&limit&&!view_instances_.empty();
    }
    const FunctionEntity* view_constructor_pattern(unsigned slot) {
        const auto& members=views_.pattern->templ->definition->members;
        if(slot>2||members.size<=18+slot)return nullptr;
        const auto* d=members[18+slot];
        if(!d||d->kind!=DeclKind::SpecialMember)return nullptr;
        return function(static_cast<const SpecialMemberDecl&>(*d).declared);
    }
    bool trivial_transfer(const ClassEntity* c,const FunctionEntity* f,bool assignment,bool copy) {
        if(!c)return false;
        if(!f||!f->odr_use_observations||f->odr_use_observations==UINT8_MAX||
           f->owner!=c->scope||!f->implicit||!f->defined||!f->trivial||!f->member||
           !f->is_inline||!f->inline_member||!f->nothrow||f->noexcept_pending||f->used||
           f->defaulted||f->deleted||f->destructor||f->constructor==assignment||f->is_operator!=assignment||
           f->is_virtual||f->is_static||f->c_linkage||f->instantiated||f->definition_demanded||
           f->body||f->scope||f->demands||f->last_demand||f->contracts||!explicit_abi_supported(f))return false;
        const auto* t=f->type;
        if(!checked_type(t)||t->kind!=TypeKind::Function||t->param_count!=1||!t->params||t->variadic||
           t->function_cv||!t->params[0]||t->params[0]->kind!=(copy?TypeKind::LValueReference:TypeKind::RValueReference)||
           !t->params[0]->element||t->params[0]->element->cv!=(copy?kConst:0)||
           !same_type(t->params[0]->element->unqualified,c->type)||!checked_type(t->element))return false;
        if(assignment?(f->operator_token!=TokenKind::OP_ASS||t->element->kind!=TypeKind::LValueReference||
                       !same_type(t->element->element,c->type)):!IsVoid(t->element))return false;
        return true;
    }
    bool view_transfer(const FunctionEntity* f,bool assignment,bool copy=false) {
        return trivial_transfer(view_complete_,f,assignment,copy)&&view_instances_.insert(f).second;
    }
    bool view_match(const ViewEdge& e,const FunctionEntity* target) {
        switch(e.op) {
        case ViewOp::Exact:return target==e.pattern&&view_instances_.contains(target);
        case ViewOp::Trap:
            return target->builtin==BuiltinFunction::Trap&&target->type&&
                target->type->kind==TypeKind::Function&&!target->type->param_count&&
                !target->type->variadic&&target->type->element&&IsVoid(target->type->element);
        case ViewOp::Policy: {
            // Resolve only the previously checked inherited policy binding.
            if(!e.pattern||!units_.narrow||!units_.narrow->bases||
               !deferred_byte_operations_.contains(target))return false;
            const auto* base=static_cast<const ClassEntity*>(units_.narrow->bases->base);
            if(!base||target->owner!=base->scope||target->name!=e.pattern->name)return false;
            const auto* binding=graph_.names.find(base->scope,e.pattern->name);
            return binding&&function(binding->value)==target;
        }
        case ViewOp::Copy:return target==view_complete_->copy_constructor;
        case ViewOp::Move:return target==view_complete_->move_constructor;
        case ViewOp::Assign:return target==view_complete_->move_assignment;
        case ViewOp::Direct:
            return e.pattern&&(e.pattern==views_.failure?target==views_.failure:
                view_instances_.contains(target)&&PatternOf(target)==e.pattern);
        }
        return false;
    }
    // The per-owner demand lists keep a single entry per distinct
    // target. The independent use log preserves the multiplicities.
    bool view_demand_list(const DemandList* list,ViewSet& expected,bool root) {
        for(const auto* n=list;n;n=n->next) {
            if(!step(UINT32_MAX)||!n->function)return false;
            if(root&&n->function->owner!=view_complete_->scope&&!view_instances_.contains(n->function))continue;
            if(!n->call||!expected.erase(n->function))return false;
        }
        return expected.empty();
    }
    bool prepare_view_closure() {
        const auto* c=views_.entries[0].instance;
        if(!c||!c->complete)return view_roots_.empty()&&view_inputs_.empty();
        if(!views_.pattern||!units_.narrow||(view_roots_.empty()&&!string_fp_.emit[0]&&!text_owner_.verified)||!view_record(c))return false;
        for(const auto& item:view_inputs_) {
            const auto* f=item.first;
            if(!f||item.second.empty()||!f->odr_use_observations||f->odr_use_observations==UINT8_MAX||
               !view_instances_.insert(f).second)return false;
        }
        if(const auto* f=c->copy_constructor) {
            if(f->definition_demanded||f->used||!f->implicit||!f->trivial)return false;
            if(f->odr_use_observations&&(view_inputs_.empty()||!view_transfer(f,false,true)))return false;
        }
        for(const auto* f:{c->copy_assignment,c->destructor})
            if(f&&(f->odr_use_observations||f->definition_demanded||f->used||!f->implicit||!f->trivial))return false;
        for(const auto* f:{c->move_constructor,c->move_assignment}) {
            if(!f)continue;
            if(f->used||f->definition_demanded||!f->implicit||!f->trivial)return false;
            if(f->odr_use_observations&&!view_transfer(f,f==c->move_assignment))return false;
        }
        for(const auto* v:analyzer_.demanded_variables())
            if(!v||v->owner==c->scope||!step(UINT32_MAX))return false;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||uses->size()>budget_)return false;
        budget_-=uses->size();
        std::unordered_map<const FunctionEntity*,unsigned> incoming;
        std::unordered_map<const FunctionEntity*,ViewSet> demands;
        std::unordered_map<const FunctionEntity*,std::vector<const FunctionEntity*>> calls;
        std::vector<const FunctionEntity*> pending;
        ViewSet roots,failures;
        for(const auto& edge:*uses) {
            const auto* src=edge.caller;
            const auto* dst=edge.target;
            if(!dst||view_roots_.contains(dst))return false;
            // A selected formatter is an inline member, so its emit
            // demand belongs to that member instead of the TU root.
            if(string_fp_emit(edge)||string_view_edge(edge)) {
                if(!view_instances_.contains(dst))return false;
                pending.push_back(dst);
                ++incoming[dst];
                continue;
            }
            const auto entry=view_roots_.find(src);
            if(entry==view_roots_.end()&&!view_instances_.contains(src)) {
                if(dst->owner==c->scope||view_instances_.contains(dst))return false;
                continue;
            }
            if(!edge.call)return false;
            if(entry!=view_roots_.end()) {
                if(dst!=entry->second||!view_instances_.contains(dst)||!roots.insert(src).second)return false;
                pending.push_back(dst);
                demands[nullptr].insert(dst);
            }else {
                // Every selected call must correspond to exactly one
                // independently recorded lexical call or trivial transfer.
                auto& expected=view_inputs_.contains(src)?view_inputs_.at(src):view_edges_[PatternOf(src)];
                bool matched=false;
                for(auto& e:expected) {
                    if(!step(UINT32_MAX))return false;
                    if(!view_match(e,dst))continue;
                    e=expected.back();
                    expected.pop_back();
                    matched=true;
                    break;
                }
                if(!matched)return false;
                demands[src].insert(dst);
                if(dst==views_.failure)failures.insert(src);
            }
            if(view_instances_.contains(dst)) {
                ++incoming[dst];
                if(entry==view_roots_.end())calls[src].push_back(dst);
            }
        }
        if(roots.size()!=view_roots_.size()||!view_demand_list(graph_.root_demands,demands[nullptr],true))return false;
        for(const auto* f:view_instances_)
            if(!step(UINT32_MAX)||f->odr_use_observations!=incoming[f]||!view_demand_list(f->demands,demands[f],false)||
               !(view_inputs_.contains(f)?view_inputs_.at(f):view_edges_[PatternOf(f)]).empty())return false;
        ViewSet reached;
        for(std::size_t i=0;i<pending.size();++i) {
            if(!step(UINT32_MAX))return false;
            const auto* f=pending[i];
            if(!reached.insert(f).second)continue;
            for(const auto* g:calls[f])pending.push_back(g);
        }
        if(reached.size()!=view_instances_.size())return false;
        for(const auto* f:failures)if(!allow_dormant_terminator(views_.failure,f))return false;
        for(const auto& pair:view_roots_) {
            out_.dormant_view_methods.push_back(pair.first);
            view_projected_.insert(pair.second);
        }
        for(const auto* f:view_instances_)out_.dormant_view_methods.push_back(f);
        return true;
    }
