// SPDX-License-Identifier: Apache-2.0
    static bool cursor_keyword(const DeclSpecifier& s,TokenKind k) {
        return s.kind==DeclSpecKind::Keyword&&s.keyword==k&&(k!=TokenKind::KW_EXPLICIT||!s.operand);
    }
    static bool cursor_access(const Decl* d,TokenKind k) {
        return d&&d->kind==DeclKind::Access&&static_cast<const AccessDecl*>(d)->access==k;
    }
    static bool cursor_named(const DeclSpecifier& s,const Identifier* id) {
        return id&&s.kind==DeclSpecKind::Name&&expected_param_name(s.name,id);
    }
    bool cursor_nested(const Name* n,const Identifier* p,const Identifier* member,const Type* type,const Type* arg) {
        if(!plain_name(n)||n->global||!n->typename_keyword||n->components.size!=2||
           n->components[0].identifier!=p||n->last().identifier!=member||!type||type->cv||
           type->kind!=TypeKind::TemplateParameter||!type->entity||type->entity->kind!=EntityKind::TemplateParameter)
            return false;
        const auto* m=static_cast<const TemplateParameterEntity*>(type->entity);
        return m->name==member&&!m->non_type&&!m->pack&&!m->template_template&&!m->expression&&
            m->canonical&&m->canonical->name==member&&same_type(m->qualifier,arg)&&same_type(m->canonical->qualifier,arg);
    }
    static const Name* cursor_alias_name(const AliasDecl& d) {
        return d.type&&d.type->specifiers.size==1&&d.type->specifiers[0].kind==DeclSpecKind::Name&&
            selector_empty_declarator(d.type->declarator)?d.type->specifiers[0].name:nullptr;
    }
    const AliasDecl* cursor_alias(CursorFrame& a,const Decl* d,unsigned role,Access access=Access::Public) {
        if(!d||d->kind!=DeclKind::Alias||!step(d->location))return nullptr;
        const auto* w=static_cast<const AliasDecl*>(d);
        const auto* b=w->declared;
        const auto* entry=w->name?graph_.names.find(a.cls->scope,w->name):nullptr;
        if(!w->type||w->attributes||!b||b->name!=w->name||b->declared_in!=a.cls->scope||
           b->access!=access||b->kind!=BindingKind::TypeAlias||b->hidden||b->invisible||b->aligned_alias||
           b->introduced_by_using||!b->entity||b->entity->owner!=a.cls->scope||b->entity->kind!=EntityKind::Typedef||
           !entry||entry->type!=b||entry->functions||entry->value||entry->tag||
           !checked_type(b->type)||!same_type(b->type,b->entity->type))return nullptr;
        a.types[role]=b;
        return w;
    }
    // Imported tags and projections must resolve in the adapter's actual
    // namespace, with no nearer class or parameter hiding the using.
    const ClassEntity* cursor_import(const CursorFrame& a,const Identifier* id) {
        if(!id||!element_lookup(a.from,cursors_.api,id,a.point,a.point))return nullptr;
        const auto* e=graph_.names.find(cursors_.api,id);
        const auto* b=e?e->type:nullptr;
        if(!b||e->value||e->functions||b!=e->tag||!b->ordinal||b->ordinal>=a.point||b->hidden||
           b->invisible||!b->introduced_by_using||b->declared_in!=cursors_.api||
           !b->entity||b->entity->kind!=EntityKind::Class||b->entity->name!=id)return nullptr;
        const auto* c=static_cast<const ClassEntity*>(b->entity);
        return same_type(c->type,b->type)&&c->owner==cursors_.rt?c:nullptr;
    }
    bool cursor_category(const CursorFrame& a,const Name* n,unsigned depth) {
        if(!plain_name(n)||n->qualified()||n->typename_keyword)return false;
        const auto* c=cursor_import(a,n->last().identifier);
        if(!c||!type_tags_.contains(c))return false;
        const auto* tag=cursors_.traits.tag;
        for(unsigned i=0;i<depth&&i<3;++i)tag=type_tags_.at(tag);
        if(depth!=4)return tag==c;
        // Distinguish the isolated output tag from the root input tag.
        const auto* input=cursors_.traits.tag;
        for(unsigned i=0;i<3;++i)input=type_tags_.at(input);
        return !type_tags_.at(c)&&c!=input;
    }
    bool cursor_width(const CursorFrame& a,const Name* n) {
        if(!n||n->global||!n->typename_keyword||n->components.size!=2||!invoke_component(n->last(),0)||
           n->last().identifier!=cursors_.traits.names[0])return false;
        const auto& id=n->components[0];
        if(!invoke_component(id,1)||cursor_import(a,id.identifier)!=cursors_.primary)return false;
        const auto& arg=id.arguments[0];
        const auto* t=arg.type;
        return !arg.pack&&!arg.expression&&t&&t->specifiers.size==1&&cursor_keyword(t->specifiers[0],TokenKind::KW_CHAR)&&
            cast_reference_declarator(t->declarator,TokenKind::OP_STAR,true,false);
    }
    bool cursor_traits(CursorFrame& a,const Decl* first) {
        const auto* w=cursor_alias(a,first,7,Access::Private);
        const auto* n=w?cursor_alias_name(*w):nullptr;
        if(!n||n->global||n->typename_keyword||n->components.size!=1||!invoke_component(n->last(),1)||
           !selector_written_type_arg(n->last().arguments[0],a.first())||
           cursor_import(a,n->last().identifier)!=cursors_.primary)return false;
        const auto* c=ClassOf(w->declared->type);
        const auto* f=c?c->templ:nullptr;
        return f&&f->dependent&&f->pattern==cursors_.primary&&f->argument_count==1&&f->arguments&&
            !w->declared->type->cv&&same_type(f->arguments[0],a.unit())&&
            analyzer_.existing_unary_class_specialization(cursors_.primary,a.unit())==c;
    }
    bool cursor_traits_aliases(CursorFrame& a,const ClassSpecifier& w,unsigned start) {
        const bool moving=a.kind==Cursors::Moving;
        for(unsigned i=0;i<7;++i) {
            const auto* d=cursor_alias(a,w.members[start+i],i);
            if(!d)return false;
            const auto* n=cursor_alias_name(*d);
            const auto* t=d->declared->type;
            if(!i||(moving&&i==5)) {
                if(!expected_param_name(n,a.first())||!same_type(t,a.unit()))return false;
            }else if(i==2) {
                if(!expected_param_name(n,a.alias(1))||!same_type(t,a.types[1]->type))return false;
            }else if(moving&&i==1) {
                if(!cursor_category(a,n,0)||!same_type(t,cursors_.traits.tag->type))return false;
            }else if(moving&&i==6) {
                const auto* x=d->type;
                const auto* y=x->specifiers.size==1&&x->specifiers[0].kind==DeclSpecKind::Name?x->specifiers[0].name:nullptr;
                if(!element_namespace(a.from,y,cursors_.rt,2,1,a.point)||!invoke_component(y->last(),1)||
                   !selector_written_type_arg(y->last().arguments[0],a.alias(8))||
                   !cast_reference_declarator(x->declarator,TokenKind::OP_LAND,true,false)||
                   t->kind!=TypeKind::RValueReference||t->cv)return false;
                const auto* slot=graph_.names.find(cursors_.rt,y->last().identifier);
                const auto* b=slot?slot->type:nullptr;
                if(!b||!b->entity||b->entity->kind!=EntityKind::AliasTemplate||b->introduced_by_using||b->ordinal>=a.point)return false;
                const auto found=transform_forward_aliases_.find(b);
                if(found==transform_forward_aliases_.end()||!transform_mask(found->second,transform_lref|transform_rref)||
                   !same_type(transform_argument(t->element,found->second,transform_member(found->second)),a.types[8]->type))
                    return false;
            }else {
                const auto* id=cursors_.traits.names[i==1?4:i==3?1:i==4?0:i-3];
                if(!cursor_nested(n,a.alias(7),id,t,a.types[7]->type))return false;
            }
        }
        return true;
    }
    bool cursor_guard(const CursorFrame& a,const Expr* e,const Identifier* first,int rhs) {
        const auto* n=e&&!e->facts&&!e->adl_only?expected_id(e):nullptr;
        if(!n||n->components.size!=4||!invoke_component(n->last(),0))return false;
        if(!n->dependent_qualifier) {
            // The parser can leave a trailing constraint as an ordinary
            // qualified-id. Its template-id still needs the exact argument
            // below. Verify the prefix independently of the final member.
            auto qualifier=*n;
            --qualifier.components.size;
            if(rhs!=-2||!element_namespace(a.from,&qualifier,cursors_.rt,2,1,a.point))return false;
        }else if(!element_namespace(a.from,n,cursors_.rt,2,2,a.point))return false;
        const auto& comp=n->components[2];
        if(!invoke_component(comp,rhs<0?1:2)||(first&&!selector_written_type_arg(comp.arguments[0],first)))return false;
        const auto* entry=graph_.names.find(cursors_.rt,comp.identifier);
        const auto* tag=entry?entry->tag:nullptr;
        if(!IsClassTemplate(tag)||tag!=entry->type||tag->introduced_by_using||tag->ordinal>=a.point)return false;
        const auto* p=static_cast<const ClassEntity*>(tag->entity);
        if(rhs==-2) {
            const auto i=pointer_delegates_.find(p);
            if(i==pointer_delegates_.end())return false;
            p=i->second.impl;
        }
        if(!first) {
            const auto& first_arg=comp.arguments[0];
            const auto* x=first_arg.type;
            const auto* y=x&&x->specifiers.size==1&&x->specifiers[0].kind==DeclSpecKind::Name?x->specifiers[0].name:nullptr;
            if(rhs!=6||first_arg.pack||first_arg.expression||!y||!selector_empty_declarator(x->declarator)||
               !y->typename_keyword||y->global||y->components.size!=2||!invoke_component(y->last(),0)||
               !invoke_component(y->components[0],0)||y->components[0].identifier!=a.alias(7)||
               y->last().identifier!=cursors_.traits.names[4])return false;
            rhs=0;
        }
        if(rhs<0) {
            const auto i=unary_predicates_.find(p);
            return i!=unary_predicates_.end()&&i->second.partial&&
                i->second.kind==(rhs==-1?UnaryPredicateKind::Lvalue:UnaryPredicateKind::Pointer)&&
                n->last().identifier==predicate_value_name(p);
        }
        const auto i=same_type_patterns_.find(p);
        if(i==same_type_patterns_.end()||!i->second.partial||n->last().identifier!=predicate_value_name(p))return false;
        const auto& arg=comp.arguments[1];
        if(arg.pack||arg.expression||!arg.type||!selector_empty_declarator(arg.type->declarator)||
           arg.type->specifiers.size!=1||arg.type->specifiers[0].kind!=DeclSpecKind::Name)return false;
        const auto* type=arg.type->specifiers[0].name;
        if(rhs<4)return cursor_category(a,type,rhs);
        if(rhs==4)return cursor_width(a,type);
        return type&&type->typename_keyword&&!type->global&&type->components.size==2&&
            invoke_component(type->last(),0)&&invoke_component(type->components[0],0)&&
            type->components[0].identifier==a.alias(7)&&type->last().identifier==cursors_.traits.names[rhs==5?3:4];
    }
