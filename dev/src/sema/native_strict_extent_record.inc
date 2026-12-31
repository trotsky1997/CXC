// SPDX-License-Identifier: Apache-2.0
// Check an aggregate's dependent storage and all of its written members.
// This proof gives no permission to instantiate the record or any method.
    struct ExtentRecord {
        enum Form { Value, Size, Difference, Reference, ConstReference, Pointer, ConstPointer, Empty, Void };
        const ClassEntity* cls;
        const TemplateParameterEntity *element,*extent;
        const Identifier* field;
        std::unordered_map<const Identifier*,Form> aliases;
        enum Operation { None, Data, Last, View, Query, Index, Checked, Boundary, Fill };
        std::unordered_map<const FunctionEntity*,Operation> methods;
    };
    bool extent_alias(ExtentRecord& r,const AliasDecl& d) {
        using R=ExtentRecord;
        const auto* b=d.declared;
        if(!d.type||d.attributes||!iterator_alias_binding(r.cls,b,d.name))return false;
        const auto* type=b->type;
        const auto& specs=d.type->specifiers;
        const auto* decl=d.type->declarator;
        if(specs.empty()||specs.size>2||specs[specs.size-1].kind!=DeclSpecKind::Name)return false;
        const bool cv=specs.size==2;
        if(cv&&(specs[0].kind!=DeclSpecKind::Keyword||specs[0].keyword!=TokenKind::KW_CONST))return false;
        const auto* name=specs[specs.size-1].name;
        if(!plain_name(name)||name->qualified())return false;
        auto form=R::Value;
        if(expected_param_name(name,r.element->name)) {
            if(!cv&&selector_empty_declarator(decl)) {
                if(!same_type(r.element->type,type))return false;
            }else {
                const bool ptr=type->kind==TypeKind::Pointer;
                if((!ptr&&type->kind!=TypeKind::LValueReference)||type->cv||!type->element||
                   !cast_reference_declarator(decl,ptr?TokenKind::OP_STAR:TokenKind::OP_AMP,true,false)||
                   type->element->cv!=(cv?kConst:0)||!same_type(type->element->unqualified,r.element->type))return false;
                form=ptr?(cv?R::ConstPointer:R::Pointer):(cv?R::ConstReference:R::Reference);
            }
        }else {
            const auto* c=r.cls;
            if(cv||!selector_empty_declarator(decl)||type->cv||(!wide_unsigned(type)&&!wide_signed(type))||
               !element_lookup(c->scope,c->owner,name->last().identifier,d.location,c->templ->definition_ordinal))return false;
            const auto* e=graph_.names.find(c->owner,name->last().identifier);
            const auto* target=e?e->type:nullptr;
            if(!target||e->value||target->kind!=BindingKind::TypeAlias||target->declared_in!=c->owner||
               !target->ordinal||target->ordinal>c->templ->definition_ordinal||!same_type(target->type,type))return false;
            form=wide_signed(type)?R::Difference:R::Size;
        }
        return r.aliases.emplace(d.name,form).second;
    }
    bool extent_field(ExtentRecord& r,const SimpleDecl& field) {
        const auto* c=r.cls;
        const auto* m=c->members;
        if(!m||m->next||m!=c->last_member||m->ordinal||m->access!=Access::Public||m->bit_field||
           m->packed||m->overlapping||!m->variable||m->variable->kind!=EntityKind::Variable||
           field.attributes||field.decomposition||field.declarators.size!=1||field.specifiers.size!=1||
           field.specifiers[0].kind!=DeclSpecKind::Name)return false;
        const auto& x=field.declarators[0];
        const auto* b=x.declared;
        const auto* v=static_cast<const VariableEntity*>(m->variable);
        const auto* e=v->name?graph_.names.find(c->scope,v->name):nullptr;
        if(x.initializer||!probe_name(x.declarator,b,c->scope,false)||!e||e->value!=b||
           b->kind!=BindingKind::Variable||b->entity!=v||b->name!=v->name||b->access!=Access::Public||
           !binding_identity(b)||v->owner!=c->scope||!v->member||v->is_static||v->is_mutable||
           v->member_initializer||v->alignment_request||v->data_member!=m)return false;
        const auto* n=field.specifiers[0].name;
        auto* storage=fixed_storage_path(n,c->scope,c->owner,c->templ->definition_ordinal);
        if(!storage||!n->typename_keyword||!same_type(r.extent->value_type,storage->extent))return false;
        const auto& id=n->components[n->components.size-2];
        const auto* form=sequence_qualified(v->type,storage->member);
        const auto* spec=form&&form->kind==TypeKind::Class?ClassOf(form):nullptr;
        const auto* f=spec?spec->templ:nullptr;
        if(!f||!selector_written_type_arg(id.arguments[0],r.element->name)||
           !sequence_value(id.arguments[1],r.extent->name)||!f->arguments||f->argument_count!=2||
           !same_type(f->arguments[0],r.element->type)||!value_parameter_identity(f->arguments[1],r.extent))return false;
        // Since C++17 a named field is first probed for deduction and
        // then resolved as a type, both at the same source template-id.
        storage->uses.push_back({id.location,v->type,spec,0,FundamentalType::Int,unsigned(edition_>=17)});
        r.field=v->name;
        return true;
    }
#include "sema/native_strict_extent_methods.inc"
#include "sema/native_strict_extent_comparison.inc"
#include "sema/native_strict_extent_projection.inc"
#include "sema/native_strict_extent_access.inc"
    bool fixed_extent_record(const TemplateDecl& td,const Scope* owner,const ClassSpecifier& w) {
        if(w.members.empty()||w.members.size>40||!td.parameters||td.parameters->parameters.size!=2)return false;
        const auto* c=inert_record_primary(td,owner,&w,2,false,TokenKind::KW_STRUCT,true);
        if(!c||c->empty||c->member_count!=1||c->user_declared_constructor||c->not_aggregate)return false;
        const auto* p=c->templ->head->parameters;
        ExtentRecord r{c,p[0],p[1],nullptr,{},{}};
        unsigned i=0;
        while(i<w.members.size&&w.members[i]&&w.members[i]->kind==DeclKind::Alias) {
            if(!step(w.members[i]->location)||!extent_alias(r,static_cast<const AliasDecl&>(*w.members[i])))return false;
            ++i;
        }
        if(i==w.members.size||!w.members[i]||w.members[i]->kind!=DeclKind::Simple||
           !extent_field(r,static_cast<const SimpleDecl&>(*w.members[i])))return false;
        if(!extent_methods(r,w,i+1))return false;
        ++out_.lookup_identity_checks;
        bool writable=false;
        for(const auto& [f,role]:r.methods)
            if(role==ExtentRecord::Index&&!f->type->function_cv)writable=true;
        for(const auto& [f,role]:r.methods)
            if(role==ExtentRecord::Index&&f->type->function_cv==kConst&&
               !extent_readers_.emplace(c,ExtentReader{r.extent->value_type,0,writable}).second)return false;
        return inert_class_templates_.insert(c).second;
    }
