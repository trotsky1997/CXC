// SPDX-License-Identifier: Apache-2.0
// A non-type capacity selects both the outer spelling record and its
// embedded decimal array. The outer class, the member template inside
// each concrete class and its call specialization are distinct entities.
    struct FormatEntry {
        const ClassEntity* instance=nullptr;
        const Binding* alias=nullptr;
        const FunctionEntity* method=nullptr;
        const FunctionEntity* length=nullptr;
        const FunctionEntity* hex=nullptr;
        const FunctionEntity* ctor=nullptr;
        EmitFrame frame;
        bool seen=false;
    };
    struct FormatShapes {
        bool full=false;
        const ClassEntity* primary=nullptr;
        const ClassEntity* dependent=nullptr;
        FormatEntry entries[2];
        std::unordered_set<const ClassEntity*> embedded;
    } formatting_;

    bool formatter_mantissa(const DeclSpecifier& spec,const Type* type) {
        if(!formatting_.primary||formatting_.dependent||!decimal_.primary||
           spec.kind!=DeclSpecKind::Name||type->kind!=TypeKind::Class)return false;
        const auto* n=spec.name;
        const auto* c=ClassOf(type);
        if(!n||n->components.size!=1||n->global||n->typename_keyword||n->dependent_qualifier||
           !invoke_component(n->last(),1)||n->last().identifier!=decimal_.primary->name||
           !decimal_metadata(c)||!c->templ->dependent)return false;
        const auto* p=formatting_.primary->templ->head->parameters[0];
        const auto& a=n->last().arguments[0];
        if(!sequence_value(a,p->name,false)||!value_parameter_identity(c->templ->arguments[0],p)||
           !element_lookup(formatting_.primary->scope,decimal_.primary->owner,decimal_.primary->name,n->location)||
           !decimal_form(c))return false;
        formatting_.dependent=c;
        return true;
    }
    bool formatter_template(const TemplateDecl& t,const Scope* owner) {
        using K=TokenKind;
        if(!decimal_.primary||!decimal_.aliases[1]||writers_.empty()||emit_.digits||formatting_.primary||
           owner!=decimal_.primary->owner||!t.parameters||t.parameters->parameters.size!=1||TemplateConstraint(t)||
           !nttp_name(t.parameters->parameters[0])||!t.declaration||t.declaration->kind!=DeclKind::Class)return false;
        const auto& s=static_cast<const ClassDecl&>(*t.declaration).specifier;
        const auto* w=s.kind==DeclSpecKind::Class?s.class_specifier:nullptr;
        if(!w||w->key!=K::KW_STRUCT||(w->members.size!=6&&w->members.size!=9)||!plain_name(w->name)||w->name->qualified()||
           w->attributes||w->storage||w->final||w->pack||w->has_base_clause||!w->bases.empty())return false;
        const auto* entry=graph_.names.find(owner,w->name->last().identifier);
        const auto* tag=entry?entry->tag:nullptr;
        if(!tag||entry->type!=tag||entry->value||!tag->entity||tag->entity->kind!=EntityKind::Class||
           !IsClassTemplate(tag)||tag->hidden||tag->invisible||tag->introduced_by_using||
           !isolated_at(owner,tag->ordinal)||!binding_identity(tag))return false;
        const auto* c=static_cast<const ClassEntity*>(tag->entity);
        const auto* f=c->templ;
        if(!f||f->definition!=w||f->role!=TemplateRole::Template||f->pattern||f->partial||f->partials||
           f->partial_positions||f->alias_stand_in||f->explicit_specialization||f->explicit_instantiation||
           f->extern_instantiation||c->owner!=owner||c->name!=tag->name||!c->scope||
           c->scope->parent!=f->definition_parameters||!sequence_head(t,f->head,owner,0,true,false,false)||
           f->head->parameters[0]->owner!=f->definition_parameters||
           !same_type(f->head->parameters[0]->value_type,decimal_.size)||!formatter_shape(c,w->members.size==9))return false;
        formatting_.primary=c;
        EmitFrame frame;
        for(unsigned i=0;i<3;++i)frame.fields[i]=decimal_.fields[i];
        emit_.digits=decimal_.primary;
        formatting_.full=w->members.size==9;
        if(!emit_fields(frame,c,*w,true)||!emit_pattern(frame,c,owner,w->members[formatting_.full?6:5]))return false;
        return !formatting_.full||representation_body(c,*w);
    }
    bool formatter_shape(const ClassEntity* c,bool full=false) {
        if(!c||!c->complete||!c->scope||c->scope->kind!=ScopeKind::Class||c->scope->entity!=c||
           c->scope->directives||c->storage||c->key!=TokenKind::KW_STRUCT||c->anonymous||c->is_final||
           c->packed||c->pack||c->may_alias||c->alignment_request||c->dynamic||c->polymorphic||
           c->user_declared_constructor!=full||c->declared_copy_kinds||c->inherits_constructors||c->contains_volatile_or_union||
           c->has_conversion_functions||c->base_count||c->bases||c->dependent_bases||c->member_count!=7||
           !c->members_initialized||!checked_type(c->type)||c->type->kind!=TypeKind::Class||ClassOf(c->type)!=c||
           c->type->cv||c->type->target!=target_model::Target::Linux||c->type->transparent_union())return false;
        for(const auto* f:{c->copy_constructor,c->move_constructor,c->copy_assignment,c->move_assignment,c->destructor})
            if(f&&(f->owner!=c->scope||!f->implicit||f->used||f->odr_use_observations||f->definition_demanded||
                   f->deleted||f->demand_node||f->demands))return false;
        return true;
    }
    bool formatter_alias(const AliasDecl& d,const Scope* owner) {
        if(!formatting_.primary||owner!=formatting_.primary->owner||formatting_.entries[1].alias||
           d.attributes||!d.name)return false;
        const auto* b=d.declared;
        const auto* n=invocation_name(d.type);
        if(!n||n->global||n->typename_keyword||n->dependent_qualifier||n->components.size!=1||
           !invoke_component(n->last(),1)||n->last().identifier!=formatting_.primary->name||
           !b||b->kind!=BindingKind::TypeAlias||b->dependent||b->declared_in!=owner||b->name!=d.name||
           b->aligned_alias||!b->entity||!binding_identity(b)||b->hidden||b->invisible||b->introduced_by_using||
           b->entity->kind!=EntityKind::Typedef||b->entity->owner!=owner||!isolated_at(owner,b->ordinal)||
           !checked_type(b->type)||b->type->kind!=TypeKind::Class||b->type->cv)return false;
        const auto* c=ClassOf(b->type);
        const auto* f=c?c->templ:nullptr;
        const auto& arg=n->last().arguments[0];
        const auto* name=graph_.names.find(owner,b->name);
        const unsigned slot=formatting_.entries[0].alias?1:0;
        const auto* digits=ClassOf(decimal_.aliases[slot]->type);
        if(!name||name->type!=b||name->value||arg.type||arg.pack||!expected_literal(arg.expression,slot?"11520":"792")||
           !f||f->specialization_location!=n->last().location||f->pattern!=formatting_.primary||f->dependent||
           f->primary_arguments||f->role!=TemplateRole::Specialization||f->partial||f->partials||f->definition||
           f->explicit_specialization||f->explicit_instantiation||f->extern_instantiation||f->alias_stand_in||
           f->argument_count!=1||!f->arguments||f->dependent_repeats||f->arguments[0]!=digits->templ->arguments[0]||
           c->owner!=owner||c->name!=formatting_.primary->name||!same_type(c->type,b->type))return false;
        auto& entry=formatting_.entries[slot];
        entry.instance=c;
        entry.alias=b;
        ++out_.lookup_identity_checks;
        return true;
    }
    bool formatter_layout(FormatEntry& entry,unsigned slot,bool rendered=false) {
        if(formatting_.full!=rendered)return false;
        if(entry.method)return true;
        const auto* c=entry.instance;
        const auto* p=emit_.pattern;
        if(!p||!formatter_shape(c,rendered)||c->templ->definition_state!=FactState::Done||
           c->layout!=(rendered?FactState::Done:FactState::NotStarted))return false;
        const unsigned capacity=slot?11520:792;
        if(rendered&&(c->size!=capacity+32||c->alignment!=8))return false;
        const auto* digits=ClassOf(decimal_.aliases[slot]->type);
        const auto* d=decimal_layout(digits);
        if(!d||!decimal_form(digits)||!formatting_.embedded.insert(digits).second)return false;
        auto& frame=entry.frame;
        frame=emit_.declarations;
        for(unsigned i=0;i<3;++i)frame.fields[i]=d->fields[i];
        const auto* b=c->scope->bindings;
        const auto* m=c->members;
        for(unsigned i=3;i<10;++i) {
            if(!m||!b||!b->entity||b->entity->kind!=EntityKind::Variable||b->kind!=BindingKind::Variable||
               !frame.fields[i]||b->name!=frame.fields[i]->name||b->declared_in!=c->scope||
               b->hidden||b->invisible||b->introduced_by_using||b->access!=Access::Public||!binding_identity(b)||
               m->variable!=b->entity||m->packed||m->bit_field||m->overlapping||m->ordinal!=i-3||
               m->access!=Access::Public)return false;
            const unsigned offset=i==3?0:i==4?capacity+8:i==5?capacity+16:capacity+24+i-6;
            if(rendered&&m->offset!=offset*8)return false;
            const auto* v=static_cast<const VariableEntity*>(b->entity);
            if(v->name!=b->name||v->owner!=c->scope||v->data_member!=m||!v->member||v->bit_field||
               v->is_mutable||v->is_static||v->is_thread_local||v->is_extern||v->constructor||v->alignment_request||
               !same_type(b->type,v->type)||!same_type(v->type,i==3?digits->type:frame.fields[i]->type))return false;
            frame.fields[i]=v;
            b=b->next;
            m=m->next;
        }
        if(m||(rendered?!render_members(entry,b):b!=nullptr))return false;
        const auto* item=graph_.names.find(c->scope,p->name);
        b=item?item->value:nullptr;
        if(!b||b->declared_in!=c->scope||b->access!=Access::Public||b->name!=p->name||
           b->hidden||b->invisible||b->introduced_by_using||!binding_identity(b))return false;
        const auto* fn=function(b);
        const auto& member=static_cast<const TemplateDecl&>(*formatting_.primary->templ->definition->members[rendered?6:5]);
        if(!fn||fn->owner!=c->scope||fn->name!=p->name||PatternOf(fn)!=p||!fn->templated||
           fn->instantiated||fn->primary||fn->explicit_specialization||fn->explicit_instantiation||
           fn->extern_instantiation||fn->definition_location!=p->definition_location||
           !fn->defined||!fn->member||!fn->has_implicit_object()||fn->is_static||fn->implicit||fn->is_virtual||
           !fn->is_inline||!fn->inline_member||fn->always_inline||fn->used||fn->overloadable||fn->noreturn||
           !fn->is_constexpr||fn->is_consteval||fn->deleted||fn->defaulted||fn->nothrow||fn->contracts||
           fn->definition_demanded||fn->demands||fn->last_demand||fn->demand_node||fn->odr_use_observations||
           !fn->body||fn->body->body!=p->body->body||fn->parameters!=p->parameters||!fn->template_parameters||
           !probe_head(member,HeadOf(fn),fn->template_parameters,c->scope)||
           fn->instantiation!=FactState::NotStarted||fn->constraint_predicate||ArgumentsOf(fn)||
           !explicit_abi_supported(fn))return false;
        if(!item||item->value!=b||!item->functions||item->functions->next||item->functions->binding!=b)return false;
        // Substituting the owner rebinds the method's type parameter.
        const auto* t=fn->type;
        const auto* param=HeadOf(fn)->parameters[0];
        if(!checked_type(t)||t->kind!=TypeKind::Function||t->cv||t->variadic||t->param_count!=1||
           t->function_cv!=kConst||!t->params||!checked_type(t->params[0])||
           t->params[0]->kind!=TypeKind::LValueReference||!same_type(t->params[0]->element,param->type)||
           !same_type(t->element,p->type->element)||param->name!=HeadOf(p)->parameters[0]->name||
           param==HeadOf(p)->parameters[0]||param->canonical==HeadOf(p)->parameters[0]->canonical||
           param->depth+1!=HeadOf(p)->parameters[0]->depth)return false;
        entry.method=fn;
        return true;
    }
#include "sema/native_strict_decimal_representation.inc"
    bool formatter_key(const SpecializationKey& key,const Entity* e) {
        if(!string_fp_key(key,e)||!render_specialization(key,e))return false;
        if(!formatting_.primary||key.primary!=formatting_.primary)return true;
        for(auto& entry:formatting_.entries) {
            if(!entry.instance||e!=entry.instance)continue;
            if(entry.seen||key.count!=1||entry.instance->templ->arguments!=key.arguments)return false;
            entry.seen=true;
            return true;
        }
        return false;
    }
    bool formatter_complete() const {
        if(!fp_numeric_complete()||!render_complete())return false;
        if(!formatting_.primary)return true;
        if(!formatting_.dependent||!emit_.pattern||!emit_.block||formatting_.primary!=emit_.record)return false;
        for(const auto& entry:formatting_.entries) {
            const auto* c=entry.instance;
            if(!entry.seen||!c||!entry.alias)return false;
            if(c->complete) {
                if(!entry.method)return false;
            }else if(c->scope||c->layout!=FactState::NotStarted||c->templ->definition_state!=FactState::NotStarted)
                return false;
        }
        return true;
    }
