// SPDX-License-Identifier: Apache-2.0
// A node range's void projection, its category alternatives and the
// selected pointed-to move forms. No concrete cursor is ever formed here.
    bool vec_read(const VectorPattern& w,const TemplateArgument& a,const Type* observed=nullptr) {
        const auto* t=a.type;
        if(a.pack||a.expression||!t||t->specifiers.size!=1||t->specifiers[0].kind!=DeclSpecKind::Decltype||
           !selector_empty_declarator(t->declarator))return false;
        const auto* e=t->specifiers[0].operand;
        const auto* call=alloc_call(slot_unary(e,TokenKind::OP_STAR),0);
        const auto* n=call?expected_id(call->callee):nullptr;
        if(!n||n->global||n->typename_keyword||n->components.size!=1||!invoke_component(n->last(),1)||
           !element_lookup(w.from(),w.ns()->parent,n->last().identifier,n->location,w.point())||
           n->last().arguments[0].pack||n->last().arguments[0].expression||
           !up_unary(n->last().arguments[0].type,w.id(1),TokenKind::OP_AMP))return false;
        const auto* entry=graph_.names.find(w.ns()->parent,n->last().identifier);
        const auto* list=entry?entry->functions:nullptr;
        if(!list||list->next||function(list->binding)!=vec_.unevaluated)return false;
        if(!observed)return true;
        if(!checked_type(observed)||observed->kind!=TypeKind::TemplateParameter||observed->cv||
           !observed->entity||observed->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* p=static_cast<const TemplateParameterEntity*>(observed->entity);
        if(p->non_type||p->pack||p->template_template||p->expression!=e||p->expression_scope!=w.from()||vec_.read)return false;
        vec_.read=observed;
        return true;
    }
    bool vec_pack(const VectorPattern& w) {
        const bool forward=vec_.next==VP::Forward;
        const unsigned count=vec_.next==VP::Nested?1:2;
        const auto& x=w.name().arguments;
        const auto* types=w.c->templ->arguments;
        for(unsigned i=0;i<2;++i)
            if(!selector_written_type_arg(x[i],w.id(i))||!same_type(types[i],w.arg(i)->type))return false;
        const auto* n=invocation_name(x[2].type);
        if(!n||x[2].expression||x[2].pack||n->global||n->typename_keyword||n->components.size!=1||
           !invoke_component(n->last(),count)||!vec_visible(w,w.ns()->parent,n->last()))return false;
        const auto* b=graph_.names.find(w.ns()->parent,n->last().identifier)->type;
        const auto* alias=b->entity&&b->entity->kind==EntityKind::AliasTemplate?
            static_cast<const AliasTemplateEntity*>(b->entity):nullptr;
        const auto* c=invocation_instance(types[2],1);
        if(!c||!alias||!checked_void_packs_.contains(alias)||alias->stand_in!=c->templ->pattern||
           c->templ->dependent_repeats||c->templ->specialization_location!=n->location||
           NativeStrictTemplateAudit::existing_family(analyzer_,alias->stand_in,c->templ->arguments,1)!=c)return false;
        const auto* pack=c->templ->arguments[0];
        if(!pack||pack->kind!=TypeKind::Pack||pack->param_count!=count||!pack->params)return false;
        for(unsigned i=0;i<count;++i) {
            const auto& arg=n->last().arguments[i];
            if(forward&&i==1)return pack->params[i]&&vec_read(w,arg,pack->params[i]);
            const unsigned index=forward||count==1?1:i;
            const auto* name=invocation_name(arg.type);
            if(arg.pack||arg.expression||!cursor_nested(name,w.id(index),cursors_.traits.names[forward?4:1],
                pack->params[i],w.arg(index)->type))return false;
        }
        return true;
    }
    bool vec_category(const VectorPattern& w,const Expr* e,unsigned depth) {
        const auto* part=vec_same(w,e);
        if(!part||up_nested(part->arguments[0],w.id(1))!=cursors_.traits.names[4])return false;
        const auto& a=part->arguments[1];
        const auto* n=invocation_name(a.type);
        if(a.pack||a.expression||!element_namespace(w.from(),n,cursors_.api,1,1,w.point())||
           !invoke_component(n->last(),0))return false;
        const auto* q=graph_.names.find(cursors_.api,n->last().identifier);
        const auto* b=q?q->type:nullptr;
        if(!b||q->value||q->functions||b!=q->tag||!b->introduced_by_using||b->declared_in!=cursors_.api||
           b->hidden||b->invisible||!b->ordinal||b->ordinal>=w.point())return false;
        const auto* tag=cursors_.traits.tag;
        for(unsigned i=0;i<depth;++i) {
            if(!tag||!type_tags_.contains(tag))return false;
            tag=type_tags_.at(tag);
        }
        return tag&&b->entity==tag&&same_type(b->type,tag->type);
    }
    bool vec_ref(const VectorPattern& w,const Expr* e,bool cv) {
        const auto* n=vec_same(w,e);
        if(!n||!vec_read(w,n->arguments[0]))return false;
        const auto& a=n->arguments[1];
        return !a.pack&&!a.expression&&expected_written_ref(a.type,w.id(),cv);
    }
    bool vec_moving(const VectorPattern& w,const Expr* e,bool cv) {
        const auto* same=vec_same(w,e);
        if(!same||!selector_written_type_arg(same->arguments[0],w.id(1)))return false;
        const auto& a=same->arguments[1];
        const auto* n=invocation_name(a.type);
        const auto* family=cursors_.types[Cursors::Moving];
        if(a.pack||a.expression||!element_namespace(w.from(),n,cursors_.api,1,1,w.point())||
           !invoke_component(n->last(),1)||!invoke_tag(family,cursors_.api,n->last()))return false;
        const auto& ptr=n->last().arguments[0];
        const auto* t=ptr.type;
        if(!t||ptr.pack||ptr.expression||t->specifiers.size!=1+unsigned(cv)||
           (cv&&!cursor_keyword(t->specifiers[0],TokenKind::KW_CONST))||
           !view_named(t->specifiers[cv?1:0],w.id())||
           !cast_reference_declarator(t->declarator,TokenKind::OP_STAR,true,false))return false;
        vec_.calls.push_back(VP::Use{family,n->last().location,2,0,nullptr,cv?unsigned(kConst):0u});
        return true;
    }
    bool vec_range(const VectorPattern& w,const Expr* e) {
        using K=TokenKind;
        const auto* test=expected_binary(e,K::OP_LAND);
        const auto* a=test?expected_binary(test->left,K::OP_LOR):nullptr;
        const auto* first=a?expected_binary(a->left,K::OP_LOR):nullptr;
        if(!first||!vec_pack(w)||!vec_category(w,first->left,2)||!vec_category(w,first->right,1)||
           !vec_category(w,a->right,0))return false;
        const auto* b=expected_binary(test->right,K::OP_LOR);
        const auto* c=b?expected_binary(b->left,K::OP_LOR):nullptr;
        const auto* d=c?expected_binary(c->left,K::OP_LOR):nullptr;
        const auto* f=d?expected_binary(d->left,K::OP_LOR):nullptr;
        if(!f||!vec_ref(w,f->left,true)||!vec_ref(w,f->right,false))return false;
        const ClassEntity* text=nullptr;
        const auto* n=vec_value(w,d->right,w.ns(),2,text);
        if(!n||text!=vec_.classes[VP::Text]||!selector_written_type_arg(n->arguments[0],w.id())||
           !vec_read(w,n->arguments[1]))return false;
        vec_.calls.push_back(VP::Use{text,n->location,1});
        return vec_moving(w,c->right,false)&&vec_moving(w,b->right,true);
    }
    bool vec_values(const VectorPattern& w,const Expr* e) {
        const auto* both=expected_binary(e,TokenKind::OP_LAND);
        if(!both||!vec_pack(w))return false;
        for(unsigned i=0;i<2;++i) {
            const auto* n=vec_same(w,i?both->right:both->left);
            if(!n||!selector_written_type_arg(n->arguments[0],w.id(i))||
               up_nested(n->arguments[1],w.id(i))!=cursors_.traits.names[1])return false;
        }
        return true;
    }
    bool vec_nested(const VectorPattern& w,const Expr* e) {
        const auto* both=expected_binary(e,TokenKind::OP_LAND);
        const auto* test=both?expected_binary(both->left,TokenKind::OP_LOR):nullptr;
        const auto* copy=both?invoke_trait(both->right,GnuTrait::IsConstructible,2):nullptr;
        if(!test||!copy||!vec_pack(w)||!expected_param_name(invocation_name(copy->types[0]),w.id())||
           !expected_written_ref(copy->types[1],w.id(1),true))return false;
        const auto* same=vec_same(w,test->left);
        const ClassEntity* family=nullptr;
        const auto* n=vec_value(w,test->right,w.ns(),2,family);
        if(!n||!same||family!=vec_.classes[VP::Recursive]||!selector_written_type_arg(same->arguments[0],w.id())||
           up_nested(same->arguments[1],w.id(1))!=cursors_.traits.names[1]||
           !selector_written_type_arg(n->arguments[0],w.id())||!selector_written_type_arg(n->arguments[1],w.id(1)))return false;
        vec_.calls.push_back(VP::Use{family,n->location,1});
        return true;
    }
    bool vec_text_base(const VectorPattern& w) {
        const auto* args=w.c->templ->arguments;
        const auto& x=w.name().arguments;
        const auto& b=w.spec()->bases[0];
        const auto* family=vec_.classes[VP::Text];
        if(!invoke_argument(x[0],args[0],w.arg())||x[1].pack||x[1].expression||
           !vec_string_type(w,x[1].type,false)||!same_type(args[1],text_owner_.narrow->type)||
           x[2].pack||x[2].expression||!selector_void_default(x[2].type)||!args[2]||!IsVoid(args[2])||args[2]->cv||
           w.c->bases||w.c->base_count||!w.c->dependent_bases||!invoke_base(b,true)||b.name->components.size!=1||
           !invoke_component(b.name->last(),2)||!invoke_tag(family,w.ns(),b.name->last())||
           !vec_visible(w,w.ns(),b.name->last()))return false;
        const auto& a=b.name->last().arguments;
        const auto* c=invocation_instance(graph_.logical_or_base_type(&b),2);
        if(!c||c->templ->pattern!=family||!invoke_argument(a[0],c->templ->arguments[0],w.arg())||
           !vec_string_ref(c->templ->arguments[1])||a[1].expression||a[1].pack||!vec_string_type(w,a[1].type,true))return false;
        vec_.calls.push_back(VP::Use{family,b.name->last().location,0,0,c});
        return true;
    }
