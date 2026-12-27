// Exact diagnostic-only source enrollment. No lower/ABI/member admission.
// Keep the old source scope unchanged; an observed plan always refuses.
    static const FunctionEntity* unexpected_member_function(const Decl* d) {
        const Binding* b=nullptr;
        if(d&&d->kind==DeclKind::SpecialMember)b=static_cast<const SpecialMemberDecl*>(d)->declared;
        else if(d&&d->kind==DeclKind::Function)b=static_cast<const FunctionDecl*>(d)->declared;
        return b&&b->kind==BindingKind::Function&&b->entity&&b->entity->kind==EntityKind::Function?
            static_cast<const FunctionEntity*>(b->entity):nullptr;
    }
    static const InitDeclarator* unexpected_local_decl(const Stmt* stmt) {
        if(!stmt||stmt->kind!=StmtKind::Declaration)return nullptr;
        const auto* d=static_cast<const DeclarationStmt*>(stmt)->declaration;
        if(!d||d->kind!=DeclKind::Simple)return nullptr;
        const auto& s=static_cast<const SimpleDecl&>(*d);
        return !s.attributes&&!s.decomposition&&s.declarators.size==1?&s.declarators[0]:nullptr;
    }
    static const VariableEntity* unexpected_local_variable(const InitDeclarator* d,const FunctionEntity* f) {
        const auto* v=d&&d->declared&&d->declared->entity&&d->declared->entity->kind==EntityKind::Variable?
            static_cast<const VariableEntity*>(d->declared->entity):nullptr;
        // The analyzed function's root compound has its own exact
        // immediate guarded lexical Block, not Function ownership.
        const auto* owner=v?v->owner:nullptr;
        return v&&owner&&owner->kind==ScopeKind::Block&&owner->parent==f->scope&&owner->guarded&&
            !owner->selection_init&&!owner->entity&&d->declared->declared_in==owner&&!v->member&&!v->is_static&&
            !v->is_extern&&!v->is_thread_local&&!v->is_constexpr&&!v->alignment_request?v:nullptr;
    }
    static bool unexpected_const_ref(const Type* t,const Type* target) {
        return t&&t->kind==TypeKind::LValueReference&&!t->cv&&t->element&&t->element->cv==kConst&&
            target&&target->unqualified&&t->element->unqualified&&
            t->element->unqualified->canonical==target->unqualified->canonical;
    }
    static bool unexpected_direct_ref(const Expr* e,const Type* target) {
        const auto* c=e&&e->facts?e->facts->conversion:nullptr;
        return target&&target->element&&c&&c->form==ConversionForm::Reference&&c->rank==ConversionRank::Exact&&
            !c->temporary&&!c->constructor&&!c->argument&&!c->after&&!c->ambiguous&&!c->rvalue_reference&&
            c->first==LvalueTransform::None&&c->second==ValueConversion::None&&
            c->target&&c->target->canonical==target->canonical&&c->result&&target->element&&
            c->result->canonical==target->element->canonical;
    }

    // Only a fresh diagnostic source pass may use the prior exact
    // enrollment of this actual semantic graph. All other declarations
    // continue through the unchanged source checker.
    bool unexpected_enrolled_template(const TemplateDecl& t,const Scope* lexical) {
        const auto* p=unexpected_enrolled_;
        if(!p||summaries_||!p->destination||!p->destination->type||
           !t.parameters||t.parameters->parameters.size!=1||TemplateConstraint(t)||
           !t.declaration||!lexical||lexical->kind!=ScopeKind::Namespace)return false;
        const auto* wp=t.parameters->parameters[0];
        if(!wp||wp->kind!=TemplateParameterKind::Type||wp->pack||wp->default_type||!wp->name)return false;
        const auto* cls=ClassOf(p->destination->type);
        const auto* primary=cls&&cls->templ?cls->templ->pattern:nullptr;
        const auto* cf=primary?primary->templ:nullptr;
        if(!primary||primary->owner!=lexical||!cf||!cf->head||!cf->definition_parameters||
           cf->definition!=p->primary_pattern||!primary->scope||primary->scope->entity!=primary||
           cf->role!=TemplateRole::Template||cf->partials||cf->partial_positions||
           cf->explicit_specialization||cf->explicit_instantiation||cf->extern_instantiation||cf->alias_stand_in||
           !primary->name)return false;
        const auto* tag=graph_.names.find(lexical,primary->name);
        if(!tag||!tag->tag||!IsClassTemplate(tag->tag)||tag->tag->entity!=primary)return false;
        if(t.declaration->kind==DeclKind::Class) {
            const auto& decl=static_cast<const ClassDecl&>(*t.declaration);
            if(out_.unexpected_source_rule_primaries||decl.specifier.kind!=DeclSpecKind::Class||
               decl.specifier.class_specifier!=p->primary_pattern||
               cf->head->count!=1||cf->head->trailing_pack!=1||!cf->head->parameters||
               !selector_type_head(wp,cf->head->parameters[0],cf->definition_parameters,0,false,
                  cf->head->defaults?cf->head->defaults[0]:nullptr,
                  cf->head->default_values?cf->head->default_values[0]:nullptr))return false;
            ++out_.unexpected_source_rule_primaries;return true;
        }
        if(t.declaration->kind!=DeclKind::DeductionGuide||t.declaration!=p->guide_written||
           out_.unexpected_source_rule_guides||!p->guide_declaration||!p->guide_selected||!p->argument)return false;
        const auto* w=graph_.unexpected_guide_observations.declaration(p->guide_declaration);
        const auto* selected=graph_.unexpected_guide_observations.selection(p->argument);
        const auto* h=HeadOf(p->guide_declaration);
        const auto* ft=p->guide_declaration->type?p->guide_declaration->type->canonical:nullptr;
        const auto* st=p->guide_selected->type?p->guide_selected->type->canonical:nullptr;
        if(!w||!selected||w->declaration!=p->guide_written||w->function!=p->guide_declaration||
           w->owner!=primary||selected->owner!=primary||selected->declared!=w->function||
           selected->selected!=p->guide_selected||selected->argument!=p->argument||
           !p->initializer||!p->initializer->facts||
           selected->location!=p->initializer->location||!same_type(selected->result,p->initializer->facts->type)||
           !h||h->count!=1||h->trailing_pack!=1||!h->parameters||!h->parameters[0]||
           h->parameters[0]->name!=wp->name||!ft||ft->param_count!=1||ft->variadic||
           !same_type(ft->params[0],h->parameters[0]->type)||
           !st||st->param_count!=1||st->variadic||!p->source||!same_type(st->params[0],p->source->type))return false;
        ++out_.unexpected_source_rule_guides;return true;
    }
    // Actual whole-provider source plan, not a name-based declaration
    // permission. Observe the two selected guide arguments again directly
    // from the exact Return expressions. No lookup creates a specialization.
    bool expected_provider_declaration_scope() const {
        return !summaries_||(grouped_observation_&&grouped_expected_);
    }
    bool prepare_expected_primary_pair(const ClassEntity* result,const Type* error_type) {
        const auto* rf=result?result->templ:nullptr;
        const auto& pair=graph_.expected_primary_constraint_observations.rows();
        if(!rf||rf->role!=TemplateRole::Specialization||rf->dependent||rf->partial||
           rf->explicit_specialization||rf->explicit_instantiation||rf->extern_instantiation||rf->alias_stand_in||
           !rf->pattern||rf->argument_count!=2||!rf->arguments||pair.size()!=2)return false;
        const ExpectedPrimaryConstraintObservation* own[2]={};
        for(const auto& q:pair) {
            if(q.owner!=result||q.ordinal>1||own[q.ordinal]||!q.pattern||!q.copy||
               !q.original||!q.concrete||q.original==q.concrete||!q.selected||
               q.bits!=1||!q.complete_suffix||q.new_demands!=1||q.consumed!=1||
               q.consumed_member!=q.selected||q.prior_demands||q.prior_storage_read||
               analyzer_.read_through_storage(q.selected)||
               !same_type(q.argument,rf->arguments[q.ordinal])||
               graph_.expected_primary_constraint_observations.find(q.concrete)!=&q)return false;
            for(const auto* v:analyzer_.demanded_variables())if(v==q.selected)return false;
            own[q.ordinal]=&q;
        }
        if(!own[0]||!own[1]||own[0]->pattern!=own[1]->pattern||own[0]->copy!=own[1]->copy||
           own[0]->pattern==own[0]->copy||own[0]->selected==own[1]->selected||
           own[0]->original==own[1]->original||own[0]->concrete==own[1]->concrete||
           own[0]->pattern->members.size<2||own[0]->copy->members.size<2||
           own[0]->pattern->members[0]!=own[0]->original||own[0]->pattern->members[1]!=own[1]->original||
           own[0]->copy->members[0]!=own[0]->concrete||own[0]->copy->members[1]!=own[1]->concrete||
           !same_type(own[1]->argument,error_type))return false;
        expected_provider_primary_[0]=own[0];expected_provider_primary_[1]=own[1];
        return true;
    }
    void prepare_grouped_caller_primary() {
        const auto& rows=grouped_expected_->caller_plan.reads;
        const auto* result=rows[0].owner?ClassOf(rows[0].owner->type):nullptr;
        if(!grouped_expected_->record||!prepare_expected_primary_pair(result,grouped_expected_->record->type))return;
        // An actual concrete alias of the selected expected class names
        // the inert unexpected<E> specialization in this graph. No lookup
        // creates an instantiation, and caller CTAD is never inferred.
        if(graph_.unexpected_guide_observations.selection_count())return;
        const auto* written=graph_.unexpected_guide_observations.sole_written();
        const auto* primary=written?written->owner:nullptr;
        const auto* pair=expected_provider_primary_[0];
        const auto* expected_primary=result->templ->pattern;
        if(!primary||!written->function||!written->declaration||primary->owner!=expected_primary->owner||
           !pair->pattern||!pair->copy||pair->pattern->members.size!=pair->copy->members.size||
           !expected_primary->templ||!expected_primary->templ->head||expected_primary->templ->head->count!=2)return;
        const auto* head=expected_primary->templ->head;
        if(!head->parameters||!head->parameters[1]||!head->parameters[1]->name)return;
        unsigned matched=0;
        for(unsigned i=0;i<pair->copy->members.size;++i) {
            const auto* original=pair->pattern->members[i];const auto* clone=pair->copy->members[i];
            if(!original||!clone||original->kind!=DeclKind::Alias||clone->kind!=DeclKind::Alias)continue;
            const auto& a=static_cast<const AliasDecl&>(*original);const auto& ca=static_cast<const AliasDecl&>(*clone);
            const auto* b=ca.declared;const auto* ty=b?b->type:nullptr;
            const auto* cl=ty?ClassOf(ty):nullptr;const auto* f=cl?cl->templ:nullptr;
            if(!f||f->pattern!=primary)continue;
            const auto* name=transform_name(a.type);
            if(++matched!=1||a.attributes||ca.attributes||a.name!=ca.name||!b||b->kind!=BindingKind::TypeAlias||
               b->declared_in!=result->scope||!b->entity||b->entity->owner!=result->scope||!binding_identity(b)||
               !name||name->global||name->dependent_qualifier||name->components.size!=1||
               name->last().identifier!=primary->name||!name->last().has_arguments||name->last().arguments.size!=1||
               !selector_written_type_arg(name->last().arguments[0],head->parameters[1]->name)||
               f->role!=TemplateRole::Specialization||f->dependent||f->partial||f->explicit_specialization||
               f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
               f->argument_count!=1||!f->arguments||!same_type(f->arguments[0],expected_provider_primary_[1]->argument))return;
        }
        if(matched!=1)return;
        expected_caller_unexpected_primary_=primary;
        expected_provider_guide_=written;
    }
    void prepare_expected_provider_unexpected(const TranslationUnit& tree) {
        if(!expected_provider_declaration_scope()||allocation_role_||unexpected_enrolled_)return;
        if(summaries_&&!grouped_expected_->provider){prepare_grouped_caller_primary();return;}
        const auto& rows=graph_.unexpected_constraint_observations.rows();
        if(rows.size()!=1||graph_.unexpected_guide_observations.selection_count()!=2)return;
        const auto& x=rows[0];
        if(!x.owner||!x.owner->templ||!x.owner->templ->pattern||!x.pattern||!x.copy||
           !x.selected||!x.argument||!x.complete_suffix||x.new_demands!=1||x.consumed!=1||
           x.consumed_member!=x.selected||x.prior_demands||x.prior_storage_read||
           analyzer_.read_through_storage(x.selected))return;
        for(const auto* v:analyzer_.demanded_variables())if(v==x.selected)return;
        NativeExpectedProviderPlan plan;
        if(summaries_)plan=grouped_expected_->provider_plan;
        else if(!BuildNativeExpectedProviderPlan(tree,graph_,builtin_begin_,builtin_end_,plan))return;
        const auto* primary=x.owner->templ->pattern;
        const UnexpectedGuideObservations::Written* written=nullptr;
        const UnexpectedGuideObservations::Selected* selections[2]={};
        unsigned count=0;
        for(const auto& ret:plan.returns) {
            if(!ret.inner)continue;
            const auto* e=ret.statement?ret.statement->value:nullptr;
            if(count>=2||!e||e->kind!=ExprKind::FunctionalCast||!e->facts||
               e->facts->entity!=ret.inner||ClassOf(e->facts->type)!=x.owner)return;
            const auto& cast=static_cast<const FunctionalCastExpr&>(*e);
            if(cast.braced||cast.aggregate||cast.arguments.size!=1)return;
            const auto* arg=cast.arguments[0];
            if(!arg||!arg->facts||!same_type(arg->facts->type,x.argument))return;
            const auto* selected=graph_.unexpected_guide_observations.selection(arg);
            const auto* w=selected?graph_.unexpected_guide_observations.declaration(selected->declared):nullptr;
            if(!selected||!w||!w->function||!w->declaration||!selected->selected||
               selected->owner!=primary||w->owner!=primary||selected->declared!=w->function||
               selected->argument!=arg||selected->location!=e->location||
               !same_type(selected->result,e->facts->type)||
               (written&&written!=w)||(count&&selections[0]==selected))return;
            written=w;selections[count++]=selected;
        }
        if(count!=2||!written)return;
        expected_provider_unexpected_=&x;expected_provider_guide_=written;
        for(unsigned i=0;i<2;++i)expected_provider_selections_[i]=selections[i];
        if(!prepare_expected_primary_pair(plan.returns[0].result,x.argument))return;
        expected_provider_plan_=plan;
    }
    bool expected_provider_unexpected_template(const TemplateDecl& t,const Scope* lexical) {
        const auto* x=expected_provider_unexpected_;
        const auto* written=expected_provider_guide_;
        const bool caller=expected_caller_unexpected_primary_!=nullptr;
        if((!caller&&!x)||!written||!expected_provider_declaration_scope()||!t.parameters||t.parameters->parameters.size!=1||
           TemplateConstraint(t)||!t.declaration||!lexical||lexical->kind!=ScopeKind::Namespace)return false;
        const auto* wp=t.parameters->parameters[0];
        if(!wp||wp->kind!=TemplateParameterKind::Type||wp->pack||wp->default_type||!wp->name)return false;
        const auto* primary=written->owner;
        const auto* cf=primary?primary->templ:nullptr;
        if(!primary||(caller?primary!=expected_caller_unexpected_primary_:x->owner->templ->pattern!=primary)||
           primary->owner!=lexical||!cf||!cf->head||!cf->definition_parameters||!cf->definition||
           (!caller&&cf->definition!=x->pattern)||
           !primary->scope||primary->scope->entity!=primary||cf->role!=TemplateRole::Template||
           cf->partials||cf->partial_positions||cf->explicit_specialization||cf->explicit_instantiation||
           cf->extern_instantiation||cf->alias_stand_in||!primary->name)return false;
        const auto* tag=graph_.names.find(lexical,primary->name);
        if(!tag||!tag->tag||!IsClassTemplate(tag->tag)||tag->tag->entity!=primary)return false;
        if(t.declaration->kind==DeclKind::Class) {
            const auto& decl=static_cast<const ClassDecl&>(*t.declaration);
            if(out_.expected_provider_unexpected_primaries||decl.specifier.kind!=DeclSpecKind::Class||
               decl.specifier.class_specifier!=cf->definition||
               cf->head->count!=1||cf->head->trailing_pack!=1||!cf->head->parameters||
               !selector_type_head(wp,cf->head->parameters[0],cf->definition_parameters,0,false,
                   cf->head->defaults?cf->head->defaults[0]:nullptr,
                   cf->head->default_values?cf->head->default_values[0]:nullptr))return false;
            ++out_.expected_provider_unexpected_primaries;return true;
        }
        if(t.declaration->kind!=DeclKind::DeductionGuide||t.declaration!=written->declaration||
           out_.expected_provider_unexpected_guides)return false;
        const auto* h=HeadOf(written->function);
        const auto* ft=written->function->type?written->function->type->canonical:nullptr;
        if(!h||h->count!=1||h->trailing_pack!=1||!h->parameters||!h->parameters[0]||
           h->parameters[0]->name!=wp->name||!ft||ft->param_count!=1||ft->variadic||
           !same_type(ft->params[0],h->parameters[0]->type))return false;
        if(caller) {
            const auto* result=ClassOf(ft->element);const auto* rf=result?result->templ:nullptr;
            if(!rf||rf->pattern!=primary||rf->argument_count!=1||!rf->arguments||
               !same_type(rf->arguments[0],h->parameters[0]->type)||
               graph_.unexpected_guide_observations.selection_count())return false;
            ++out_.expected_provider_unexpected_guides;return true;
        }
        for(const auto* selected:expected_provider_selections_) {
            const auto* st=selected&&selected->selected&&selected->selected->type?
                selected->selected->type->canonical:nullptr;
            if(!selected||selected->owner!=primary||selected->declared!=written->function||
               graph_.unexpected_guide_observations.selection(selected->argument)!=selected||
               !st||st->param_count!=1||st->variadic||!same_type(st->params[0],x->argument)||
               ClassOf(selected->result)!=x->owner)return false;
        }
        ++out_.expected_provider_unexpected_guides;
        out_.expected_provider_unexpected_selections+=2;
        return true;
    }
    // Exact actual nonvoid primary declaration only. The forward partial
    // specialization remains a separate unsupported declaration, as do
    // all runtime uses and aliases. Never admit a selected partial.
    bool expected_provider_primary_template(const TemplateDecl& t,const Scope* lexical) {
        const auto* a=expected_provider_primary_[0];
        const auto* b=expected_provider_primary_[1];
        if(!a||!b||!expected_provider_declaration_scope()||out_.expected_provider_primary_declarations||
           !t.parameters||t.parameters->parameters.size!=2||TemplateConstraint(t)||
           !t.declaration||t.declaration->kind!=DeclKind::Class||!lexical||
           lexical->kind!=ScopeKind::Namespace)return false;
        const auto* concrete=a->owner;
        const auto* primary=concrete&&concrete->templ?concrete->templ->pattern:nullptr;
        const auto* cf=primary?primary->templ:nullptr;
        const auto& decl=static_cast<const ClassDecl&>(*t.declaration);
        if(!primary||primary->owner!=lexical||!primary->scope||primary->scope->entity!=primary||
           !primary->name||!cf||cf->role!=TemplateRole::Template||!cf->head||
           !cf->definition_parameters||cf->definition!=a->pattern||
           cf->explicit_specialization||cf->explicit_instantiation||cf->extern_instantiation||
           cf->alias_stand_in||decl.specifier.kind!=DeclSpecKind::Class||
           decl.specifier.class_specifier!=a->pattern||cf->head->count!=2||
           cf->head->trailing_pack!=2||!cf->head->parameters)return false;
        const auto* tag=graph_.names.find(lexical,primary->name);
        if(!tag||!tag->tag||!IsClassTemplate(tag->tag)||tag->tag->entity!=primary)return false;
        for(unsigned i=0;i<2;++i) {
            const auto* wp=t.parameters->parameters[i];
            if(!wp||wp->kind!=TemplateParameterKind::Type||wp->pack||wp->default_type||!wp->name||
               !selector_type_head(wp,cf->head->parameters[i],cf->definition_parameters,i,false,
                   cf->head->defaults?cf->head->defaults[i]:nullptr,
                   cf->head->default_values?cf->head->default_values[i]:nullptr))return false;
        }
        if(t.parameters->parameters[0]->name==t.parameters->parameters[1]->name||
           cf->head->parameters[0]==cf->head->parameters[1])return false;
        ++out_.expected_provider_primary_declarations;
        out_.expected_provider_primary_constraints+=2;
        return true;
    }
    bool expected_provider_void_forward_template(const TemplateDecl& t,const Scope* lexical) {
        const auto* a=expected_provider_primary_[0];
        if(!a||!expected_provider_declaration_scope()||out_.expected_provider_primary_declarations!=1||
           out_.expected_provider_primary_constraints!=2||out_.expected_provider_void_forward_declarations||
           !t.parameters||t.parameters->parameters.size!=1||TemplateConstraint(t)||
           !t.declaration||t.declaration->kind!=DeclKind::Class||!lexical||
           lexical->kind!=ScopeKind::Namespace)return false;
        const auto* wp=t.parameters->parameters[0];
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        const auto* n=spec.kind==DeclSpecKind::Elaborated?spec.name:nullptr;
        const auto* primary=a->owner&&a->owner->templ?a->owner->templ->pattern:nullptr;
        if(!primary||primary->owner!=lexical||!primary->name||!wp||wp->kind!=TemplateParameterKind::Type||
           wp->pack||wp->default_type||!wp->name||spec.keyword!=primary->key||!n||n->global||
           n->dependent_qualifier||n->typename_keyword||n->components.size!=1||
           n->last().kind!=NameComponentKind::Identifier||n->last().identifier!=primary->name||
           n->last().template_keyword||!n->last().has_arguments||n->last().arguments.size!=2)return false;
        const auto& av=n->last().arguments[0];
        const auto& ae=n->last().arguments[1];
        if(av.pack||av.expression||!selector_void_default(av.type)||!selector_written_type_arg(ae,wp->name))return false;
        const auto* tag=graph_.names.find(lexical,primary->name);
        if(!tag||!tag->tag||!IsClassTemplate(tag->tag)||tag->tag->entity!=primary)return false;
        const auto* partial=analyzer_.observed_void_forward_partial(n);
        const auto* f=partial?partial->templ:nullptr;
        const auto* h=f?f->head:nullptr;
        if(!partial||partial->owner!=lexical||partial->name!=primary->name||partial->key!=primary->key||
           partial->complete||partial->members||partial->member_count||partial->bases||partial->base_count||
           !f||f->role!=TemplateRole::Partial||f->pattern!=primary||!f->dependent||f->definition||
           f->definition_state!=FactState::NotStarted||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->alias_stand_in||f->argument_count!=2||!f->arguments||
           !h||h->count!=1||h->trailing_pack!=1||!h->parameters||
           !selector_type_head(wp,h->parameters[0],f->definition_parameters,0,false,
              h->defaults?h->defaults[0]:nullptr,h->default_values?h->default_values[0]:nullptr)||
           !f->arguments[0]||f->arguments[0]->cv||!IsVoid(f->arguments[0])||
           !same_type(f->arguments[1],h->parameters[0]->type))return false;
        ++out_.expected_provider_void_forward_observed;
        if(!analyzer_.no_existing_void_first_class_specialization(primary))return false;
        ++out_.expected_provider_void_forward_declarations;return true;
    }
    const Scope* expected_provider_alias_scope() const {
        const auto* q=expected_provider_primary_[1];
        const auto* record=q?ClassOf(q->argument):nullptr;
        return expected_provider_declaration_scope()&&out_.expected_provider_void_forward_declarations==1&&record&&
            record->owner&&record->owner->kind==ScopeKind::Namespace?record->owner:nullptr;
    }
    bool expected_provider_void_pointer(const Type* ty) {
        return ty&&ty->kind==TypeKind::Pointer&&!ty->cv&&ty->target==target_model::Target::Linux&&
            ty->dependence!=2&&checked_type(ty)&&ty->element&&!ty->element->cv&&IsVoid(ty->element)&&
            checked_type(ty->element);
    }
    bool expected_provider_int32(const Type* ty) {
        return ty&&ty->kind==TypeKind::Fundamental&&!ty->cv&&ty->target==target_model::Target::Linux&&
            ty->fundamental==FundamentalType::Int&&FundamentalTypeSize(ty->fundamental,ty->target)==4&&
            checked_type(ty);
    }
    static bool expected_provider_plain_function(const Type* ty,unsigned arity) {
        return ty&&ty->kind==TypeKind::Function&&!ty->cv&&!ty->function_cv&&ty->ref==RefQualifier::None&&
            !ty->variadic&&!ty->bound&&!ty->owner&&ty->dependence!=2&&ty->param_count==arity&&ty->params;
    }
    // Only actual lexical declaration identities, not a function-pointer
    // value, call, address, storage, alias-through-reference or ABI rule.
    bool expected_provider_declaration_alias(const AliasDecl& a,const Scope* lexical) {
        const auto* owner=expected_provider_alias_scope();
        const auto* b=a.declared;
        if(!owner||owner!=lexical||!a.type||a.attributes||!a.name||!b||b->name!=a.name||
           b->kind!=BindingKind::TypeAlias||b->aligned_alias||b->declared_in!=owner||
           !b->entity||b->entity->kind!=EntityKind::Typedef||b->entity->owner!=owner||
           !b->type||b->type->cv||b->type->dependence==2||!binding_identity(b))return false;
        const auto* entry=graph_.names.find(owner,a.name);
        if(!entry||entry->type!=b)return false;
        const auto* ty=b->type;
        const auto* result=expected_provider_primary_[0]->owner;
        if(ClassOf(ty)==result&&same_type(ty,result->type)) {
            if(expected_provider_result_alias_)return false;
            expected_provider_result_alias_=b;
        }else {
            const auto* sig=ty->kind==TypeKind::Pointer?ty->element:nullptr;
            if(expected_provider_task_alias_||ty->target!=target_model::Target::Linux||
               !expected_provider_plain_function(sig,2)||!checked_type(sig)||
               !expected_provider_int32(sig->element)||!expected_provider_void_pointer(sig->params[0])||
               !same_type(sig->params[1],expected_provider_primary_[0]->argument))return false;
            expected_provider_task_alias_=b;
        }
        ++out_.expected_provider_declaration_aliases;
        ++out_.lookup_identity_checks;
        return true;
    }
    void observe_expected_provider_alias_prototype(const Binding* b,const Scope* lexical) {
        const auto* owner=expected_provider_alias_scope();
        if(!owner||owner!=lexical||!expected_provider_task_alias_||!expected_provider_result_alias_)return;
        const auto* f=function(b);
        const auto* sig=f&&f->type?f->type->canonical:nullptr;
        if(!f||b->kind!=BindingKind::Function||b->declared_in!=owner||f->owner!=owner||
           f->defined||f->body||f->member||f->templated||f->instantiated||f->c_linkage||f->internal_linkage||
           f->deleted||f->default_arguments||f->definition_demanded||f->demand_node||f->used||
           !explicit_abi_supported(f)||!binding_identity(b)||!expected_provider_plain_function(sig,4)||
           !checked_type(sig)||!same_type(sig->params[0],expected_provider_primary_[0]->argument)||
           !expected_provider_int32(sig->params[1])||!same_type(sig->params[2],expected_provider_task_alias_->type)||
           !expected_provider_void_pointer(sig->params[3])||
           !same_type(sig->params[3],expected_provider_task_alias_->type->element->params[0]))return;
        if(!b->name)return;
        const auto* entry=graph_.names.find(owner,b->name);
        if(!entry||!entry->functions||entry->functions->binding!=b||entry->functions->next)return;
        unsigned i=2;
        if(same_type(sig->element,expected_provider_result_alias_->type))i=0;
        else if(same_type(sig->element,expected_provider_primary_[0]->argument))i=1;
        if(i==2)return;
        if(expected_provider_alias_prototypes_[i]) {
            unknown(UINT32_MAX,"ambiguous expected provider declaration-only prototype");return;
        }
        expected_provider_alias_prototypes_[i]=f;
        ++out_.expected_provider_alias_prototypes;
    }
    const Scope* expected_provider_assertion_namespace(const Name* n) {
        if(!n||n->global||n->dependent_qualifier||n->typename_keyword||n->components.size!=2)return nullptr;
        const auto& first=n->components[0];const auto& last=n->components[1];
        if(first.kind!=NameComponentKind::Identifier||first.template_keyword||first.has_arguments||
           last.kind!=NameComponentKind::Identifier||last.template_keyword)return nullptr;
        const auto* entry=graph_.names.find(graph_.global,first.identifier);
        const auto* b=entry?entry->type:nullptr;
        if(!b||b->kind!=BindingKind::Namespace||!b->entity||b->entity->kind!=EntityKind::Namespace||
           b->declared_in!=graph_.global||b->entity->owner!=graph_.global||b->entity->name!=first.identifier)return nullptr;
        const auto* ns=static_cast<const NamespaceEntity*>(b->entity);
        return ns->scope&&ns->scope->entity==ns&&ns->scope->parent==graph_.global?ns->scope:nullptr;
    }
    bool expected_provider_assertion_arg(const TemplateArgument& arg,const Type* actual) {
        if(arg.pack)return false;
        const Name* n=nullptr;
        if(arg.type&&!arg.expression)n=transform_name(arg.type);
        else if(!arg.type&&arg.expression&&arg.expression->kind==ExprKind::Id)n=static_cast<const IdExpr*>(arg.expression)->name;
        const auto* ns=expected_provider_assertion_namespace(n);
        if(!ns||n->last().has_arguments)return false;
        const auto* entry=graph_.names.find(ns,n->last().identifier);
        const auto* b=entry?entry->type:nullptr;
        if(!b||b->declared_in!=ns||!b->entity||
           (b->kind!=BindingKind::TypeAlias&&b->kind!=BindingKind::Type)||
           !binding_identity(b)||!same_type(b->type,actual))return false;
        if(b->entity->owner==ns&&!b->introduced_by_using)return true;
        // The actual selected cstdint exposes its global U64 typedef
        // through a namespace using-declaration. Check that same binding
        // identity, not a coincidentally equal written integer type.
        if(!b->introduced_by_using||b->kind!=BindingKind::TypeAlias||
           b->entity->owner!=graph_.global||!wide_unsigned(actual))return false;
        const auto* origin=graph_.names.find(graph_.global,n->last().identifier);
        const auto* ob=origin?origin->type:nullptr;
        return ob&&ob->kind==BindingKind::TypeAlias&&ob->declared_in==graph_.global&&
            ob->entity==b->entity&&binding_identity(ob)&&same_type(ob->type,b->type);
    }
    bool expected_provider_identity_assertion(const StaticAssertDecl& d,const Scope* lexical) {
        const auto* q=expected_provider_primary_[0];const auto* b=expected_provider_result_alias_;
        if(!q||!b||!expected_provider_declaration_scope()||(summaries_&&!grouped_expected_->provider)||out_.expected_provider_declaration_aliases!=2||
           out_.expected_provider_alias_prototypes!=2||out_.expected_provider_identity_assertions||
           !lexical||lexical!=graph_.global||d.has_message||!d.condition||
           d.condition->kind!=ExprKind::BuiltinTrait)return false;
        const auto& trait=static_cast<const BuiltinTraitExpr&>(*d.condition);
        const auto* f=trait.facts;
        const auto* observation=graph_.class_identity_assertion_observations.find(&trait);
        const auto* result=q->owner;
        if(trait.trait!=GnuTrait::IsSame||trait.types.size!=2||trait.operand||!f||
           f->category!=ValueCategory::PRValue||!(f->flags&kFolded)||f->value!=1||!f->type||
           f->type->kind!=TypeKind::Fundamental||f->type->fundamental!=FundamentalType::Bool||f->type->cv||
           !observation||observation->assertion!=&d||observation->scope!=lexical||observation->bits!=1||
           !same_type(observation->result,f->type)||!same_type(observation->first,result->type)||
           !same_type(observation->second,result->type)||!same_type(observation->first,b->type))return false;
        const auto* alias=transform_name(trait.types[0]);
        const auto* written=transform_name(trait.types[1]);
        const auto* ns=expected_provider_assertion_namespace(alias);
        const auto* primary=result->templ?result->templ->pattern:nullptr;
        const auto* primary_ns=expected_provider_assertion_namespace(written);
        if(!ns||ns!=b->declared_in||alias->last().has_arguments||alias->last().identifier!=b->name||
           !primary||primary_ns!=primary->owner||!written->last().has_arguments||
           written->last().identifier!=primary->name||written->last().arguments.size!=2)return false;
        const auto* alias_entry=graph_.names.find(ns,alias->last().identifier);
        const auto* primary_entry=graph_.names.find(primary_ns,written->last().identifier);
        if(!alias_entry||alias_entry->type!=b||!primary_entry||!primary_entry->tag||
           !IsClassTemplate(primary_entry->tag)||primary_entry->tag->entity!=primary||
           !expected_provider_assertion_arg(written->last().arguments[0],expected_provider_primary_[0]->argument)||
           !expected_provider_assertion_arg(written->last().arguments[1],expected_provider_primary_[1]->argument))return false;
        ++out_.expected_provider_identity_assertions;return true;
    }
    bool expected_provider_layout_written(const TypeId* type,unsigned index,const ClassEntity* actual) {
        const auto* n=transform_name(type);
        const auto* ns=expected_provider_assertion_namespace(n);
        if(!ns||!actual)return false;
        const auto* entry=graph_.names.find(ns,n->last().identifier);
        if(!entry)return false;
        if(index==0)return !n->last().has_arguments&&entry->type==expected_provider_result_alias_&&
            ns==expected_provider_result_alias_->declared_in&&same_type(entry->type->type,actual->type);
        if(index==2) {
            const auto* b=entry->type;
            return !n->last().has_arguments&&b&&b->kind==BindingKind::Type&&b->entity==actual&&
                actual->owner==ns&&b->declared_in==ns&&binding_identity(b);
        }
        const auto* primary=actual->templ?actual->templ->pattern:nullptr;
        return index==1&&primary&&primary->owner==ns&&entry->tag&&IsClassTemplate(entry->tag)&&
            entry->tag->entity==primary&&n->last().has_arguments&&n->last().arguments.size==1&&
            expected_provider_assertion_arg(n->last().arguments[0],expected_provider_primary_[1]->argument);
    }
    // Source-only identity and six exact class layout queries. No global
    // storage or physical authorization follows; mandatory pending finding.
    bool expected_provider_layout_declaration(const SimpleDecl& s,const InitDeclarator& i,const Scope* lexical) {
        if(!expected_provider_declaration_scope()||(summaries_&&!grouped_expected_->provider)||out_.expected_provider_identity_assertions!=1||expected_provider_layout_object_)return false;
        const std::array<const ClassEntity*,3> actual{expected_provider_primary_[0]->owner,
            expected_provider_unexpected_->owner,ClassOf(expected_provider_primary_[1]->argument)};
        const auto site=ObserveNativeExpectedLayoutCore(graph_,s,i,lexical,actual,expected_provider_primary_[0]->argument,
            [&](const Binding* b){return binding_identity(b);},
            [&](const Type* t){return checked_type(t);},
            [&](const Type* a,const Type* b){return same_type(a,b);},
            [&](const TypeId* t,unsigned n,const ClassEntity* cls){return expected_provider_layout_written(t,n,cls);});
        if(!site.observed())return false;
        expected_provider_layout_object_=site.variable;expected_provider_layout_location_=site.location;
        expected_provider_layout_values_=site.values;
        ++out_.expected_provider_layout_objects;out_.expected_provider_layout_queries+=6;
        return true;
    }
    bool expected_provider_function_source(const FunctionEntity* f,const Definition& d) {
        if((summaries_&&!grouped_provider_runtime_ready_)||allocation_role_||unexpected_enrolled_||!expected_provider_primary_[0]||
           !expected_provider_primary_[1]||!expected_provider_layout_object_||
           out_.expected_provider_unexpected_primaries!=1||out_.expected_provider_unexpected_guides!=1||
           out_.expected_provider_unexpected_selections!=2||out_.expected_provider_primary_declarations!=1||
           out_.expected_provider_primary_constraints!=2||out_.expected_provider_void_forward_declarations!=1||
           out_.expected_provider_declaration_aliases!=2||out_.expected_provider_alias_prototypes!=2||
           out_.expected_provider_identity_assertions!=1||out_.expected_provider_layout_objects!=1||
           out_.expected_provider_layout_queries!=6||order_.size()!=3||definitions_.size()!=3||
           !f||f->owner!=graph_.global||!f->defined||f->member||f->templated||f->instantiated||
           f->is_constexpr||f->is_consteval||f->deleted||f->constructor||f->destructor||
           f->c_linkage||f->internal_linkage||f->default_arguments||!f->scope||f->scope->entity!=f||
           !f->body||d.body!=f->body||!f->body->body||f->body->try_block||f->body->ctor_initializer||
           f->body->body->items.size!=1||!f->type||!f->type->canonical)return false;
        const auto* sig=f->type->canonical;
        if(!expected_provider_plain_function(sig,1)||!checked_type(sig)||
           !same_type(sig->element,expected_provider_primary_[0]->owner->type)||
           !same_type(sig->params[0],expected_provider_primary_[0]->argument))return false;
        // Reconcile the entire actual collected function set, not just a
        // selected name or coincidentally shaped return site.
        for(const auto* actual:order_) {
            unsigned matches=0;
            for(const auto& p:expected_provider_plan_.returns)matches+=p.function==actual;
            if(matches!=1)return false;
        }
        for(unsigned i=0;i<expected_provider_plan_.returns.size();++i) {
            const auto& p=expected_provider_plan_.returns[i];
            if(p.function!=f)continue;
            const uint8_t bit=uint8_t(1u<<i);
            if((expected_provider_function_mask_&bit)||!p.statement||
               p.statement->kind!=StmtKind::Return||f->body->body->items[0]!=p.statement||
               p.result!=expected_provider_primary_[0]->owner||
               !p.parameter||p.parameter->kind!=EntityKind::Parameter||p.parameter->owner!=f->scope||
               !p.parameter->name||!same_type(p.parameter->type,sig->params[0])||
               !p.value||p.value->kind!=ExprKind::Id||!p.value->facts||p.value->facts->entity!=p.parameter||
               !p.outer||!p.storage||!p.tag||!p.active||!p.dtors[0]||!p.dtors[1]||!p.dtors[2])return false;
            const auto* param=graph_.names.find(f->scope,p.parameter->name);
            if(!param||!param->value||param->value->entity!=p.parameter||
               param->value->declared_in!=f->scope||!same_type(param->value->type,sig->params[0]))return false;
            const bool error=p.enumerator!=nullptr;
            if(error) {
                if(!p.inner||!p.getter||!p.copy||!p.kind||!p.index||!p.dtors[3]||
                   !p.enumerator->facts||p.enumerator->facts->category!=ValueCategory::PRValue)return false;
            }else if(p.inner||p.getter||p.copy||p.kind||p.index||p.dtors[3])return false;
            // The retained complete actual provider plan independently
            // checked the selected outer/inner constructor bodies,
            // trivial destruction, active member/tag and all operands.
            // Nothing here constitutes a runtime call or return ABI proof.
            expected_provider_function_mask_|=bit;
            ++out_.expected_provider_source_functions;
            ++out_.expected_provider_source_returns;
            if(error)++out_.expected_provider_source_errors;else ++out_.expected_provider_source_values;
            return true;
        }
        return false;
    }
    bool unexpected_enrolled_alias(const Binding* b) {
        const auto* p=unexpected_enrolled_;
        if(!p||!b||!b->entity||!b->declared_in||b->declared_in->kind!=ScopeKind::Namespace||
           b->entity->owner!=b->declared_in||!b->type||b->type->cv||!p->source||!p->fields[0]||
           !p->fields[0]->variable||!binding_identity(b))return false;
        uint8_t bit=0;
        if(same_type(b->type,p->source->type)&&checked_class(b->type)&&
           wide_record_classes_.contains(ClassOf(b->type)))bit=1;
        else if(same_type(b->type,p->fields[0]->variable->type)&&enum_type(b->type))bit=2;
        if(!bit||(unexpected_alias_mask_&bit))return false;
        unexpected_alias_mask_|=bit;++out_.unexpected_source_rule_aliases;return true;
    }
    bool unexpected_enrolled_owner(const VariableEntity* object,const Initializer* init,uint32_t loc) {
        const auto* p=unexpected_enrolled_;
        if(!p||out_.unexpected_source_rule_owners||function_!=p->function||object!=p->destination||
           !p->source||!p->constructor||!p->copy||!p->argument||!p->initializer||
           !init||init->kind!=InitializerKind::Assign||bare(init->expression)!=p->initializer||
           !p->initializer->facts||p->initializer->facts->entity!=p->constructor||
           object->owner!=p->source->owner||!object->type||object->type->cv!=kConst||
           !loops_.empty()||scopes_.empty()||locals_.contains(object)||!checked_class(p->source->type)||
           !wide_record_classes_.contains(ClassOf(p->source->type))||owner_loans_.contains(p->source))return false;
        const auto own=locals_.find(p->source);
        bool checked_source=false;
        for(const auto& o:out_.checked_objects)
            if(o.function==function_&&o.variable==p->source&&o.wide_record)checked_source=true;
        if(own==locals_.end()||!own->second.admitted||own->second.origin!=Origin::automatic||own->second.owner||
           !checked_source||
           named(p->argument)!=p->source||!p->argument->facts||
           p->argument->facts->category!=ValueCategory::LValue||
           !unexpected_direct_ref(p->argument,p->constructor->type->canonical->params[0]))return false;
        remember(object,{Origin::automatic,true,nullptr},loc);
        if(!locals_.contains(object)||!locals_.at(object).admitted)return false;
        ++out_.unexpected_source_rule_owners;return true;
    }
    unsigned unexpected_enrolled_leaf(const Expr* e) const {
        const auto* p=unexpected_enrolled_;e=bare(e);
        if(!p||!e||function_!=p->function||!p->destination)return 2;
        const auto own=locals_.find(p->destination);
        if(own==locals_.end()||!own->second.admitted||own->second.origin!=Origin::automatic||
           own->second.owner||!loops_.empty())return 2;
        for(unsigned i=0;i<2;++i)if(e==p->leaves[i])return i;
        return 2;
    }
    bool unexpected_enrolled_read(const Expr* e) {
        const auto* p=unexpected_enrolled_;e=bare(e);
        const unsigned i=unexpected_enrolled_leaf(e);
        if(i>=2||(unexpected_read_mask_&(1u<<i))||!wide_record_read_operands_.contains(e)||
           !p->fields[i]||!p->fields[i]->variable||!p->getter||!e->facts||
           e->kind!=ExprKind::Member||e->facts->entity!=p->fields[i]->variable||
           e->facts->category!=ValueCategory::LValue||(e->facts->flags&kOperatorCall)||
           !e->facts->type||e->facts->type->cv!=kConst||
           !same_type(e->facts->type->unqualified,p->fields[i]->variable->type))return false;
        const auto& m=static_cast<const MemberExpr&>(*e);
        const auto* ce=bare(m.base);
        if(m.op!=TokenKind::OP_DOT||ce!=p->getter_calls[i]||!ce||ce->kind!=ExprKind::Call||
           !ce->facts||ce->facts->entity!=p->getter||!(ce->facts->flags&kDirectCall)||
           ce->facts->category!=ValueCategory::LValue)return false;
        const auto& call=static_cast<const CallExpr&>(*ce);const auto* callee=bare(call.callee);
        if(!callee||callee->kind!=ExprKind::Member||!callee->facts||callee->facts->entity!=p->getter||
           !call.arguments.empty())return false;
        const auto& acc=static_cast<const MemberExpr&>(*callee);
        const auto* receiver=callee->facts->conversion?callee->facts->conversion->target:nullptr;
        if(acc.op!=TokenKind::OP_DOT||named(acc.base)!=p->destination||
           !unexpected_const_ref(receiver,p->destination->type)||!unexpected_direct_ref(callee,receiver))return false;
        // Actual const enum/U64 lvalue becomes the identical unqualified
        // scalar value. Do not generalize enum_type to const/reference.
        const auto* cv=e->facts->conversion;const auto* field=p->fields[i]->variable->type;
        if(!cv||cv->form!=ConversionForm::Standard||cv->rank!=ConversionRank::Exact||
           cv->constructor||cv->argument||cv->after||cv->ambiguous||cv->qualification||
           cv->temporary||cv->rvalue_reference||cv->function_lvalue||cv->implicit_object||
           cv->initializer_list||cv->array_list||cv->c_array_extension!=CArrayPointerExtension::None||
           cv->first!=LvalueTransform::LvalueToRvalue||cv->second!=ValueConversion::None||
           !same_type(cv->target,field)||!same_type(cv->result,field)||
           !(i==0?enum_type(field):wide_unsigned(field)))return false;
        ++out_.conversion_checks;++out_.member_access_checks;
        unexpected_read_mask_|=uint8_t(1u<<i);++out_.unexpected_source_rule_reads;
        return true;
    }
    void observe_unexpected_local_source() {
        if(summaries_)return;
        out_.unexpected_source_guide_declarations=graph_.unexpected_guide_observations.declaration_count();
        out_.unexpected_source_guide_selections=graph_.unexpected_guide_observations.selection_count();
        for(const auto& x:graph_.unexpected_constraint_observations.rows()) {
            if(!step(UINT32_MAX))return;
            if(!x.owner||!x.pattern||!x.copy||!x.selected||!x.complete_suffix||!x.consumed||
               x.consumed_member!=x.selected||x.new_demands!=x.consumed||x.prior_demands||x.prior_storage_read||
               analyzer_.read_through_storage(x.selected))continue;
            bool demanded=false;for(const auto* v:analyzer_.demanded_variables())if(v==x.selected)demanded=true;
            if(demanded)continue;
            const auto* owner=x.owner;const auto* record=ClassOf(x.argument);const auto* fields=checked_class(x.argument);
            if(!record||!fields||fields->size()!=2||!wide_record_classes_.contains(record)||
               !enum_type((*fields)[0]->variable->type)||!wide_unsigned((*fields)[1]->variable->type)||
               !owner->complete||owner->key!=TokenKind::KW_CLASS||owner->anonymous||owner->bases||owner->base_count||
               owner->dynamic||owner->polymorphic||!owner->user_declared_constructor||!owner->not_aggregate||
               owner->members_initialized||owner->has_conversion_functions||owner->packed||owner->pack||
               owner->alignment_request||owner->member_count!=1||
               (owner->destructor&&(!owner->destructor->trivial||owner->destructor->deleted)))continue;
            const auto* outer=owner->members;
            if(!outer||outer->next||owner->last_member!=outer||outer->ordinal||outer->access!=Access::Private||
               outer->bit_field||outer->packed||outer->overlapping||!outer->variable||
               outer->variable->kind!=EntityKind::Variable||outer->variable->owner!=owner->scope||
               !same_type(outer->variable->type,x.argument))continue;
            const auto* field=static_cast<const VariableEntity*>(outer->variable);
            const auto* primary=owner->templ?owner->templ->pattern:nullptr;
            const auto* head=primary&&primary->templ?primary->templ->head:nullptr;
            const auto bound_field=[](const Decl* d)->const Entity* {
                if(!d||d->kind!=DeclKind::Simple)return nullptr;
                const auto& s=static_cast<const SimpleDecl&>(*d);
                return s.declarators.size==1&&s.declarators[0].declared?s.declarators[0].declared->entity:nullptr;
            };
            const auto* original=bound_field(x.pattern->members[1]);
            if(!primary||!head||head->count!=1||!head->parameters||!original||
               original->kind!=EntityKind::Variable||original->owner!=primary->scope||
               !same_type(original->type,head->parameters[0]->type)||original->name!=field->name||
               bound_field(x.copy->members[1])!=field)continue;
            if(!field->member||field->is_static||field->is_mutable||field->member_initializer||
               field->data_member!=outer)continue;
            uint64_t bytes=0,alignment=0;
            if(!analyzer_.object_layout(owner->type,bytes,alignment)||owner->layout!=FactState::Done||
               bytes!=16||alignment!=8||outer->offset||record->layout!=FactState::Done||
               record->size!=16||record->alignment!=8||(*fields)[0]->offset||(*fields)[1]->offset!=64)continue;
            ++out_.unexpected_source_layouts;
            const auto* ctor=unexpected_member_function(x.copy->members[3]);
            const auto* getter=unexpected_member_function(x.copy->members[4]);
            const auto* old_ctor=unexpected_member_function(x.pattern->members[3]);
            const auto* old_getter=unexpected_member_function(x.pattern->members[4]);
            const auto* mutable_getter=unexpected_member_function(x.copy->members[5]);
            if(!ctor||!getter||!old_ctor||!old_getter||!mutable_getter||ctor==getter||getter==mutable_getter||
               ctor->owner!=owner->scope||getter->owner!=owner->scope||mutable_getter->owner!=owner->scope||
               PatternOf(ctor)!=old_ctor||PatternOf(getter)!=old_getter||
               !ctor->defined||!ctor->instantiated||!ctor->constructor||!ctor->is_explicit||
               !ctor->is_constexpr||!ctor->nothrow||!ctor->inline_member||ctor->is_virtual||ctor->deleted||
               ctor->delegation||!ctor->scope||!ctor->body||!ctor->body->body||
               !ctor->body->body->items.empty()||ctor->body->try_block||!ctor->body->ctor_initializer||
               ctor->body->ctor_initializer->initializers.size!=1||ctor->init_count!=1||!ctor->inits)continue;
            const auto* ct=ctor->type?ctor->type->canonical:nullptr;
            if(!ct||ct->kind!=TypeKind::Function||ct->variadic||ct->param_count!=1||
               !unexpected_const_ref(ct->params[0],x.argument))continue;
            const auto& sub=ctor->inits[0];const auto* mi=sub.mem_initializer;
            const auto* copy=sub.constructor;
            // The analyzed plan marks an explicit direct member
            // mem-initializer designated, even for ordinary parentheses.
            if(sub.member!=outer||sub.base||sub.default_initializer||sub.forwards||!sub.designated||sub.inner_count||
               !mi||mi!=&ctor->body->ctor_initializer->initializers[0]||mi->braced||mi->pack||
               mi->arguments.size!=1||!copy||copy->owner!=record->scope||!copy->constructor||
               copy->copy_kind!=CopyKind::CopyConstructor||!copy->trivial||copy->deleted||
               !copy->type||copy->type->canonical->param_count!=1||
               !unexpected_const_ref(copy->type->canonical->params[0],x.argument))continue;
            const auto* param=mi->arguments[0];const auto* parameter=named(param);
            if(!parameter||parameter->kind!=EntityKind::Parameter||parameter->owner!=ctor->scope||
               !same_type(parameter->type,ct->params[0])||!param->facts||
               param->facts->category!=ValueCategory::LValue||
               !unexpected_direct_ref(param,copy->type->canonical->params[0]))continue;
            ++out_.unexpected_source_constructors;
            const auto* gt=getter->type?getter->type->canonical:nullptr;
            if(!getter->defined||!getter->instantiated||getter->constructor||getter->is_static||getter->is_virtual||
               getter->deleted||!getter->is_constexpr||!getter->nothrow||!getter->inline_member||
               !gt||gt->kind!=TypeKind::Function||gt->variadic||gt->param_count||gt->function_cv!=kConst||
               gt->ref!=RefQualifier::LValue||!unexpected_const_ref(gt->element,x.argument)||
               !getter->scope||!getter->body||!getter->body->body||getter->body->try_block||
               getter->body->ctor_initializer||getter->body->body->items.size!=1)continue;
            const auto* ret=getter->body->body->items[0];
            if(!ret||ret->kind!=StmtKind::Return)continue;
            const auto* re=static_cast<const ValueStmt*>(ret)->value;
            if(named(re)!=field||!re->facts||re->facts->category!=ValueCategory::LValue||
               !unexpected_direct_ref(re,gt->element))continue;
            ++out_.unexpected_source_getters;
            for(const auto& [fn,definition]:definitions_) {
                if(!step(definition.loc))return;
                if(!fn||fn->member||!fn->scope||!fn->type||fn->type->canonical->param_count||
                   !int32(fn->type->canonical->element)||!definition.body||!definition.body->body)continue;
                const auto& body=definition.body->body->items;
                if(body.size!=5)continue;
                const auto* src=unexpected_local_decl(body[0]);const auto* dst=unexpected_local_decl(body[1]);
                const auto* sv=unexpected_local_variable(src,fn);const auto* dv=unexpected_local_variable(dst,fn);
                if(!sv||!dv||sv==dv||sv->owner!=dv->owner||!same_type(sv->type,x.argument)||sv->constructor||dv->type->cv!=kConst||
                   ClassOf(dv->type)!=owner||!src->initializer||src->initializer->kind!=InitializerKind::Braced||
                   !dst->initializer||dst->initializer->kind!=InitializerKind::Assign)continue;
                const auto* si=src->initializer->expression;
                if(!si||si->kind!=ExprKind::BracedInit||!si->facts||!same_type(si->facts->type,x.argument))continue;
                const auto& list=static_cast<const BracedInitList&>(*si);
                if(list.designators||list.has_c_designators||list.union_member||list.result_source||
                   list.facts->single_class_element||list.elements.size!=2||
                   !wide_record_input(list.elements[0],(*fields)[0]->variable->type)||
                   !wide_record_input(list.elements[1],(*fields)[1]->variable->type))continue;
                ++out_.unexpected_source_initialized;
                const auto* di=bare(dst->initializer->expression);
                if(!di||di->kind!=ExprKind::FunctionalCast||!di->facts||di->facts->entity!=ctor||
                   di->facts->category!=ValueCategory::PRValue||ClassOf(di->facts->type)!=owner)continue;
                const auto& cast=static_cast<const FunctionalCastExpr&>(*di);
                if(cast.braced||cast.aggregate||cast.arguments.size!=1)continue;
                const auto* arg=cast.arguments[0];
                if(named(arg)!=sv||!arg->facts||arg->facts->category!=ValueCategory::LValue||
                   !unexpected_direct_ref(arg,ct->params[0]))continue;
                const auto* guide=graph_.unexpected_guide_observations.selection(arg);
                const auto* declared=guide?graph_.unexpected_guide_observations.declaration(guide->declared):nullptr;
                if(!guide||!declared||guide->owner!=owner->templ->pattern||declared->owner!=guide->owner||
                   guide->location!=di->location||guide->argument!=arg||
                   !guide->result||guide->result->canonical!=di->facts->type->canonical||
                   !guide->selected||!guide->selected->type||guide->selected->type->canonical->param_count!=1||
                   !same_type(guide->selected->type->canonical->params[0],x.argument))continue;
                ++out_.unexpected_source_guides;
                ++out_.unexpected_source_destinations;
                NativeStrictUnexpectedPlan plan;
                plan.function=fn;plan.source=sv;plan.destination=dv;plan.constructor=ctor;plan.copy=copy;
                plan.getter=getter;plan.parent=outer;plan.fields[0]=(*fields)[0];plan.fields[1]=(*fields)[1];
                plan.source_initializer=si;plan.initializer=di;plan.argument=arg;
                plan.primary_pattern=x.pattern;plan.guide_written=declared->declaration;
                plan.guide_declaration=guide->declared;plan.guide_selected=guide->selected;
                bool valid=true;
                for(uint32_t i=0;i<2;++i) {
                    const auto* b=body[2+i];if(!b||b->kind!=StmtKind::If){valid=false;break;}
                    const auto& branch=static_cast<const IfStmt&>(*b);
                    if(branch.condition.declaration||branch.is_constexpr||branch.consteval_kind!=IfStmt::Consteval::None||
                       branch.else_branch||!branch.then_branch||branch.then_branch->kind!=StmtKind::Return) {valid=false;break;}
                    const auto* cond=expected_binary(branch.condition.expression,TokenKind::OP_NE);
                    if(!cond||!cond->facts||!cond->facts->type||
                       cond->facts->type->fundamental!=FundamentalType::Bool||
                       !wide_record_input(cond->right,(*fields)[i]->variable->type)) {valid=false;break;}
                    const auto* leaf=bare(cond->left);
                    if(!leaf||leaf->kind!=ExprKind::Member||!leaf->facts||
                       leaf->facts->entity!=(*fields)[i]->variable||leaf->facts->category!=ValueCategory::LValue||
                       !leaf->facts->type||leaf->facts->type->cv!=kConst||
                       !same_type(leaf->facts->type->unqualified,(*fields)[i]->variable->type)) {valid=false;break;}
                    const auto& member=static_cast<const MemberExpr&>(*leaf);
                    const auto* ce=bare(member.base);
                    if(member.op!=TokenKind::OP_DOT||!ce||ce->kind!=ExprKind::Call||!ce->facts||
                       ce->facts->entity!=getter||!(ce->facts->flags&kDirectCall)||
                       ce->facts->category!=ValueCategory::LValue||!same_type(ce->facts->type,gt->element->element)) {valid=false;break;}
                    const auto& call=static_cast<const CallExpr&>(*ce);const auto* callee=bare(call.callee);
                    if(!call.arguments.empty()||!callee||callee->kind!=ExprKind::Member||!callee->facts||
                       callee->facts->entity!=getter) {valid=false;break;}
                    const auto& access=static_cast<const MemberExpr&>(*callee);
                    const auto* receiver=callee->facts->conversion?callee->facts->conversion->target:nullptr;
                    if(access.op!=TokenKind::OP_DOT||named(access.base)!=dv||
                       !unexpected_const_ref(receiver,dv->type)||!unexpected_direct_ref(callee,receiver)) {valid=false;break;}
                    uint64_t status=0;
                    if(!literal_int32(static_cast<const ValueStmt*>(branch.then_branch)->value,status)) {valid=false;break;}
                    plan.getter_calls[i]=ce;plan.leaves[i]=leaf;plan.comparisons[i]=cond;plan.return_bits[i]=static_cast<uint32_t>(status);
                    ++out_.unexpected_source_reads;
                }
                const auto* last=body[4];uint64_t status=0;
                if(!valid||!last||last->kind!=StmtKind::Return||
                   !literal_int32(static_cast<const ValueStmt*>(last)->value,status))continue;
                plan.return_bits[2]=static_cast<uint32_t>(status);
                // The current focused scope has one executable source
                // body, and only these two selected local member demands.
                // This does not prove call-site demand elimination.
                if(definitions_.size()!=1)continue;
                bool found_ctor=false,found_getter=false,other=false;
                const auto demands=[&](const DemandList* node) {
                    for(;node;node=node->next) {
                        if(!step(UINT32_MAX)){other=true;return;}
                        const auto* f=node->function;
                        if(!f){other=true;return;}
                        if(f->owner!=owner->scope)continue;
                        if(!node->call){other=true;return;}
                        if(f==ctor)found_ctor=true;
                        else if(f==getter)found_getter=true;
                        else {other=true;return;}
                    }
                };
                demands(graph_.root_demands);demands(fn->demands);
                for(const auto* f:analyzer_.explicit_instantiations())
                    if(f&&f->owner==owner->scope)other=true;
                for(const auto* c:analyzer_.explicit_class_instantiations())if(c==owner)other=true;
                if(other||!found_ctor||!found_getter)continue;
                out_.unexpected_source_demands+=2;
                ++out_.unexpected_source_enrollments;
                out_.unexpected_local_plans.push_back(plan);
                if(!unexpected_enrolled_)
                    unknown(di->location,"unexpected local source enrolled; fieldwise lowering and ABI proof remain unsupported");
            }
        }
    }
