// SPDX-License-Identifier: Apache-2.0
// Cursor adapters are declaration-only. Source roles name parameters,
// fields and nested projections by their bindings; they are not runtime
// evidence about borrowed ranges, proxy references or sentinels.
    struct Cursors {
        enum Family { Moving,Counted,Reverse,Back,Front,Insert,Input,Proxy };
        const Scope *api=nullptr,*rt=nullptr;
        const ClassEntity *types[8]{},*forms[8]{};
        const ClassEntity *primary=nullptr,*sentinel=nullptr,*policy=nullptr;
        const ClassEntity *streams[2]{};
        const VariableEntity* end=nullptr;
        const Identifier *endpoints[3]{},*actions[3]{};
        IteratorTraits traits;
        unsigned access=0,stream_keys=0,formed=0;
        std::unordered_set<const FunctionEntity*> functions;
    } cursors_;
    struct CursorFrame {
        Cursors::Family kind;
        const ClassEntity* cls;
        const TemplateHead* head;
        const Scope* from;
        const Identifier *arg=nullptr,*second=nullptr,*local=nullptr;
        const Identifier *field=nullptr,*counter=nullptr,*policy=nullptr;
        const Identifier *read=nullptr,*equality=nullptr,*prev=nullptr;
        const Identifier *flag[3]{},*protocol[10]{};
        const Binding *types[10]{};
        unsigned point=0;
        const Identifier* first() const {return head->parameters[0]->name;}
        const Type* unit() const {return head->parameters[0]->type;}
        const Identifier* alias(unsigned i) const {return types[i]?types[i]->name:nullptr;}
    };
    bool cursor_demand(const FunctionEntity* f) const {
        const auto& list=cursors_.functions;
        return f&&!list.empty()&&(list.contains(f)||list.contains(f->primary)||list.contains(PatternOf(f)));
    }
    bool cursor_idle(const FunctionEntity* f) {
        return f&&f->name&&!f->internal_linkage&&!f->overloadable&&!f->always_inline&&!f->gnu_inline&&
            !f->unavailable&&f->allocation==AllocationRole::None&&explicit_abi_supported(f)&&!f->primary&&!PatternOf(f)&&!ArgumentsOf(f)&&!f->instantiated&&
            !f->explicit_specialization&&!f->explicit_instantiation&&!f->extern_instantiation&&
            !f->deleted&&!f->is_consteval&&!f->default_arguments&&!f->explicit_object&&
            !f->used&&!f->definition_demanded&&!f->demand_node&&!f->demands&&!f->last_demand&&
            !f->odr_use_observations&&!f->demand_mark&&!f->contracts&&!graph_.throw_specification(f)&&
            !graph_.symbol_attributes(f)&&!graph_.asm_label(f)&&f->builtin==BuiltinFunction::None&&
            !f->c_linkage&&checked_type(f->type)&&f->type->kind==TypeKind::Function&&
            !f->type->variadic&&!f->type->cv&&!definitions_.contains(f)&&!template_patterns_.contains(f);
    }
    bool cursor_sentinel(const Binding* b,const Name* n,const VariableEntity* v,const ClassEntity* c,
                         const BracedInitList& list) {
        if(!c||cursors_.end||!cursors_.types[Cursors::Moving]||type_tags_.at(c)||c->owner!=cursors_.api||
           !expected_param_name(n,c->name)||!idle_empty_record(c)||c->base_count||c->templ||
           !same_type(v->type->unqualified,c->type)||v->templ||v->constant!=ConstantState::Object||
           !list.facts||v->constructor||!binding_identity(b))return false;
        const auto* value=analyzer_.evaluated_value(v);
        if(!value||value->kind!=ValueKind::Class||value->count||value->extra||!same_type(value->type,c->type))return false;
        cursors_.sentinel=c;
        cursors_.end=v;
        dispatch_variables_.insert(v);
        return true;
    }
    bool cursor_finish() {
        const auto& cs=cursors_;
        if(!cs.api)return true;
        // A truncated family cannot supply a sentinel, endpoint or
        // dependent specialization to any other proof.
        if(!cs.end||cs.access!=7||!cs.policy)return false;
        for(unsigned i=0;i<8;++i) {
            if(!cs.types[i]||bool(cs.forms[i])!=(i!=Cursors::Reverse&&i<Cursors::Input))return false;
        }
        for(const auto* v:analyzer_.demanded_variables())
            if(!v||!step(UINT32_MAX)||v==cs.end)return false;
        // An empty aggregate has no constructor root. Publish the value
        // after checking the roots of explicitly constructed dispatch tags.
        out_.inline_tags.push_back(cs.end);
        ++out_.constant_value_checks;
        for(const auto* f:cs.functions)if(!step(UINT32_MAX)||!cursor_idle(f))return false;
        for(const auto* c:analyzer_.explicit_class_instantiations()) {
            if(!c||!step(UINT32_MAX))return false;
            for(const auto* t:cs.types)if(t&&(c==t||(c->templ&&c->templ->pattern==t)))return false;
        }
        return true;
    }
    bool cursor_stream_key(const SpecializationKey& key,const ClassEntity* c) {
        auto& cs=cursors_;
        const unsigned index=c==cs.streams[0]?0:1;
        const auto* f=c->templ;
        if(c!=cs.streams[index]||(cs.stream_keys&(1u<<index))||f->pattern!=key.primary||
           f->arguments!=key.arguments||key.count!=2||f->argument_count!=2||f->dependent_repeats!=1-index)return false;
        cs.stream_keys|=1u<<index;
        return true;
    }
    bool cursor_instance(const SpecializationKey& k,const Entity* e) {
        auto& cs=cursors_;
        if(!cs.api)return true;
        if(k.primary->kind==EntityKind::Function&&cursor_demand(static_cast<const FunctionEntity*>(k.primary)))return false;
        if(e->kind==EntityKind::Function&&cursor_demand(static_cast<const FunctionEntity*>(e)))return false;
        if(e->kind!=EntityKind::Class)return true;
        const auto* c=static_cast<const ClassEntity*>(e);
        const auto* f=c->templ;
        for(unsigned i=0;i<8;++i)if(cs.types[i]&&(k.primary==cs.types[i]||(f&&f->pattern==cs.types[i]))) {
            if(!f||cs.forms[i]!=c||k.primary!=f->pattern||f->arguments!=k.arguments||k.count!=1||
               f->dependent_repeats!=unsigned(i!=Cursors::Counted)||(cs.formed&(1u<<i)))return false;
            cs.formed|=1u<<i;
        }
        return true;
    }
    bool cursor_complete() {
        for(unsigned i=0;i<8;++i)if(bool(cursors_.forms[i])!=bool(cursors_.formed&(1u<<i)))return false;
        return cursors_.stream_keys==(cursors_.policy?3u:0u);
    }
#include "sema/native_strict_cursor_types.inc"
#include "sema/native_strict_cursor_expr.inc"
#include "sema/native_strict_cursor_signature.inc"
#include "sema/native_strict_cursor_methods.inc"
#include "sema/native_strict_cursor_counted.inc"
#include "sema/native_strict_cursor_input.inc"
#include "sema/native_strict_cursor_endpoints.inc"
#include "sema/native_strict_cursor_factories.inc"
#include "sema/native_strict_cursor_class.inc"
