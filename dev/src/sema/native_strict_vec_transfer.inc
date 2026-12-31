// SPDX-License-Identifier: Apache-2.0
// The pair pattern actually selected by the partial and both complete
// constructibility operands must be the same checked two-field record.
    bool vec_pair_name(const VectorPattern& w,const Name* n,const ClassEntity* cls) {
        if(!n||n->components.size!=1||n->global||n->typename_keyword||!invoke_component(n->last(),2)||
           !vec_visible(w,w.ns()->parent,n->last())||!invoke_tag(cls,w.ns()->parent,n->last()))return false;
        const auto& a=n->last().arguments;
        return !a[0].pack&&!a[0].expression&&a[0].type&&a[0].type->specifiers.size==2&&
            cursor_keyword(a[0].type->specifiers[0],TokenKind::KW_CONST)&&view_named(a[0].type->specifiers[1],w.id())&&
            selector_empty_declarator(a[0].type->declarator)&&selector_written_type_arg(a[1],w.id(1));
    }
    bool vec_pair(const VectorPattern& w,const Expr* e) {
        const auto& a=w.name().arguments[0];
        const auto* n=invocation_name(a.type);
        const auto* q=invoke_trait(e,GnuTrait::IsConstructible,2);
        const auto* rhs=q?q->types[1]:nullptr;
        if(!n||!rhs||rhs->specifiers.size!=2||a.expression||a.pack||
           !cursor_keyword(rhs->specifiers[0],TokenKind::KW_CONST)||rhs->specifiers[1].kind!=DeclSpecKind::Name||
           !cast_reference_declarator(rhs->declarator,TokenKind::OP_AMP,true,false))return false;
        const auto* form=invocation_instance(w.c->templ->arguments[0],2);
        const auto* record=form?form->templ->pattern:nullptr;
        if(!record||!record_form_identity(record,form,false)||!inert_class_templates_.contains(record)||
           record->templ->definition->members.size!=15||!vec_pair_name(w,n,record)||
           !vec_pair_name(w,invocation_name(q->types[0]),record)||!vec_pair_name(w,rhs->specifiers[1].name,record))return false;
        const auto* f=form->templ;
        if(!f->arguments[0]||f->arguments[0]->cv!=kConst||!same_type(f->arguments[0]->unqualified,w.arg()->type)||
           !same_type(f->arguments[1],w.arg(1)->type)||f->specialization_location!=n->last().location||
           f->dependent_repeats!=6)return false;
        return record_formations_.emplace(form,6).second;
    }
    bool vec_reference(const VectorPattern& w,const Expr* e,bool move) {
        const auto* rt=w.ns()->parent;
        const auto* call=alloc_call(e,0);
        const auto* n=call?expected_id(call->callee):nullptr;
        if(!n||!slot_.address||!slot_.address->owner||slot_.address->owner->parent!=rt||
           !element_namespace(w.from(),n,rt,2,1,w.point())||!invoke_component(n->last(),1))return false;
        const auto* f=slot_reference(e,w.id(),move);
        if(!f||(!move&&vec_.unevaluated!=f))return false;
        vec_.unevaluated=f;
        return true;
    }
    bool vec_move(const VectorPattern& w,const Expr* e) {
        const auto* n=expected_noexcept(e);
        const auto* x=n?bare(n->operand):nullptr;
        if(!x||x->kind!=ExprKind::FunctionalCast)return false;
        const auto& c=static_cast<const FunctionalCastExpr&>(*x);
        return c.type.size==1&&view_named(c.type[0],w.id())&&!c.braced&&!c.aggregate&&c.arguments.size==1&&
            vec_reference(w,c.arguments[0],true);
    }
    bool vec_local(const VectorPattern& w,const Expr* e,unsigned role,unsigned repeats) {
        const ClassEntity* family=nullptr;
        const auto* id=vec_value(w,e,w.ns(),1,family);
        if(!id||family!=vec_.classes[role]||!selector_written_type_arg(id->arguments[0],w.id()))return false;
        vec_.calls.push_back(VP::Use{family,id->location,repeats});
        return true;
    }
    bool vec_supported(const VectorPattern& w,const Expr* e) {
        using K=TokenKind;
        const auto* a=expected_binary(e,K::OP_LAND);
        const auto* b=a?expected_binary(a->left,K::OP_LAND):nullptr;
        const auto* c=b?expected_binary(b->left,K::OP_LAND):nullptr;
        const auto* either=b?expected_binary(b->right,K::OP_LOR):nullptr;
        const auto* last=a?expected_noexcept(a->right):nullptr;
        if(!c||!either||!last||!vec_local(w,c->left,VP::Shape,2)||!expected_size_pattern(c->right,w.id(),true)||
           !vec_local(w,either->left,VP::Moves,1)||!vec_local(w,either->right,VP::Key,1))return false;
        const auto* source=slot_destructor(last->operand,w.id(),false);
        return vec_reference(w,source,false);
    }
    bool vec_scalar(const TypeId* t,FundamentalType type,bool ref=false) {
        using F=FundamentalType;using K=TokenKind;
        if(!t||t->specifiers.empty()||(ref?!cast_reference_declarator(t->declarator,K::OP_AMP,true,false):
            !selector_empty_declarator(t->declarator)))return false;
        unsigned i=0;
        const auto* s=t->specifiers.data;
        if(ref&&!cursor_keyword(s[i++],K::KW_CONST))return false;
        if(type==F::UnsignedChar||type==F::UnsignedLongInt) {
            if(t->specifiers.size!=i+2||!cursor_keyword(s[i++],K::KW_UNSIGNED))return false;
        }
        const auto kw=type==F::UnsignedLongInt?K::KW_LONG:type==F::Double?K::KW_DOUBLE:
            type==F::UnsignedInt?K::KW_UNSIGNED:type==F::Void?K::KW_VOID:K::KW_CHAR;
        return t->specifiers.size==i+1&&cursor_keyword(s[i],kw);
    }
    bool vec_byte(const VectorPattern& w,const Expr* e,unsigned i,bool wide) {
        const auto* n=vec_same(w,e);
        if(!n||!selector_written_type_arg(n->arguments[0],w.id(i)))return false;
        const auto& a=n->arguments[1];
        return !a.pack&&!a.expression&&vec_scalar(a.type,wide?FundamentalType::UnsignedChar:FundamentalType::Char);
    }
    bool vec_pointer(const VectorPattern& w,const Expr* e,unsigned i) {
        const ClassEntity* primary=nullptr;
        const auto* id=vec_value(w,e,w.ns()->parent,1,primary);
        const auto it=pointer_delegates_.find(primary);
        return id&&it!=pointer_delegates_.end()&&predicate_value_name(it->second.impl)==vec_.member&&selector_written_type_arg(id->arguments[0],w.id(i));
    }
    bool vec_copy(const VectorPattern& w,const Expr* e) {
        using K=TokenKind;
        const auto* a=expected_binary(e,K::OP_LOR);
        const auto* b=a?expected_binary(a->left,K::OP_LOR):nullptr;
        const auto* c=b?expected_binary(b->left,K::OP_LOR):nullptr;
        if(!c)return false;
        const auto* same=vec_same(w,c->left);
        const auto* high=expected_binary(c->right,K::OP_LAND);
        const auto* low=expected_binary(b->right,K::OP_LAND);
        const auto* p=expected_binary(a->right,K::OP_LAND);
        const auto* both=p?expected_binary(p->left,K::OP_LAND):nullptr;
        const auto* test=p?invoke_trait(p->right,GnuTrait::IsConvertible,2):nullptr;
        if(!same||!high||!low||!both||!test||!selector_written_type_arg(same->arguments[0],w.id())||
           !selector_written_type_arg(same->arguments[1],w.id(1))||!vec_byte(w,high->left,0,true)||
           !vec_byte(w,high->right,1,false)||!vec_byte(w,low->left,0,false)||!vec_byte(w,low->right,1,true)||
           !vec_pointer(w,both->left,0)||!vec_pointer(w,both->right,1))return false;
        return expected_param_name(invocation_name(test->types[0]),w.id(1))&&
            expected_param_name(invocation_name(test->types[1]),w.id());
    }
    bool vec_string_type(const VectorPattern& w,const TypeId* t,bool ref) {
        const auto* b=text_owner_.alias;
        if(!b||!text_owner_.narrow||!t||t->specifiers.size!=(ref?2u:1u))return false;
        if(ref?(!cursor_keyword(t->specifiers[0],TokenKind::KW_CONST)||
           !cast_reference_declarator(t->declarator,TokenKind::OP_AMP,true,false)):!selector_empty_declarator(t->declarator))
            return false;
        const auto& s=t->specifiers[ref?1:0];
        return s.kind==DeclSpecKind::Name&&element_namespace(w.from(),s.name,cursors_.api,1,1,w.point())&&
            invoke_component(s.name->last(),0)&&s.name->last().identifier==b->name&&b->declared_in==cursors_.api&&
            b->ordinal&&b->ordinal<=w.point()&&same_type(b->type,text_owner_.narrow->type);
    }
    bool vec_string_ref(const Type* q) {
        return text_owner_.narrow&&q&&q->kind==TypeKind::LValueReference&&!q->cv&&q->element&&
            q->element->cv==kConst&&same_type(q->element->unqualified,text_owner_.narrow->type);
    }
    bool vec_constructor(const VectorPattern& w,const Expr* e) {
        const auto* a=expected_binary(e,TokenKind::OP_LAND);
        const auto* b=a?invoke_trait(a->left,GnuTrait::IsClass,1):nullptr;
        const auto* c=a?invoke_trait(a->right,GnuTrait::IsConstructible,2):nullptr;
        const auto& x=w.name().arguments;
        const auto* args=w.c->templ->arguments;
        if(!b||!c||!expected_param_name(invocation_name(b->types[0]),w.id())||
           !expected_param_name(invocation_name(c->types[0]),w.id())||(!selector_written_type_arg(x[0],w.id())||!same_type(args[0],w.arg()->type))||
           x[1].pack||x[1].expression)return false;
        if(vec_.next==VP::TextRef)return vec_string_ref(args[1])&&vec_string_type(w,x[1].type,true)&&
            vec_string_type(w,c->types[1],true);
        using F=FundamentalType;
        const auto type=vec_.next==VP::U32?F::UnsignedInt:vec_.next==VP::U64?F::UnsignedLongInt:F::Double;
        return args[1]&&args[1]->kind==TypeKind::Fundamental&&!args[1]->cv&&args[1]->fundamental==type&&
            vec_scalar(x[1].type,type)&&vec_scalar(c->types[1],type,true)&&!x[2].pack&&!x[2].expression&&
            selector_void_default(x[2].type)&&args[2]&&IsVoid(args[2])&&!args[2]->cv;
    }
