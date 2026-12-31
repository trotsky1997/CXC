// SPDX-License-Identifier: Apache-2.0
// A family of deferred predicates preceding contiguous storage. Each
// operand is checked against its lexical and semantic bindings. No value,
// allocation, instantiation or lifetime can be inferred from this audit.
    struct VectorTraits {
        enum Role : unsigned { Shape, Key, Pair, Moves, Supported, Copy, Text, TextRef,
            Range, Forward, Wrap, U32, U64, Double, String, Recursive, Values, Nested, Done };
        unsigned next=Shape;
        const Scope* detail=nullptr;
        const ClassEntity* classes[Done]{};
        const ClassEntity* boolean=nullptr;
        const Identifier* member=nullptr;
        const ClassEntity* array=nullptr;
        const FunctionEntity *unevaluated=nullptr,*limit=nullptr,*allocation=nullptr;
        const Type* read=nullptr;
        struct Use {
            const ClassEntity* family;
            unsigned location;
            unsigned repeats;
            unsigned seen=0;
            const ClassEntity* actual=nullptr;
            unsigned cv=0;
        };
        std::vector<Use> calls;
    } vec_;
    using VP=VectorTraits;
    struct VectorPattern {
        const ClassEntity* c;
        const Scope* ns() const {return c->owner;}
        const Scope* from() const {return c->templ->definition_parameters;}
        uint32_t point() const {return c->templ->definition_ordinal;}
        const TemplateParameterEntity* arg(unsigned i=0) const {return c->templ->head->parameters[i];}
        const Identifier* id(unsigned i=0) const {return arg(i)->name;}
        const ClassSpecifier* spec() const {return c->templ->definition;}
        const NameComponent& name() const {return spec()->name->last();}
    };
    bool vec_visible(const VectorPattern& w,const Scope* ns,const NameComponent& n) {
        if(!ns||!n.identifier||!w.point()||!element_lookup(w.from(),ns,n.identifier,n.location,w.point()))return false;
        const auto* e=graph_.names.find(ns,n.identifier);
        const auto* b=e?e->type:nullptr;
        return b&&!e->value&&!e->functions&&(!b->hidden||(b->entity&&b->entity->kind==EntityKind::AliasTemplate))&&!b->invisible&&!b->introduced_by_using&&
            b->declared_in==ns&&b->ordinal&&b->ordinal<=w.point();
    }
    // Require the actual dependent integral_constant<bool,expression>
    // selected at the base site. There is no materialized BaseClass.
    const Expr* vec_boolean(const VectorPattern& w) {
        const auto& base=w.spec()->bases[0];
        const auto* ns=w.ns()->parent;
        if(!invoke_base(base,true)||base.name->components.size!=1||w.c->bases||w.c->base_count||
           !w.c->dependent_bases||!invoke_component(base.name->last(),1)||!vec_visible(w,ns,base.name->last()))return nullptr;
        const auto& a=base.name->last().arguments[0];
        const auto* entry=graph_.names.find(ns,base.name->last().identifier);
        const auto it=checked_boolean_aliases_.find(entry->type);
        if(a.type||a.pack||!a.expression||it==checked_boolean_aliases_.end())return nullptr;
        const auto* t=graph_.logical_or_base_type(&base);
        const auto* c=t&&t->kind==TypeKind::Class?ClassOf(t):nullptr;
        const auto* f=c?c->templ:nullptr;
        if(!f||!record_form_identity(it->second,c,false)||!same_type(c->type,t)||
           NativeStrictTemplateAudit::existing_family(analyzer_,it->second,f->arguments,2)!=c||
           f->dependent_repeats||!checked_type(f->arguments[0])||f->arguments[0]->cv||
           f->arguments[0]->kind!=TypeKind::Fundamental||f->arguments[0]->fundamental!=FundamentalType::Bool)return nullptr;
        const auto* q=f->arguments[1];
        if(!q||!checked_type(q)||q->kind!=TypeKind::TemplateParameter||q->cv||!q->entity||
           q->entity->kind!=EntityKind::TemplateParameter)return nullptr;
        const auto* p=static_cast<const TemplateParameterEntity*>(q->entity);
        if(!p->non_type||p->pack||p->template_template||p->qualifier||p->expression!=a.expression||
           p->expression_scope!=w.from()||!p->canonical||!p->canonical->non_type||
           p->canonical->expression!=p->expression||p->canonical->expression_scope!=p->expression_scope||
           !same_type(q,p->type)||(p->value_type&&!same_type(p->value_type,f->arguments[0])))return nullptr;
        if(vec_.boolean&&vec_.boolean!=it->second)return nullptr;
        vec_.boolean=it->second;
        vec_.member=trivial_copy_value_member(vec_.boolean);
        return vec_.member?a.expression:nullptr;
    }
    bool vec_header(const TemplateDecl& t,const VectorPattern& w,unsigned count,unsigned parent) {
        const auto* c=w.c;
        const auto* f=c->templ;
        const auto* h=f->head;
        const auto* params=t.parameters;
        const auto* ns=w.ns();
        const bool partial=parent<VP::Done;
        const auto* primary=partial?vec_.classes[parent]:c;
        if(!primary||alloc_tag(ns,w.name().identifier)!=primary||f->role!=(partial?TemplateRole::Partial:TemplateRole::Template)||
           f->pattern!=(partial?primary:nullptr)||f->alias_stand_in||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||f->definition_state!=FactState::NotStarted||!c->scope||c->scope->entity!=c||
           c->scope->parent!=w.from()||c->scope->directives||!checked_type(c->type)||ClassOf(c->type)!=c||c->type->cv||
           !c->complete||!c->empty||c->dynamic||c->polymorphic||c->anonymous||c->name!=w.name().identifier||
           c->pack||c->packed||c->alignment_request||c->may_alias||c->members||c->member_count||
           c->user_declared_constructor||c->inherits_constructors||c->members_initialized||!w.point()||
           !isolated_at(ns,w.point())||!h||!h->parameters||!params||params->parameters.size!=count||
           h->count!=count||h->trailing_pack!=count||h->argument_defaults||
           !NativeStrictTemplateAudit::unconstrained(analyzer_,h)||!w.from()||w.from()->parent!=ns||
           w.from()->kind!=ScopeKind::TemplateParameters||w.from()->directives)return false;
        if(!invoke_component(w.name(),partial?primary->templ->head->count:0)||
           (partial&&(f->argument_count!=w.name().arguments.size||!f->arguments||f->partials))||
           (!partial&&(f->arguments||f->argument_count)))return false;
        for(unsigned i=0;i<count;++i) {
            const auto* p=w.arg(i);
            const auto* written=params->parameters[i];
            const auto* def=h->defaults?h->defaults[i]:nullptr;
            if(!p||!written||p->owner!=w.from()||!step(t.location))return false;
            if(count==3&&i==2) {
                if(written->kind!=TemplateParameterKind::Type||written->name||written->pack||written->default_value||
                   !selector_void_default(written->default_type)||def!=written->default_type||p->name||p->non_type||
                   p->template_template||p->pack||p->index!=i||!p->canonical||!p->type||p->type->cv||
                   p->type->kind!=TypeKind::TemplateParameter||!checked_type(p->type)||
                   (h->default_values&&h->default_values[i]))return false;
            }else if(!selector_type_head(written,p,w.from(),i,false,def,h->default_values?h->default_values[i]:nullptr))return false;
        }
        return true;
    }
    const NameComponent* vec_value(const VectorPattern& w,const Expr* e,const Scope* ns,unsigned n,
                                    const ClassEntity*& family) {
        const auto* q=expected_id(e);
        if(!q||q->global||q->typename_keyword||q->components.size!=2||!invoke_component(q->last(),0)||
           !invoke_component(q->components[0],n)||q->last().identifier!=vec_.member||
           !vec_visible(w,ns,q->components[0]))return nullptr;
        family=alloc_tag(ns,q->components[0].identifier);
        return family?&q->components[0]:nullptr;
    }
    const NameComponent* vec_same(const VectorPattern& w,const Expr* e) {
        const ClassEntity* c=nullptr;
        const auto* n=vec_value(w,e,w.ns()->parent,2,c);
        const auto it=same_type_patterns_.find(c);
        return n&&it!=same_type_patterns_.end()&&it->second.partial&&predicate_value_name(c)==vec_.member?n:nullptr;
    }
    bool vec_shape(const VectorPattern& w,const Expr* e) {
        using K=TokenKind;
        const auto* a=expected_binary(e,K::OP_LAND);
        const auto* b=a?expected_binary(a->left,K::OP_LAND):nullptr;
        const auto* c=b?expected_binary(b->left,K::OP_LAND):nullptr;
        const auto* d=c?expected_binary(c->left,K::OP_LAND):nullptr;
        const auto* test=a?invoke_trait(a->right,GnuTrait::IsObject,1):nullptr;
        if(!d||!test||!expected_param_name(transform_name(test->types[0]),w.id()))return false;
        const auto* cv=vec_same(w,d->left);
        const auto* no=vec_same(w,record_negated(d->right));
        if(!cv||!no||!selector_written_type_arg(cv->arguments[0],w.id())||!selector_written_type_arg(no->arguments[0],w.id()))
            return false;
        const auto& second=cv->arguments[1];
        const auto* q=second.type?transform_name(second.type):expected_id(second.expression);
        const auto* rt=w.ns()->parent;
        const auto it=cv_compositions_.find(transform_named_alias(q,rt));
        if(second.pack||it==cv_compositions_.end()||it->second.ref_first||!vec_visible(w,rt,q->last())||
           !selector_written_type_arg(q->last().arguments[0],w.id()))return false;
        const auto& bit=no->arguments[1];
        if(!bit.type||bit.expression||bit.pack||bit.type->specifiers.size!=1||
           !cursor_keyword(bit.type->specifiers[0],K::KW_BOOL)||!selector_empty_declarator(bit.type->declarator))return false;
        const ClassEntity *ref=nullptr,*arr=nullptr;
        const auto* x=vec_value(w,record_negated(c->right),rt,1,ref);
        const auto* y=vec_value(w,record_negated(b->right),w.ns(),1,arr);
        if(!x||!y||!selector_written_type_arg(x->arguments[0],w.id())||!selector_written_type_arg(y->arguments[0],w.id())||
           !reference_or_patterns_.contains(ref)||reference_or_patterns_.at(ref).bool_primary!=vec_.boolean||
           !array_declarations_.contains(arr)||!array_family(arr)||predicate_value_name(arr)!=vec_.member)return false;
        const auto* formed=analyzer_.existing_unary_class_specialization(arr,w.arg()->type);
        const auto* f=formed?formed->templ:nullptr;
        if(!f||f->pattern!=arr||f->specialization_location!=y->location||f->dependent_repeats!=1||
           !f->dependent||f->partial||f->explicit_instantiation||f->explicit_specialization||f->extern_instantiation||
           f->definition||f->alias_stand_in||f->definition_parameters||f->definition_state!=FactState::NotStarted||
           formed->complete||formed->scope||formed->layout!=FactState::NotStarted||!checked_type(formed->type)||
           ClassOf(formed->type)!=formed||f->argument_count!=1||!f->arguments||f->arguments[0]!=w.arg()->type->canonical)return false;
        vec_.array=formed;
        return true;
    }
#include "sema/native_strict_vec_count.inc"
#include "sema/native_strict_vec_transfer.inc"
#include "sema/native_strict_vec_range.inc"
    bool vec_body(const VectorPattern& w) {
        const auto n=vec_.next;
        if(n==VP::Key||n==VP::Text||n==VP::Range||n==VP::Wrap||n==VP::Recursive) {
            const auto* b=same_type_base(w.c,false);
            const auto& base=w.spec()->bases[0];
            return b&&b->templ->pattern==vec_.boolean&&up_bool_base(w.c,false)&&
                element_lookup(w.from(),w.ns()->parent,base.name->last().identifier,base.location,w.point());
        }
        if(n==VP::String)return vec_text_base(w);
        const auto* e=vec_boolean(w);
        if(!e)return false;
        switch(n) {
        case VP::Shape:return vec_shape(w,e);
        case VP::Pair:return vec_pair(w,e);
        case VP::Moves:return vec_move(w,e);
        case VP::Supported:return vec_supported(w,e);
        case VP::Copy:return vec_copy(w,e);
        case VP::Forward:return vec_range(w,e);
        case VP::Values:return vec_values(w,e);
        case VP::Nested:return vec_nested(w,e);
        case VP::TextRef:case VP::U32:case VP::U64:case VP::Double:return vec_constructor(w,e);
        default:return false;
        }
    }
    static unsigned vec_parent(unsigned role) {
        if(role==VP::Pair)return VP::Key;
        if(role==VP::TextRef)return VP::Text;
        if(role==VP::Forward)return VP::Range;
        if(role==VP::Values)return VP::Recursive;
        if((role>=VP::U32&&role<=VP::String)||role==VP::Nested)return VP::Wrap;
        return VP::Done;
    }
    bool vec_declaration(const TemplateDecl& t,const Scope* ns) {
        if(!cursors_.api||!cursors_.policy||!cursors_.rt||!slot_.address||!slot_.address->owner||
           slot_.address->owner->parent!=cursors_.rt||grouped_observation_||!tag_mode(ns)||
           ns->parent!=cursors_.rt||(vec_.detail&&vec_.detail!=ns)||!t.parameters||t.kind!=DeclKind::Template||
           TemplateConstraint(t))return false;
        if(vec_.next==VP::Done)return vec_functions(t);
        const auto* spec=alloc_spec(t);
        if(!spec||spec->key!=TokenKind::KW_STRUCT||spec->attributes||spec->storage||spec->pack||spec->final||
           !spec->members.empty()||spec->bases.size!=1||!spec->has_base_clause||!spec->name||spec->name->global||
           spec->name->typename_keyword||spec->name->dependent_qualifier||spec->name->components.size!=1)return false;
        if(!vec_.detail&&!spec->bases[0].dependent)return false;
        const auto* c=selector_definition(spec,t.location);
        if(!c||!c->templ||c->owner!=ns||c->templ->definition!=spec)return false;
        VectorPattern w{c};
        const unsigned counts[]={1,1,2,1,1,2,2,1,3,2,3,1,1,1,1,3,2,2};
        const unsigned i=vec_.next;
        if(!vec_header(t,w,counts[i],vec_parent(i))||!vec_body(w))return false;
        vec_.detail=ns;
        vec_.classes[vec_.next++]=c;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool vec_instance(const SpecializationKey& k,const Entity* s,bool& adapter) {
        if(!vec_.detail)return true;
        // Reconcile both shortened and full defaulted keys. A cursor
        // exception is local to the two proven pointer projections in the
        // range predicate, and never permits the iterator itself to run.
        if(vec_demand(k.primary)||vec_demand(s))return false;
        const auto* c=s->kind==EntityKind::Class?static_cast<const ClassEntity*>(s):nullptr;
        const auto* f=c?c->templ:nullptr;
        unsigned i=0;
        while(i<vec_.next&&k.primary!=vec_.classes[i]&&(!f||f->pattern!=vec_.classes[i]))++i;
        const bool move=i==vec_.next&&k.primary==cursors_.types[Cursors::Moving]&&
            c!=cursors_.forms[Cursors::Moving]&&vec_.next>VP::Forward;
        if(i==vec_.next&&!move)return true;
        const auto* owner=move?cursors_.types[Cursors::Moving]:vec_.classes[i];
        const unsigned arity=owner->templ->head->count;
        if(!f||k.primary!=owner||f->pattern!=owner||f->role!=TemplateRole::Specialization||!f->dependent||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           f->definition||f->definition_parameters||f->definition_state!=FactState::NotStarted||f->partial||
           f->partials||f->enclosing||c->scope||c->complete||c->members||c->member_count||c->bases||c->base_count||
           c->layout!=FactState::NotStarted||c->owner!=owner->owner||c->name!=owner->name||
           !checked_type(c->type)||ClassOf(c->type)!=c||c->type->cv||!k.arguments||!f->arguments||
           f->argument_count!=arity||!(k.count==arity||(i==VP::Recursive&&k.count==2)))return false;
        if(k.count==arity&&k.arguments!=f->arguments)return false;
        for(unsigned j=0;j<k.count;++j)if(k.arguments[j]!=f->arguments[j])return false;
        const auto* first=f->arguments[0];
        const auto* type=vec_.classes[VP::Shape]->templ->head->parameters[0]->type;
        for(auto& use:vec_.calls)if(use.family==owner&&use.location==f->specialization_location) {
            if((use.seen&(1u<<k.count))||(use.actual&&use.actual!=c)||f->dependent_repeats!=use.repeats)return false;
            if(move) {
                if(arity!=1||!first||first->kind!=TypeKind::Pointer||first->cv||!first->element||
                   first->element->cv!=use.cv||!same_type(first->element->unqualified,type))return false;
                adapter=true;
            }else if(!same_type(first,type))return false;
            else if(i==VP::Recursive) {
                const auto* head=vec_.classes[VP::Nested]->templ->head;
                if(!same_type(f->arguments[1],head->parameters[1]->type)||!f->arguments[2]||
                   f->arguments[2]->cv||!IsVoid(f->arguments[2]))return false;
            }else if(i==VP::Text) {
                if(use.repeats) {
                    const auto* q=f->arguments[1];
                    if(!q||q->kind!=TypeKind::TemplateParameter||q->cv||!q->entity||
                       q->entity->kind!=EntityKind::TemplateParameter)return false;
                    const auto* p=static_cast<const TemplateParameterEntity*>(q->entity);
                    if(p->non_type||p->pack||p->template_template||!same_type(q,vec_.read)||
                       p->expression_scope!=vec_.classes[VP::Forward]->templ->definition_parameters)return false;
                }else if(!vec_string_ref(f->arguments[1]))return false;
            }else if(arity!=1)return false;
            use.seen|=1u<<k.count;
            use.actual=c;
            return true;
        }
        return false;
    }
    // The registered partial table and the primary list retain different
    // kinds of partials. Index keys belong only to the separately verified
    // pair, text, and scalar wrappers. No user-provided replacement qualifies.
    bool vec_complete() {
        if(vec_.next==VP::Shape)return !vec_.detail;
        if(!vec_.array||!vec_.boolean||!vec_.member)return false;
        for(unsigned i=0;i<vec_.next;++i) {
            const auto* c=vec_.classes[i];
            const auto* f=c->templ;
            const unsigned positions=i==VP::Key?1u:(i==VP::Text||i==VP::Wrap?2u:0u);
            const auto* list=i==VP::Range?vec_.classes[VP::Forward]:
                i==VP::Recursive?vec_.classes[VP::Values]:i==VP::Wrap?vec_.classes[VP::Nested]:nullptr;
            if(f->partial_positions!=positions||f->partials!=list)return false;
            if(f->pattern&&!NativeStrictTemplateAudit::vec_partial(analyzer_,c))return false;
        }
        if(vec_.limit&&(!vec_.allocation||!cursor_idle(vec_.limit)||!cursor_idle(vec_.allocation)))return false;
        for(const auto& use:vec_.calls) {
            unsigned mask=1u<<use.family->templ->head->count;
            if(use.family==vec_.classes[VP::Recursive])mask|=1u<<2;
            if(use.seen!=mask||!use.actual)return false;
        }
        return vec_.next==VP::Key||vec_.next==VP::Done;
    }
