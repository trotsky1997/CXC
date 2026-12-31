// SPDX-License-Identifier: Apache-2.0
    bool cursor_declaration(const TemplateDecl& t,const Scope* owner) {
        if(iterator_traits_.empty()||grouped_observation_||!tag_mode(owner)||!t.parameters||!t.declaration||TemplateConstraint(t)||
           t.kind!=DeclKind::Template||(cursors_.api&&cursors_.api!=owner)||!step(t.location))return false;
        if(cursors_.api&&(t.declaration->kind==DeclKind::Function||t.declaration->kind==DeclKind::DeductionGuide)) {
            if(t.declaration->kind==DeclKind::Function?!cursor_free(t):!cursor_guide(t))return false;
            ++out_.lookup_identity_checks;
            return true;
        }
        if(t.declaration->kind!=DeclKind::Class)return false;
        const auto& d=static_cast<const ClassDecl&>(*t.declaration);
        const auto* w=d.specifier.kind==DeclSpecKind::Class?d.specifier.class_specifier:nullptr;
        if(!w||!w->name||w->key!=TokenKind::KW_CLASS||!plain_name(w->name)||w->name->qualified())return false;
        using F=Cursors;
        const unsigned sizes[]={35,50,32,15,9,10,23};
        unsigned k=0;
        while(k<7&&sizes[k]!=w->members.size)++k;
        if(k==7||cursors_.types[k]||(!cursors_.api&&k!=F::Moving))return false;
        const auto* policy=k==F::Input&&t.parameters->parameters.size==2&&t.parameters->parameters[1]?
            t.parameters->parameters[1]->default_type:nullptr;
        if(k==F::Input&&!policy)return false;
        const auto* c=inert_record_primary(t,owner,w,k==F::Input?2:1,false,TokenKind::KW_CLASS,false,nullptr,
                                            false,false,CallableRecord::None,k<=F::Reverse||k==F::Input,policy);
        if(!c)return false;
        if(!cursors_.api) {
            if(iterator_traits_.size()!=1||!iterator_traits_.begin()->second.partial)return false;
            cursors_.api=owner;
            cursors_.primary=iterator_traits_.begin()->first;
            cursors_.rt=cursors_.primary->owner;
            cursors_.traits=iterator_traits_.begin()->second;
        }
        CursorFrame a{static_cast<F::Family>(k),c,c->templ->head,c->scope};
        a.point=c->templ->definition_ordinal;
        if(!isolated_at(owner,a.point))return false;
        if(k<=F::Reverse) {
            if(!cursor_traits(a,w->members[0]))return false;
        }
        const auto* m=w->members.data;
        if(c->member_count!=(k==F::Counted||k==F::Insert?2u:1u))return false;
        if(k==F::Moving) {
            if(!cursor_moving(a,m))return false;
        }else if(k==F::Counted) {
            if(!cursor_counted(a,m))return false;
        }else if(k==F::Reverse) {
            if(!cursor_reverse(a,m))return false;
        }else if(k>=F::Back&&k<=F::Insert) {
            if(!cursor_output(a,m))return false;
        }else if(!cursor_input(a,m))return false;
        cursors_.types[k]=c;
        ++out_.lookup_identity_checks;
        return true;
    }
