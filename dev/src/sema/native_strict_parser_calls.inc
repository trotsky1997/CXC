// SPDX-License-Identifier: Apache-2.0
// Collect a distinct witness for each source call. The ordinary use graph
// is joined against these identities before any reader can be activated.
    bool parser_receiver(const Expr* e,unsigned role) {
        const auto* g=parser_.readers[role];
        const auto* v=parser_.input;
        if(!g||!v||!v->type||!e||e->kind!=ExprKind::Call||writer_selected(e)!=g||!step(e->location)||
           !e->facts||e->facts->flags!=kDirectCall||e->facts->category!=ValueCategory::PRValue||
           !same_type(e->facts->type,g->type->element))return false;
        const auto* c=e->facts->conversion;
        if(!pair_standard(c)||c->argument||c->constructor||!c->initialization||c->rvalue_reference||
           c->first!=LvalueTransform::None||c->second!=ValueConversion::None||
           !same_type(c->result,g->type->element)||!checked_type(c->target)||
           !same_type(c->target->unqualified,c->result)||c->target->cv!=(role?kConst:0))return false;
        const auto& a=static_cast<const CallExpr&>(*e);
        if(!a.arguments.empty()||!a.callee||a.callee->kind!=ExprKind::Member)return false;
        const auto& m=static_cast<const MemberExpr&>(*a.callee);
        const auto* x=m.facts;
        const auto* cv=x?x->conversion:nullptr;
        const auto* base=m.base?m.base->facts:nullptr;
        if(!x||x->entity!=g||x->flags!=kBoundMember||!same_type(x->type,g->type)||
           m.op!=PK::OP_DOT||!expected_param_name(m.member,g->name)||!base||base->flags||
           !unqualified_id(m.base,v->name)||base->entity!=v||base->conversion||
           base->category!=ValueCategory::LValue||!same_type(base->type,v->type->element)||
           !cv||cv->form!=ConversionForm::Reference||!cv->implicit_object||cv->temporary||cv->qualification||
           cv->constructor||cv->ambiguous||cv->argument||cv->after||cv->initialization||
           cv->first!=LvalueTransform::None||cv->second!=ValueConversion::None||
           !same_type(cv->target,v->type)||!same_type(cv->result,base->type))return false;
        parser_.calls[role]=e;
        return true;
    }
    const CallExpr* parser_direct(const Expr* e,const FunctionEntity* g,bool word) {
        const auto result=word?PA::Read:PA::Bool;
        if(!g||!query_node(query_switch_,e,ExprKind::Call,result,result,word,g)||writer_selected(e)!=g||
           !same_type(e->facts->type,g->type->element))return nullptr;
        const auto& call=static_cast<const CallExpr&>(*e);
        const auto* id=call.callee;
        const auto* a=id?id->facts:nullptr;
        if(!a||!unqualified_id(id,g->name)||a->entity!=g||a->flags||a->conversion||
           a->category!=ValueCategory::LValue||!same_type(a->type,g->type)||!query_lookup(g->owner,g,false)||
           call.arguments.size!=g->type->param_count||call.arguments.size!=(word?1u:5u))return nullptr;
        return &call;
    }
    bool parser_ordinal(const Expr* e,uint32_t& ordinal) {
        if(!e||!e->facts||e->facts->value>63||e->facts->value+1>=parser_.words.size()||
           !query_label(query_switch_,e,true,e->facts->value))return false;
        ordinal=static_cast<uint32_t>(e->facts->value);
        return true;
    }
    bool parser_words() {
        // Preserve the previously checked switch in ordinal order. The
        // default is also a real static literal, separate from all labels.
        auto q=query_switch_;
        if(!q.f||!q.key||q.f->owner==parser_entry_->owner||!q.key->definition||
           !parser_entry_->owner->directives||parser_entry_->owner->directives->scope!=q.f->owner||
           !q.f->body||!q.f->body->body||q.f->body->body->items.size!=2)return false;
        const auto& items=q.f->body->body->items;
        const auto& sw=static_cast<const ConditionalLoopStmt&>(*items[0]);
        const auto* block=search_block(sw.body,q.key->definition->enumerators.size);
        if(!block||block->items.empty()||block->items.size>64)return false;
        auto& words=parser_.words;
        words.resize(block->items.size+1);
        parser_.word_sites.resize(words.size());
        for(const auto* s:block->items) {
            const auto& row=static_cast<const CaseStmt&>(*s);
            if(row.converted>=block->items.size||!words[row.converted].empty()||
               !query_literal(q,inert_return(row.body),PA::Read,false,&words[row.converted]))return false;
            parser_.word_sites[row.converted]=inert_return(row.body);
        }
        if(!query_literal(q,inert_return(items[1]),PA::Read,true,&words.back()))return false;
        parser_.word_sites.back()=inert_return(items[1]);
        parser_.spelling=q.f;
        return true;
    }
    bool parser_test(const ParserFrame& f,const Expr* e,PP phase,PO offset,bool exact,bool end) {
        const auto* call=parser_direct(e,parser_.matches,false);
        if(!call||parser_.tests.size()>=256)return false;
        const auto& a=call->arguments;
        const auto* index=offset==PO::Prefix?f.prefix:f.cursor;
        if(!query_name(query_switch_,a[0],f.bytes,PA::Read,PA::Read,true)||!parser_size(a[1],f.size,true)||
           (offset==PO::Zero?!query_number(query_switch_,a[2],0,PA::Size,true):!parser_size(a[2],index,true))||
           !parser_bool(a[4],exact))return false;
        NativeParserTest t;
        t.call=e;t.phase=phase;t.offset=offset;t.exact=exact;t.group_end=end;
        if(a[3]&&a[3]->kind==ExprKind::Call) {
            const auto* word=parser_direct(a[3],parser_.spelling,true);
            if(phase!=PP::Choice||!word||!parser_ordinal(word->arguments[0],t.ordinal))return false;
            t.spelling=a[3];
        }else {
            auto q=query_switch_;
            if(!query_literal(q,a[3],PA::Read,false,&t.key))return false;
            t.literal=a[3];
        }
        parser_.tests.push_back(std::move(t));
        return true;
    }
