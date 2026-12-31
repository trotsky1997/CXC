// SPDX-License-Identifier: Apache-2.0
// Uninstantiated shared-control declarations. An object, a request for
// a concrete deleter/constraint, or any actual call needs its own proof.
// Read only the existing syntax, bindings and specialization tables here.
    struct SharedDeclarations {
        enum Step : unsigned {Array,Bounded,Unbounded,Accept,Conversion,External,Block,
            SelfForward,OwnerForward,WeakForward,Declare,Shared,Cast,MoveCast,Weak,Self,
            Make,Equal,NullRight,NullLeft,Complete};
        unsigned next=Array,extra=0;
        const ClassEntity *array=nullptr,*external=nullptr,*block=nullptr,*self=nullptr,*shared=nullptr,*weak=nullptr;
        const ClassEntity* prior[3]{};
        const ClassEntity* adopt=nullptr;
        const AliasTemplateEntity* conversion=nullptr;
        const FunctionEntity *accept=nullptr,*factory=nullptr;
        const Expr* trap=nullptr;
        const Identifier *object=nullptr,*view=nullptr,*group=nullptr,*link=nullptr,*cast=nullptr,*get=nullptr;
        const FunctionEntity *ext[4]{},*local[11]{};
        const FunctionEntity *owner[38]{},*observer[23]{},*base[15]{};
        std::unordered_set<const Entity*> members;
        std::unordered_set<const FunctionEntity*> functions;
        std::unordered_map<const ClassEntity*,bool> forms;
        NativeStrictTemplateAudit::Formations guards;
    } sh_;
    using SH=SharedDeclarations;
    bool sh_register(const FunctionEntity* f) {
        return quiet_method(f)&&!f->naked&&!f->denotes&&!f->is_consteval&&!f->default_arguments&&
            !f->always_inline&&!f->gnu_inline&&!f->unavailable&&!f->overloadable&&
            !graph_.symbol_attributes(f)&&!graph_.asm_label(f)&&!graph_.throw_specification(f)&&
            sh_.members.insert(f).second&&sh_.functions.insert(f).second;
    }
    bool sh_head(const TemplateDecl& t,const FunctionEntity* f,const Scope* ns,unsigned count,bool pack) {
        const auto* h=HeadOf(f);const auto* home=f->template_parameters;
        if(!h||h->count!=count||!h->parameters||!h->parameters[0]||h->trailing_pack+unsigned(pack)!=count||
           !home||home->kind!=ScopeKind::TemplateParameters||home->parent!=ns||home->directives||
           !t.parameters||t.parameters->parameters.size!=count||h->argument_defaults)return false;
        const bool converting=count==2&&!pack&&ns->kind==ScopeKind::Class&&ns->entity!=sh_.self;
        for(unsigned i=0;i<count;++i) {
            const auto* p=h->parameters[i];const auto* w=t.parameters->parameters[i];
            if(!p||!w||p->name!=w->name||p->index!=i||!p->canonical||p->non_type||p->template_template||
               p->owner!=h->parameters[0]->owner||(p->owner!=home&&(f!=sh_.factory||!p->owner||
                 p->owner->parent!=ns||p->owner->kind!=ScopeKind::TemplateParameters||p->owner->directives))||
               w->kind!=TemplateParameterKind::Type||p->pack!=w->pack||
               p->pack!=(i>=h->trailing_pack)||w->default_value||(h->default_values&&h->default_values[i])||
               (h->defaults?h->defaults[i]:nullptr)!=w->default_type||!checked_type(p->type)||
               p->type->kind!=TypeKind::TemplateParameter)return false;
            if(converting&&i==1) {
                const auto* n=invocation_name(w->default_type);
                const auto* c=ns->entity==sh_.shared?sh_.shared:sh_.weak;
                if(!n||p->name||!c||!sh_.conversion||!f->definition_ordinal||
                   !element_namespace(home,n,sc_.control->owner,3,1,f->definition_ordinal)||
                   !invoke_component(n->last(),2)||n->last().identifier!=sh_.conversion->name||
                   !selector_written_type_arg(n->last().arguments[0],c->templ->head->parameters[0]->name)||
                   !selector_written_type_arg(n->last().arguments[1],h->parameters[0]->name))return false;
            }else if(!p->name||w->default_type)return false;
        }
        return true;
    }
    bool sh_array(const TemplateDecl& t) {
        const auto* w=alloc_spec(t);
        const auto* c=w?selector_definition(w,t.location):nullptr;
        if(!c||!c->templ||(sh_.array?c->templ->pattern!=sh_.array:!array_family(c))||
           !type_only_unary_predicate(t)||!sh_.members.insert(c).second)return false;
        if(!sh_.array)sh_.array=c;
        const auto i=array_declarations_.find(sh_.array);
        if(i==array_declarations_.end())return false;
        return sh_.next==SH::Array?sh_.array==c:(sh_.next==SH::Unbounded?i->second.unbounded:i->second.bounded)==c;
    }
    const ClassEntity* sh_forward(const TemplateDecl& t,const Scope* ns,unsigned count) {
        if(ns!=alloc_.api||t.declaration->kind!=DeclKind::Class||TemplateConstraint(t))return nullptr;
        const auto& spec=static_cast<const ClassDecl&>(*t.declaration).specifier;
        const auto* n=spec.name;
        if(spec.kind!=DeclSpecKind::Elaborated||spec.keyword!=TokenKind::KW_CLASS||
           !plain_name(n)||n->qualified())return nullptr;
        const auto* c=alloc_tag(ns,n->last().identifier);const auto* f=c?c->templ:nullptr;
        const auto* h=f?f->head:nullptr;
        if(!h||!h->parameters||h->count!=1||!h->parameters[0]||!c->complete||!f->definition||
           f->definition->members.size!=count||c->key!=TokenKind::KW_CLASS||!up_head(t,h,ns,1))return nullptr;
        return c;
    }
    // Some translation units have a second declaration of all three
    // primaries, in the adjacent single-owner interface. The same binding
    // must be witnessed in both groups, in either include order.
    bool sh_predeclare(const TemplateDecl& t,const Scope* ns) {
        if(up_.next!=UP::Complete||sh_.extra>=3)return false;
        const auto i=sh_.extra;
        const auto* c=sh_forward(t,ns,i==0?38:i==1?23:15);
        if(!c)return false;
        sh_.prior[sh_.extra++]=c;
        return true;
    }
    bool sh_alias(const TemplateDecl& t,const Scope* ns) {
        if(t.declaration->kind!=DeclKind::Alias)return false;
        const auto& a=static_cast<const AliasDecl&>(*t.declaration);
        const auto* b=a.declared;const auto* q=a.name?graph_.names.find(ns,a.name):nullptr;
        if(!b||a.attributes||!q||q->value||q->type!=b||b->name!=a.name||b->aligned_alias||
           b->declared_in!=ns||b->introduced_by_using||!b->entity||b->entity->owner!=ns||
           b->kind!=BindingKind::TypeAlias||b->entity->kind!=EntityKind::AliasTemplate||
           !checked_type(b->type)||!same_type(b->type,b->entity->type)||!a.type||
           a.type->specifiers.size!=1||a.type->specifiers[0].kind!=DeclSpecKind::Decltype||
           !selector_empty_declarator(a.type->declarator))return false;
        const auto* z=static_cast<const AliasTemplateEntity*>(b->entity);
        const auto* h=z->head;
        if(!up_head(t,h,ns,2)||b->type->kind!=TypeKind::TemplateParameter||!b->type->entity||
           b->type->entity->kind!=EntityKind::TemplateParameter)return false;
        const auto* ty=static_cast<const TemplateParameterEntity*>(b->type->entity);
        const auto* expr=a.type->specifiers[0].operand;
        const auto* c=alloc_call(expr,1);const auto* n=c?expected_id(c->callee):nullptr;
        if(!n||ty->expression!=expr||ty->expression_scope!=h->parameters[0]->owner||
           n->components.size!=1||!invoke_component(n->last(),1)||n->last().identifier!=sh_.accept->name||
           !selector_written_type_arg(n->last().arguments[0],h->parameters[0]->name))return false;
        const auto* a0=alloc_call(c->arguments[0],0);
        const auto* u=a0?expected_id(a0->callee):nullptr;
        if(!u||!b->ordinal||!element_namespace(ty->expression_scope,u,allocator_rt(),2,1,b->ordinal)||!invoke_component(u->last(),1)||
           !up_unary(u->last().arguments[0].type,h->parameters[1]->name,TokenKind::OP_STAR))return false;
        const auto* entry=graph_.names.find(allocator_rt(),u->last().identifier);
        const auto* fn=entry&&entry->functions&&!entry->functions->next?function(entry->functions->binding):nullptr;
        if(!fn||!template_patterns_.contains(fn)||fn->owner!=allocator_rt()||fn->defined||fn->body||
           !fn->nothrow||!HeadOf(fn)||HeadOf(fn)->count!=1||!fn->type||fn->type->param_count||
           !up_rvalue(fn->type->element,HeadOf(fn)->parameters[0]->type)||!sh_.members.insert(z).second)return false;
        sh_.conversion=z;
        return true;
    }
    bool sh_accept(const TemplateDecl& t,const Scope* ns) {
        if(t.declaration->kind!=DeclKind::Simple)return false;
        const auto& d=static_cast<const SimpleDecl&>(*t.declaration);
        if(d.attributes||d.declarators.size!=1||d.declarators[0].initializer)return false;
        const auto* b=d.declarators[0].declared;
        const auto* f=function(b);
        const auto* q=f&&f->name?graph_.names.find(ns,f->name):nullptr;
        if(!f||!q||!q->functions||q->functions->next||q->functions->binding!=b||!binding_identity(b)||
           f->owner!=ns||!up_head(t,HeadOf(f),ns,1)||f->type->param_count!=1||!f->nothrow||f->member||
           !IsVoid(f->type->element)||!same_type(alloc_pointee(f->type->params[0]),HeadOf(f)->parameters[0]->type)||
           f->defined||f->body||f->default_arguments||f->internal_linkage||f->c_linkage||!sh_register(f))return false;
        sh_.accept=f;
        return true;
    }
    bool sh_type(const Type* ty,const ClassEntity* family,const Type* p,unsigned cv=0) {
        const auto* c=ty&&!ty->cv&&ty->kind==TypeKind::Class?ClassOf(ty):nullptr;
        const auto* f=c?c->templ:nullptr;
        const auto* arg=f&&f->argument_count==1&&f->arguments?f->arguments[0]:nullptr;
        return family&&arg&&arg->cv==cv&&same_type(p,arg->unqualified)&&f->pattern==family;
    }
    // Bind the first introducing name and every reuse of its canonical
    // dependent argument, including equivalent parameters of sibling heads.
    bool sh_form(const ClassEntity* family,const Type* p,unsigned loc,unsigned repeats) {
        const auto* c=family&&p?analyzer_.existing_unary_class_specialization(family,p):nullptr;
        if(!c||!up_form(c,family,p,nullptr,loc,repeats,0,true))return false;
        if(family==sh_.array)return sh_.guards.emplace(c,repeats).second;
        if(family==alloc_.type||family==alloc_.traits)return alloc_.forms.emplace(c,repeats+1).second;
        return true;
    }
    static const TemplateParameterEntity* sh_parameter(const ClassEntity* c) {
        return c->templ->head->parameters[0];
    }
    static const Name* sh_name(const DeclSpecifier& s) {
        return s.kind==DeclSpecKind::Name?s.name:nullptr;
    }
    static bool sh_application(const Name* n,const ClassEntity* family,const Identifier* p) {
        return n&&!n->global&&!n->dependent_qualifier&&n->components.size==1&&
            invoke_component(n->last(),1)&&n->last().identifier==family->name&&
            selector_written_type_arg(n->last().arguments[0],p);
    }
    bool sh_factory_decl(const TemplateDecl& t) {
        if(t.declaration->kind!=DeclKind::Simple||TemplateConstraint(t))return false;
        const auto& d=static_cast<const SimpleDecl&>(*t.declaration);
        if(d.attributes||d.specifiers.size!=1||d.declarators.size!=1||d.declarators[0].initializer)return false;
        const auto* b=d.declarators[0].declared;const auto* f=function(b);
        const auto* h=f?HeadOf(f):nullptr;const auto* n=sh_name(d.specifiers[0]);
        if(!f||!f->templated||!f->defined||!b||b->entity!=f||!binding_identity(b)||b->declared_in!=alloc_.api||
           !h||!h->parameters||h->count!=2||!h->parameters[0]||!h->parameters[1]||h->trailing_pack!=1||
           !t.parameters||t.parameters->parameters.size!=2||f->owner!=alloc_.api||!alloc_quiet(f)||
           !sh_application(n,sh_.shared,h->parameters[0]->name)||
           !sh_type(f->type->element,sh_.shared,h->parameters[0]->type)||
           !sh_form(sh_.shared,h->parameters[0]->type,n->last().location,18))return false;
        sh_.factory=f;
        return true;
    }
    bool sh_step(const TemplateDecl& t,const Scope* ns) {
        if(ns!=(sh_.next<=SH::Block?sc_.control->owner:alloc_.api))return false;
        switch(sh_.next) {
        case SH::Array:case SH::Bounded:case SH::Unbounded:return sh_array(t);
        case SH::Accept:return sh_accept(t,ns);
        case SH::Conversion:return sh_alias(t,ns);
        case SH::External:return (sh_.external=sh_class(t,ns,4,1));
        case SH::Block:return (sh_.block=sh_class(t,ns,11,2));
        case SH::SelfForward:return (sh_.self=sh_forward(t,ns,15));
        case SH::OwnerForward:return (sh_.shared=sh_forward(t,ns,38));
        case SH::WeakForward:return (sh_.weak=sh_forward(t,ns,23));
        case SH::Declare:return sh_factory_decl(t);
        case SH::Shared:return sh_class(t,ns,38,2)==sh_.shared;
        case SH::Cast:case SH::MoveCast:case SH::Equal:case SH::NullRight:case SH::NullLeft:
            return sh_operator(t);
        case SH::Weak:return sh_class(t,ns,23,2)==sh_.weak;
        case SH::Self:return sh_class(t,ns,15,1)==sh_.self&&sh_self();
        case SH::Make:return sh_make(t);
        default:return false;
        }
    }
    bool sh_declaration(const TemplateDecl& t,const Scope* ns) {
        if(alloc_.next!=DormantAllocator::Done||!tag_mode(ns)||!t.declaration||!t.parameters)return false;
        if(sh_.next==SH::Array||sh_.next==SH::Complete) {
            if(sh_predeclare(t,ns))return true;
        }
        if(!sc_.control||sh_.next==SH::Complete)return false;
        if(!sh_step(t,ns))return false;
        ++sh_.next;
        return true;
    }
    const ClassEntity* sh_class(const TemplateDecl& t,const Scope* ns,unsigned count,unsigned fields) {
        const auto* w=alloc_spec(t);const auto* c=w?selector_definition(w,t.location):nullptr;
        const auto* f=c?c->templ:nullptr;const bool derived=ns==sc_.control->owner;
        if(!f||f->pattern||f->role!=TemplateRole::Template||f->partials||f->partial_positions||
           f->explicit_instantiation||f->extern_instantiation||f->explicit_specialization||f->alias_stand_in||
           !f->head||!up_head(t,f->head,ns,1)||f->definition!=w||!f->definition_parameters||
           f->definition_parameters->parent!=ns||f->definition_parameters->directives||!c->scope||
           c->scope->directives||c->scope->entity!=c||c->scope->parent!=f->definition_parameters||
           c->owner!=ns||!c->complete||c->empty||c->dynamic||c->polymorphic||c->inherits_constructors||
           !c->user_declared_constructor||c->packed||c->pack||c->may_alias||c->alignment_request||
           c->layout!=FactState::NotStarted||!checked_type(c->type)||ClassOf(c->type)!=c||c->type->cv||
           !w->name||!plain_name(w->name)||w->name->qualified()||w->name->last().identifier!=c->name||
           w->key!=(derived?TokenKind::KW_STRUCT:TokenKind::KW_CLASS)||w->attributes||w->storage||w->final||
           w->members.size!=count||c->member_count!=fields||!c->members||!c->last_member||
           (fields==2?c->members->next:c->members)!=c->last_member||c->last_member->next||
           c->base_count!=unsigned(derived)||c->dependent_bases||w->has_base_clause!=derived||
           w->bases.size!=unsigned(derived)||alloc_tag(ns,c->name)!=c||!sh_.members.insert(c).second)return nullptr;
        if(derived&&(!c->bases||c->bases->base!=sc_.control||c->bases->next||c->bases->access!=Access::Public||w->bases[0].is_virtual||
           w->bases[0].has_access||!expected_param_name(w->bases[0].name,sc_.control->name)))return nullptr;
        return c;
    }
    enum SharedMethod : unsigned {
        ShCtor=1,ShInit=2,ShDtor=4,ShDelete=8,ShDefault=16,ShThrow=32,ShConstexpr=64,
        ShExplicit=128,ShConst=256,ShStatic=512,ShRequires=1024,ShPack=2048,ShHidden=4096,ShAssign=8192
    };
    struct SharedSignature {unsigned slot,arity,heads,items,flags=0;};
    // Check the semantic declarations, including hidden friends, access,
    // pack shapes, cv/ref overloads and non-evaluated constraints. The
    // initializers and individual operations are checked separately.
    bool sh_methods(const ClassEntity* c,const SharedSignature* plan,unsigned count,
                    const FunctionEntity** out) {
        const auto& w=c->templ->definition->members;
        for(unsigned j=0;j<count;++j) {
            const auto& row=plan[j];const auto i=row.slot;const auto flags=row.flags;
            if(i>=w.size||!w[i]||!step(w[i]->location))return false;
            const bool hidden=flags&ShHidden;
            const auto access=hidden?Access::Public:
                c==sh_.self&&i>5&&i<10?Access::Protected:
                (c==sh_.shared&&i<12)||(c==sh_.self&&i<5)?Access::Private:Access::Public;
            const SharedMethodMode mode{access,bool(flags&ShPack),hidden};
            const auto* f=up_method(w[i],hidden?alloc_.api:c->scope,row.arity,row.heads,
                flags&ShConstexpr,!(flags&ShThrow),flags&ShDelete,flags&ShDefault,
                flags&ShRequires,false,flags&ShStatic,false,&mode);
            const bool op=(flags&ShAssign)||(c==sh_.shared&&(i==34||i==35));
            if(!f||f->is_operator!=op||f->constructor!=bool(flags&ShCtor)||f->destructor!=bool(flags&ShDtor)||
               f->type->function_cv!=(flags&ShConst?kConst:0)||f->is_explicit!=bool(flags&ShExplicit)||
               ((f->constructor||f->destructor)&&!IsVoid(f->type->element))||
               (f->body&&(bool(f->body->ctor_initializer)!=bool(flags&ShInit)||f->body->body->items.size!=row.items))||
               (hidden&&(f->befriending->entity!=c||f->befriending->next))||
               ((flags&ShAssign)&&(!f->is_operator||f->operator_token!=TokenKind::OP_ASS||
                 !same_type(alloc_pointee(f->type->element,true),c->type))))return false;
            out[i]=f;
        }
        return true;
    }
    bool sh_methods() {
        const SharedSignature external[]{
            {1,1,0,0,ShCtor|ShInit|ShExplicit},{2,1,0,1,ShStatic},{3,1,0,1,ShStatic}};
        const SharedSignature block[]{
            {6,1,1,1,ShCtor|ShInit|ShExplicit|ShThrow|ShPack},
            {7,1,0,0,ShCtor|ShDelete|ShThrow},{8,1,0,0,ShAssign|ShDelete|ShThrow},
            {9,1,0,1,ShStatic},{10,1,0,5,ShStatic}};
        const SharedSignature owner[]{
            {8,3,0,0,ShCtor|ShInit},{9,1,1,1},{10,0,0,1},{11,0,0,4},
            {15,0,0,0,ShConstexpr|ShCtor|ShDefault},{16,1,0,0,ShConstexpr|ShCtor},
            {17,1,2,1,ShCtor|ShInit|ShExplicit|ShThrow|ShRequires},
            {18,2,1,1,ShCtor|ShInit},{19,2,1,2,ShCtor|ShInit},
            {20,1,0,1,ShCtor|ShInit},{21,1,2,1,ShCtor|ShInit},
            {22,1,0,2,ShCtor|ShInit},{23,1,2,2,ShCtor|ShInit},{24,0,0,1,ShDtor},
            {25,1,0,2,ShAssign},{26,1,2,2,ShAssign},{27,1,0,2,ShAssign},
            {28,1,2,2,ShAssign},{29,1,0,2,ShAssign},{30,0,0,1},{31,1,1,1,ShThrow|ShRequires},
            {32,1,0,6},{33,0,0,1,ShConst},{34,0,0,1,ShConst|ShRequires},
            {35,0,0,1,ShConst},{36,0,0,1,ShConst|ShExplicit},{37,0,0,1,ShConst}};
        const SharedSignature observer[]{
            {6,0,0,0,ShConstexpr|ShCtor|ShDefault},
            {7,1,2,1,ShCtor|ShInit},{8,1,0,1,ShCtor|ShInit},{9,1,2,3,ShCtor|ShInit},
            {10,1,0,2,ShCtor|ShInit},{11,1,2,1,ShCtor|ShInit},{12,0,0,1,ShDtor},
            {13,1,0,2,ShAssign},{14,1,0,2,ShAssign},{15,1,2,2,ShAssign},
            {16,1,2,2,ShAssign},{17,1,2,2,ShAssign},{18,0,0,1},{19,1,0,6},
            {20,0,0,1,ShConst},{21,0,0,1,ShConst},{22,0,0,2,ShConst}};
        const SharedSignature base[]{
            {2,1,0,1,ShHidden},{3,2,2,2,ShConst},{4,0,0,3,ShConst|ShThrow},
            {6,0,0,0,ShConstexpr|ShCtor|ShDefault},{7,1,0,0,ShCtor|ShConstexpr},
            {8,1,0,1,ShAssign},{9,0,0,0,ShDtor|ShThrow|ShDefault},
            {11,0,0,1,ShThrow},{12,0,0,1,ShConst|ShThrow},{13,0,0,1},{14,0,0,1,ShConst}};
        return sh_methods(sh_.external,external,3,sh_.ext)&&sh_methods(sh_.block,block,5,sh_.local)&&
            sh_methods(sh_.shared,owner,27,sh_.owner)&&sh_methods(sh_.weak,observer,17,sh_.observer)&&
            sh_methods(sh_.self,base,11,sh_.base);
    }
    static const CallExpr* sh_call(const Expr* e,const Identifier* member,unsigned n=0,const Identifier* object=nullptr) {
        const auto* call=alloc_call(e,n);
        return call&&opt_receiver(call->callee,member,object)?call:nullptr;
    }
    static const Expr* sh_arrow(const Expr* e,const Identifier* m) {
        if(!e||e->facts||e->kind!=ExprKind::Member)return nullptr;
        const auto& x=static_cast<const MemberExpr&>(*e);
        return x.op==TokenKind::OP_ARROW&&expected_param_name(x.member,m)?x.base:nullptr;
    }
    static const Expr* sh_cast(const Expr* e,const Identifier* p,bool unqualify=false) {
        if(!e||e->facts||e->kind!=ExprKind::Cast)return nullptr;
        const auto& x=static_cast<const CastExpr&>(*e);
        return x.cast==(unqualify?TokenKind::KW_CONST_CAST:TokenKind::KW_STATIC_CAST)&&
            up_unary(x.type,p,TokenKind::OP_STAR)?x.operand:nullptr;
    }
    static const Expr* sh_init(const FunctionEntity* f,unsigned i,unsigned n,const Identifier* field) {
        const auto* init=f->body->ctor_initializer;
        if(!init||init->initializers.size!=n||i>=n)return nullptr;
        const auto& x=init->initializers[i];
        return !x.braced&&!x.list&&!x.pack&&expected_param_name(x.name,field)&&
            x.arguments.size==1?x.arguments[0]:nullptr;
    }
    static const Expr* sh_set(const Stmt* s,const Identifier* field,const Identifier* object=nullptr) {
        const auto* x=expected_binary(slot_expression(s),TokenKind::OP_ASS,ExprKind::Assign);
        return x&&!x->facts&&opt_receiver(x->left,field,object)?x->right:nullptr;
    }
    static const Expr* sh_delete(const Stmt* s) {
        const auto* e=slot_expression(s);
        if(!e||e->facts||e->kind!=ExprKind::Delete)return nullptr;
        const auto& d=static_cast<const DeleteExpr&>(*e);
        return d.array||d.global?nullptr:d.operand;
    }
    static const NewExpr* sh_new(const Expr* e,bool placement) {
        if(!e||e->facts||e->kind!=ExprKind::New)return nullptr;
        const auto* x=static_cast<const NewExpr*>(e);
        return x->global==placement&&x->has_placement==placement&&x->placement.size==unsigned(placement)&&
            !x->parenthesized_type&&!x->constructor&&!x->deallocation&&!x->count&&!x->implicit_alignment&&
            x->initializer&&x->initializer->kind==InitializerKind::Parenthesized&&
            x->initializer->arguments.size==1&&!x->initializer->expression?x:nullptr;
    }
    // A dependent local has a real block binding even before instantiation.
    // No shadow of an argument or owner member may change the transfers.
    const InitDeclarator* sh_local(const FunctionEntity* f,unsigned i,bool pointer,
                                   const Identifier* type=nullptr,bool automatic=false,int nargs=0) {
        const auto* s=slot_declaration(f->body->body->items[i]);
        if(!s||s->kind!=DeclKind::Simple)return nullptr;
        const auto& d=static_cast<const SimpleDecl&>(*s);
        if(d.decomposition||d.attributes||d.declarators.size!=1||d.specifiers.size!=1||
           (automatic?!search_word(d.specifiers[0],TokenKind::KW_AUTO):
            type?!view_named(d.specifiers[0],type):!sh_name(d.specifiers[0])))return nullptr;
        const auto& x=d.declarators[0];const auto* b=x.declared;
        const auto* v=b&&b->entity&&b->entity->kind==EntityKind::Variable?
            static_cast<const VariableEntity*>(b->entity):nullptr;
        const auto* scope=b?b->declared_in:nullptr;const auto* a=x.initializer;
        if(!b||!v||!scope||scope->kind!=ScopeKind::Block||scope->parent!=f->scope||scope->directives||
           b->kind!=BindingKind::Variable||!b->name||b->name!=v->name||v->owner!=scope||v->is_static||
           v->is_thread_local||v->is_constexpr||v->member||v->constructor||!same_type(v->type,b->type)||
           graph_.names.find(f->scope,v->name)||(f->member&&graph_.names.find(f->owner,v->name))||
           (pointer?!cast_reference_declarator(x.declarator,TokenKind::OP_STAR,false,false):
                    !search_scalar_declarator(x.declarator))||!expected_param_name(x.declarator->name,b->name)||
           (nargs<0?a!=nullptr:!a||a->kind!=(nargs?InitializerKind::Parenthesized:InitializerKind::Assign)||
             a->arguments.size!=unsigned(nargs)||bool(a->expression)==bool(nargs)))return nullptr;
        return &x;
    }
    static const AliasDecl* sh_local_alias(const Stmt* item) {
        const auto* d=slot_declaration(item);
        if(!d||d->kind!=DeclKind::Alias)return nullptr;
        const auto* a=static_cast<const AliasDecl*>(d);const auto* b=a->declared;
        return !a->attributes&&a->name&&b&&b->name==a->name&&b->type&&b->kind==BindingKind::TypeAlias&&
            b->entity&&b->entity->kind==EntityKind::Typedef&&!b->aligned_alias&&!b->introduced_by_using&&
            b->declared_in&&b->declared_in->kind==ScopeKind::Block?a:nullptr;
    }
    struct SharedStorage {
        const Identifier *allocator=nullptr,*traits=nullptr;
    };
    bool sh_storage(const FunctionEntity* f,unsigned i,const Type* element,SharedStorage& storage) {
        const auto& q=f->body->body->items;
        const auto* local=sh_local(f,i,false,nullptr,false,-1);
        const auto* decl=local?static_cast<const SimpleDecl*>(slot_declaration(q[i])):nullptr;
        const auto* a=sh_local_alias(q[i+1]);const auto* n=decl?sh_name(decl->specifiers[0]):nullptr;
        const auto* m=a?invocation_name(a->type):nullptr;
        if(!n||!m||!f->definition_ordinal||!element_namespace(f->scope,n,alloc_.api,1,1,f->definition_ordinal)||
           !element_namespace(f->scope,m,alloc_.api,1,1,f->definition_ordinal)||
           !invoke_tag(alloc_.type,alloc_.api,n->last())||!invoke_tag(alloc_.traits,alloc_.api,m->last())||
           !sh_type(local->declared->type,alloc_.type,element)||
           !sh_type(a->declared->type,alloc_.traits,local->declared->type)||
           !sh_form(alloc_.type,element,n->last().location,1)||
           !sh_form(alloc_.traits,local->declared->type,m->last().location,0))return false;
        storage={local->declared->name,a->name};
        return true;
    }
    bool sh_allocation(const Expr* e,const FunctionEntity* f,const SharedStorage& s,unsigned op,
                       const Identifier* owned=nullptr) {
        const auto* call=alloc_call(e,op==0||op==5?2:3);
        const auto* n=call?expected_id(call->callee):nullptr;
        if(!n||n->global||n->components.size!=2||!invoke_component(n->components[0],0)||
           n->components[0].identifier!=s.traits||!invoke_component(n->last(),0))return false;
        const auto* m=alloc_.partial->templ->definition->members[14+op];
        if(m->kind==DeclKind::Template)m=static_cast<const TemplateDecl*>(m)->declaration;
        const auto* target=m->kind==DeclKind::Function?function(static_cast<const FunctionDecl*>(m)->declared):nullptr;
        if(!target||!alloc_.functions.contains(target)||target->name!=n->last().identifier||
           !opt_id(call->arguments[0],s.allocator))return false;
        if(op==0)return expected_literal(call->arguments[1],"1");
        if(!opt_id(call->arguments[1],owned))return false;
        if(op==5)return true;
        return op==4?slot_forward_pack(call->arguments[2],f):expected_literal(call->arguments[2],"1");
    }
    bool sh_array_check(const Expr* e,const Scope* from,const TemplateParameterEntity* p,uint32_t point,bool constraint=false) {
        const auto* n=expected_id(slot_unary(bare(e),TokenKind::OP_LNOT));
        if(!n)return false;
        const auto* base=same_type_base(sh_.array,false);
        const unsigned pos=n->components.size==2?0:3;
        if(!base||n->components.size!=pos+2||!invoke_component(n->last(),0)||
           n->last().identifier!=trivial_copy_value_member(base->templ->pattern))return false;
        if(pos) {
            auto prefix=*n;
            if(constraint&&!n->dependent_qualifier)prefix.components.size=4;
            if(!point||!element_namespace(from,&prefix,sc_.control->owner,3,prefix.components.size-3,point))return false;
        }else if(!element_lookup(from,sc_.control->owner,sh_.array->name,n->location,point))return false;
        const auto& x=n->components[pos];
        if(!invoke_component(x,1)||x.identifier!=sh_.array->name||
           !selector_written_type_arg(x.arguments[0],p->name))return false;
        if(constraint||!pos)return sh_form(sh_.array,p->type,x.location,constraint?0:2);
        const auto* c=analyzer_.existing_unary_class_specialization(sh_.array,p->type);
        return c&&sh_.guards.contains(c);
    }
    bool sh_guard(const ClassEntity* c) {
        const auto* p=sh_parameter(c);
        const auto* x=expected_binary(alloc_condition(c->templ->definition->members[0]),TokenKind::OP_LAND);
        return x&&sh_array_check(x->left,c->scope,p,c->templ->definition_ordinal)&&up_nonreference(x->right,c->scope,p->name);
    }
    bool sh_install(const ClassEntity* c,const FunctionEntity* ctor,const FunctionEntity* destroy,
                    const FunctionEntity* reclaim) {
        const auto* list=ctor->body->ctor_initializer;
        if(!list||list->initializers.size!=2)return false;
        const auto& base=list->initializers[0];
        if(base.list||base.pack||base.braced||base.arguments.size!=2||
           !expected_param_name(base.name,sc_.control->name))return false;
        for(unsigned i=0;i<2;++i) {
            const auto* f=i?reclaim:destroy;
            const auto* n=expected_id(slot_unary(base.arguments[i],TokenKind::OP_AMP));
            if(!n||n->global||n->components.size!=2||!invoke_component(n->components[0],0)||
               n->components[0].identifier!=c->name||!invoke_component(n->last(),0)||
               n->last().identifier!=f->name||!IsVoid(f->type->element)||
               !same_type(alloc_pointee(f->type->params[0]),sc_.control->type)||
               !f->scope->bindings->name||f->is_operator||destroy->name==reclaim->name)return false;
        }
        return true;
    }
    bool sh_external() {
        const auto* c=sh_.external;const auto* p=sh_parameter(c);
        const auto* v=slot_field(c,c->templ->definition->members[0],c->members,Access::Public);
        const auto* f=sh_.ext[1];const auto* drop=sh_.ext[2];const auto* free=sh_.ext[3];
        if(!v||!same_type(alloc_pointee(v->type),p->type)||!same_type(f->type->params[0],v->type)||
           !sh_install(c,f,drop,free)||!opt_id(sh_init(f,1,2,v->name),f->scope->bindings->name))return false;
        const auto* x=sh_arrow(sh_delete(drop->body->body->items[0]),v->name);
        const auto* y=sh_delete(free->body->body->items[0]);
        return opt_id(sh_cast(x,c->name),drop->scope->bindings->name)&&
               opt_id(sh_cast(y,c->name),free->scope->bindings->name);
    }
    bool sh_bytes(const ClassEntity* c,const Decl* member,const Identifier* p) {
        if(!member||member->kind!=DeclKind::Simple)return false;
        const auto& d=static_cast<const SimpleDecl&>(*member);const auto* a=d.attributes;
        if(!a||a->kind!=AttributeKind::Alignas||a->gnu||a->next||a->pack||
           !expected_param_name(invocation_name(a->type),p)||d.decomposition||d.declarators.size!=1)return false;
        const auto& x=d.declarators[0];const auto* b=x.declared;const auto* w=x.declarator;
        const auto* v=b&&b->entity&&b->entity->kind==EntityKind::Variable?static_cast<const VariableEntity*>(b->entity):nullptr;
        if(!v||v->data_member!=c->members||c->members->variable!=v||c->members->access!=Access::Public||
           c->members->packed||c->members->overlapping||v->is_static||v->is_mutable||!v->member||v->member_initializer||
           b->declared_in!=c->scope||!binding_identity(b)||!w||w->attributes||w->suffixes.size!=1||x.initializer||
           !v->type||v->type->kind!=TypeKind::Array||!byte_type(v->type->element)||v->type->element->cv||
           !expected_param_name(w->name,v->name))return false;
        const auto& suffix=w->suffixes[0];
        return suffix.kind==DeclaratorSuffixKind::Array&&!suffix.array_cv&&!suffix.array_static&&!suffix.array_star&&
            alloc_extent(suffix.bound,p);
    }
    bool sh_placement(const FunctionEntity* f,const Identifier* storage,const Identifier* p) {
        const auto* pack=f->type->params[0];
        const auto* x=sh_new(sh_set(f->body->body->items[0],sh_.object),true);
        if(!x||!expected_param_name(transform_name(x->type),p)||!slot_forward_pack(x->initializer->arguments[0],f)||
           pack->kind!=TypeKind::Expansion||!up_rvalue(pack->element,HeadOf(f)->parameters[0]->type)||
           !x->placement[0]||x->placement[0]->kind!=ExprKind::FunctionalCast)return false;
        const auto& token=static_cast<const FunctionalCastExpr&>(*x->placement[0]);
        const auto* n=token.type.size==1?sh_name(token.type[0]):nullptr;
        return n&&!n->global&&n->components.size==2&&invoke_component(n->components[0],0)&&
            n->components[0].identifier==slot_.address->owner->entity->name&&invoke_component(n->last(),0)&&
            n->last().identifier==slot_.address->name&&element_lookup(f->scope,allocator_rt(),n->components[0].identifier,n->location,f->definition_ordinal)&&
            !token.compound_type&&!token.aggregate&&token.arguments.empty()&&token.braced&&
            !token.braced->designators&&token.braced->elements.size==1&&alloc_void_cast(token.braced->elements[0],storage);
    }
    bool sh_block() {
        const auto* c=sh_.block;const auto* p=sh_parameter(c);
        const auto& m=c->templ->definition->members;
        const auto* v=slot_field(c,m[5],c->last_member,Access::Public);
        const auto* no=expected_noexcept(alloc_condition(m[3]));
        if(!v||!same_type(alloc_pointee(v->type),p->type)||!sh_guard(c)||
           !alloc_guard(m[1],c->scope,p->name,true,0,c->templ->definition_ordinal)||
           !expected_size_pattern(alloc_condition(m[2]),p->name,true)||!no||
           !slot_reference(slot_destructor(no->operand,p->name,false),p->name,false)||
           !sh_bytes(c,m[4],p->name))return false;
        sh_.object=v->name;
        const auto* f=sh_.local[6];const auto* drop=sh_.local[9];const auto* free=sh_.local[10];
        if(!sh_install(c,f,drop,free)||!slot_nullptr(sh_init(f,1,2,v->name))||
           !sh_placement(f,c->members->variable->name,p->name)||
           !same_type(alloc_pointee(sh_.local[7]->type->params[0],true,true),c->type)||
           !same_type(alloc_pointee(sh_.local[8]->type->params[0],true,true),c->type))return false;
        const auto* ptr=slot_destructor(slot_expression(drop->body->body->items[0]),p->name,true);
        if(!opt_id(sh_cast(sh_arrow(ptr,v->name),c->name),drop->scope->bindings->name))return false;
        const auto* x=sh_local(free,0,true,c->name);
        SharedStorage storage;
        if(!x||!same_type(alloc_pointee(x->declared->type),c->type)||
           !opt_id(sh_cast(x->initializer->expression,c->name),free->scope->bindings->name)||
           !sh_storage(free,1,c->type,storage))return false;
        const auto& q=free->body->body->items;
        return sh_allocation(slot_expression(q[3]),free,storage,5,x->declared->name)&&
               sh_allocation(slot_expression(q[4]),free,storage,1,x->declared->name);
    }
    static const SimpleDecl* sh_friend(const Decl* d,unsigned arity) {
        const auto* a=d&&d->kind==DeclKind::Template?static_cast<const TemplateDecl*>(d):nullptr;
        if(!a||!a->declaration||a->declaration->kind!=DeclKind::Simple||!a->parameters||
           a->parameters->parameters.size!=arity||TemplateConstraint(*a))return nullptr;
        for(unsigned i=0;i<arity;++i) {
            const auto* p=a->parameters->parameters[i];
            if(!p||p->kind!=TemplateParameterKind::Type||p->default_type||p->default_value||
               bool(p->name)!=(arity>1)||p->pack!=bool(i))return nullptr;
        }
        const auto* s=static_cast<const SimpleDecl*>(a->declaration);
        return !s->attributes&&!s->decomposition&&s->specifiers.size==2&&
            search_word(s->specifiers[0],TokenKind::KW_FRIEND)?s:nullptr;
    }
    bool sh_friend_class(const Decl* d,const ClassEntity* peer) {
        const auto* s=sh_friend(d,1);
        return s&&s->declarators.empty()&&s->specifiers[1].kind==DeclSpecKind::Elaborated&&
            s->specifiers[1].keyword==TokenKind::KW_CLASS&&expected_param_name(s->specifiers[1].name,peer->name)&&
            alloc_tag(alloc_.api,peer->name)==peer;
    }
    bool sh_pack(const FunctionEntity* f) {
        const auto* h=HeadOf(f);
        const auto* a=f->type->param_count==1?f->type->params[0]:nullptr;
        return h&&h->count==2&&h->trailing_pack==1&&a&&a->kind==TypeKind::Expansion&&
            up_rvalue(a->element,h->parameters[1]->type)&&sh_type(f->type->element,sh_.shared,h->parameters[0]->type);
    }
    bool sh_friend_factory(const Decl* d) {
        const auto* s=sh_friend(d,2);
        if(!s||s->declarators.size!=1||s->declarators[0].initializer)return false;
        const auto* b=s->declarators[0].declared;const auto* f=function(b);
        const auto* n=sh_name(s->specifiers[1]);
        if(!f||!b||!b->invisible||b->hidden||b->introduced_by_using||b->declared_in!=alloc_.api||
           !f->befriending||f->befriending->entity!=sh_.shared||f->befriending->next||
           f->member||f->owner!=alloc_.api||!f->templated||!f->type||!f->parameters||f->parameters->has_defaults||
           f->type->variadic||f->defined||f->body||f->default_arguments||f->nothrow||f->name!=sh_.factory->name||
           !sh_pack(f)||!sh_application(n,sh_.shared,HeadOf(f)->parameters[0]->name)||
           !sh_form(sh_.shared,HeadOf(f)->parameters[0]->type,n->last().location,9)||!sh_register(f))return false;
        return true;
    }
    const VariableEntity* sh_private(const ClassEntity* c,unsigned i,const DataMember* m,bool link=false) {
        const auto* d=c->templ->definition->members[i];
        const auto* s=d&&d->kind==DeclKind::Simple?static_cast<const SimpleDecl*>(d):nullptr;
        if(!s||s->attributes||s->decomposition||s->declarators.size!=1||!m||m->access!=Access::Private||
           m->packed||m->overlapping||m->bit_field||!m->variable||m->variable->kind!=EntityKind::Variable)return nullptr;
        const auto* v=static_cast<const VariableEntity*>(m->variable);
        const auto& x=s->declarators[0];const auto* b=x.declared;
        const auto* entry=v->name?graph_.names.find(c->scope,v->name):nullptr;
        if(!b||!entry||entry->value!=b||b->declared_in!=c->scope||b->kind!=BindingKind::Variable||
           b->entity!=v||b->access!=Access::Private||b->name!=v->name||!binding_identity(b)||
           v->owner!=c->scope||v->data_member!=m||v->is_mutable!=link||!v->member||v->constructor||v->is_static||
           v->is_thread_local||v->alignment_request||v->is_constexpr||!checked_type(v->type)||v->type->cv||
           !x.declarator||!expected_param_name(x.declarator->name,v->name)||v->member_initializer!=x.initializer||
           (link?x.initializer!=nullptr:!x.initializer||x.initializer->kind!=InitializerKind::Assign||
             !slot_nullptr(x.initializer->expression))||!sh_.members.insert(v).second)return nullptr;
        return v;
    }
    bool sh_adopt(const Decl* d) {
        if(!d||d->kind!=DeclKind::Class)return false;
        const auto& s=static_cast<const ClassDecl&>(*d).specifier;
        const auto* w=s.kind==DeclSpecKind::Class?s.class_specifier:nullptr;
        if(!w||w->key!=TokenKind::KW_STRUCT||!plain_name(w->name)||w->name->qualified()||
           !w->members.empty()||w->has_base_clause||w->attributes||w->final||w->pack)return false;
        const auto* a=graph_.names.find(sh_.shared->scope,w->name->last().identifier);
        const auto* b=a&&a->tag==a->type?a->tag:nullptr;
        const auto* c=b&&b->entity&&b->entity->kind==EntityKind::Class?static_cast<const ClassEntity*>(b->entity):nullptr;
        if(!c||b->access!=Access::Private||b->introduced_by_using||c->owner!=sh_.shared->scope||!c->templ||c->templ->role!=TemplateRole::Pattern||c->templ->pattern||c->templ->definition!=w||
           c->members||c->bases||c->user_declared_constructor||!c->empty||c->layout!=FactState::NotStarted||
           !same_type(c->type,sh_.owner[8]->type->params[2])||!sh_.members.insert(c).second)return false;
        sh_.adopt=c;return true;
    }
    static const Name* sh_first_ref(const FunctionEntity* f) {
        const auto* p=f->parameters->parameters[0];
        return p&&p->specifiers.size==2&&search_word(p->specifiers[0],TokenKind::KW_CONST)?sh_name(p->specifiers[1]):nullptr;
    }
    bool sh_fields() {
        const auto& m=sh_.shared->templ->definition->members;
        const auto& w=sh_.weak->templ->definition->members;
        const auto& s=sh_.self->templ->definition->members;
        if(!slot_public(m[12])||!slot_public(w[4])||!slot_public(s[10])||!s[5]||s[5]->kind!=DeclKind::Access||
           static_cast<const AccessDecl*>(s[5])->access!=TokenKind::KW_PROTECTED||
           !sh_guard(sh_.shared)||!sh_guard(sh_.weak)||!sh_friend_class(m[4],sh_.shared)||
           !sh_friend_class(m[5],sh_.weak)||!sh_friend_class(w[1],sh_.weak)||!sh_friend_class(s[1],sh_.shared)||
           !sh_friend_factory(m[6])||!sh_adopt(m[7]))return false;
        const auto* a=m[1]&&m[1]->kind==DeclKind::Alias?static_cast<const AliasDecl*>(m[1]):nullptr;
        if(!a||a->attributes||!a->name||!a->declared||a->declared->access!=Access::Private||
           a->declared->declared_in!=sh_.shared->scope||!same_type(a->declared->type,sc_.control->type))return false;
        for(unsigned i=0;i<2;++i) {
            const auto* c=i?sh_.weak:sh_.shared;
            const auto* element=alloc_member_alias(c,c->templ->definition->members[i?5:13]);
            const auto* v=sh_private(c,2,c->members);const auto* g=sh_private(c,3,c->last_member);
            if(!element||!same_type(element->declared->type,sh_parameter(c)->type)||!v||!g||
               !same_type(alloc_pointee(v->type),sh_parameter(c)->type)||
               !same_type(alloc_pointee(g->type),sc_.control->type)||
               (i&&(v->name!=sh_.view||g->name!=sh_.group)))return false;
            sh_.view=v->name;sh_.group=g->name;
        }
        const auto* weak=alloc_member_alias(sh_.shared,m[14]);
        const auto* n=weak?invocation_name(weak->type):nullptr;
        const auto* p=sh_parameter(sh_.shared);const auto* link=sh_private(sh_.self,0,sh_.self->members,true);
        if(!sh_application(n,sh_.weak,p->name)||!sh_type(weak->declared->type,sh_.weak,p->type)||
           !sh_form(sh_.weak,p->type,n->last().location,2)||!link||
           !sh_type(link->type,sh_.weak,sh_parameter(sh_.self)->type))return false;
        sh_.link=link->name;
        const auto* q=sh_.observer[9];
        const auto* named=sh_first_ref(q);const auto* u=HeadOf(q)->parameters[0];
        if(!sh_application(named,sh_.weak,u->name)||!sh_form(sh_.weak,u->type,named->last().location,3))return false;
        for(unsigned i=0;i<2;++i) {
            const auto* fn=sh_.base[i?14:12];const auto* cls=i?sh_.weak:sh_.shared;
            const auto* type=fn->type->element;
            if(s[i?14:12]->kind!=DeclKind::Function)return false;
            const auto* def=static_cast<const FunctionDecl*>(s[i?14:12]);
            const auto* r=def->specifiers.size==1?sh_name(def->specifiers[0]):nullptr;
            if(!r||!sh_type(type,cls,sh_parameter(sh_.self)->type,kConst)||
               !sh_form(cls,ClassOf(type)->templ->arguments[0],r->last().location,0))return false;
        }
        return true;
    }
    static const RequiresExpr* sh_requires(const Expr* e,unsigned parameters,unsigned terms) {
        if(!e||e->kind!=ExprKind::Requires)return nullptr;
        const auto* r=static_cast<const RequiresExpr*>(e);
        if(!e->facts||e->facts->flags!=kValueDependentUse||e->facts->entity||e->facts->conversion||
           e->facts->category!=ValueCategory::PRValue||r->pattern_parameters||!r->parameter_packs.empty()||
           bool(r->parameters)!=bool(parameters)||r->requirements.size!=terms||
           (parameters&&(r->parameters->ellipsis||r->parameters->has_defaults||r->parameters->parameters.size!=parameters)))
            return nullptr;
        for(const auto& q:r->requirements)
            if(q.kind!=RequirementKind::Simple||q.type||q.is_noexcept||q.return_constraint||!q.expression)return nullptr;
        return r;
    }
    static const Identifier* sh_requires_pointer(const RequiresExpr* e,unsigned i,const Identifier* p) {
        const auto* a=e?e->parameters->parameters[i]:nullptr;
        return a&&a->specifiers.size==1&&view_named(a->specifiers[0],p)&&!a->default_argument&&!a->explicit_object&&
            cast_reference_declarator(a->declarator,TokenKind::OP_STAR,false,false)&&a->declarator->name?
            a->declarator->name->last().identifier:nullptr;
    }
    static const FunctionalCastExpr* sh_construct(const Expr* e,unsigned size) {
        if(!e||e->facts||e->kind!=ExprKind::FunctionalCast)return nullptr;
        const auto* x=static_cast<const FunctionalCastExpr*>(e);
        return !x->compound_type&&!x->compound_static&&!x->compound_static_copy&&!x->compound_storage&&
            !x->braced&&!x->aggregate&&x->type.size==1&&sh_name(x->type[0])&&
            x->arguments.size==size?x:nullptr;
    }
    static const TryStmt* sh_catch(const Stmt* s,unsigned n) {
        if(!s||s->kind!=StmtKind::Try)return nullptr;
        const auto* q=static_cast<const TryStmt*>(s);
        if(q->handlers.size!=1||!search_block(q->body,n))return nullptr;
        const auto& h=q->handlers[0];const auto& x=h.exception;
        if(!x.ellipsis||x.declarator||x.declared||x.type||!x.specifiers.empty()||!search_block(h.body,2))return nullptr;
        const auto* end=h.body->items[1];
        return end&&end->kind==StmtKind::Throw&&!static_cast<const ValueStmt*>(end)->value?q:nullptr;
    }
    bool sh_raw() {
        const auto* f=sh_.owner[17];const auto* p=HeadOf(f)->parameters[0];
        const auto* both=expected_binary(up_requirement(f),TokenKind::OP_LAND);
        const auto* gate=both?expected_binary(both->left,TokenKind::OP_LAND):nullptr;
        const auto* object=gate?invoke_trait(gate->left,GnuTrait::IsObject,1):nullptr;
        if(!object||!expected_param_name(invocation_name(object->types[0]),p->name)||
           !sh_array_check(gate->right,f->template_parameters,p,f->definition_ordinal,true))return false;
        const auto* r=sh_requires(both->right,1,2);
        const auto* probe=sh_requires_pointer(r,0,p->name);
        if(!probe||!alloc_extent(r->requirements[0].expression,p->name)||
           r->requirements[1].expression->kind!=ExprKind::Delete)return false;
        const auto& del=static_cast<const DeleteExpr&>(*r->requirements[1].expression);
        if(del.global||del.array||!opt_id(del.operand,probe))return false;
        const auto* source=f->scope->bindings->name;
        const auto* attempt=sh_catch(f->body->body->items[0],2);
        if(!source||source==sh_.group||!same_type(alloc_pointee(f->type->params[0]),p->type)||
           !opt_id(sh_init(f,0,1,sh_.view),source)||!attempt||
           !opt_id(sh_delete(attempt->handlers[0].body->items[0]),source))return false;
        const auto& items=attempt->body->items;
        const auto* alloc=sh_new(sh_set(items[0],sh_.group),false);
        const auto* n=alloc?invocation_name(alloc->type):nullptr;
        const auto* bind=sh_call(slot_expression(items[1]),sh_.owner[9]->name,1);
        return n&&element_namespace(f->scope,n,sc_.control->owner,3,1,f->definition_ordinal)&&invoke_component(n->last(),1)&&
            invoke_tag(sh_.external,sc_.control->owner,n->last())&&selector_written_type_arg(n->last().arguments[0],p->name)&&
            sh_form(sh_.external,p->type,n->last().location,0)&&opt_id(alloc->initializer->arguments[0],source)&&
            bind&&opt_id(bind->arguments[0],source);
    }
    bool sh_arg(const FunctionEntity* f,const ClassEntity* c,bool moved) {
        const auto* arg=f->type->params[0];
        const auto* type=moved?(arg&&arg->kind==TypeKind::RValueReference?arg->element:nullptr):
            alloc_pointee(arg,true,true);
        return HeadOf(f)?sh_type(type,c,HeadOf(f)->parameters[0]->type):same_type(type,c->type);
    }
    bool sh_copy(const FunctionEntity* f,bool moved,bool alias,bool observer) {
        const auto* arg=f->scope->bindings;const auto* id=arg->name;
        const auto& q=f->body->body->items;
        if(!id||id==sh_.view||id==sh_.group||!sh_arg(f,observer&&f!=sh_.observer[7]?sh_.weak:sh_.shared,moved)||
           !opt_receiver(sh_init(f,1,2,sh_.group),sh_.group,id))return false;
        const auto* view=sh_init(f,0,2,sh_.view);
        if(alias) {
            if(!arg->next||!same_type(alloc_pointee(arg->next->type),sh_parameter(sh_.shared)->type)||
               !opt_id(view,arg->next->name))return false;
        }else if(!opt_receiver(view,sh_.view,id))return false;
        if(moved)return slot_nullptr(sh_set(q[0],sh_.view,id))&&slot_nullptr(sh_set(q[1],sh_.group,id));
        return observer?sh_conditional(q[0],sh_.group,SC::Observe):sh_call(slot_expression(q[0]),sh_.owner[10]->name)!=nullptr;
    }
    bool sh_conditional(const Stmt* s,const Identifier* object,SC::Role role) {
        const auto* i=search_if(s);const auto* call=i?alloc_call(slot_expression(i->then_branch),0):nullptr;
        return call&&opt_id(i->condition.expression,object)&&opt_id(sh_arrow(call->callee,sc_.fn[role]->name),object);
    }
    bool sh_constructs() {
        const auto* f=sh_.owner[8];const auto* arg=f->scope->bindings;
        if(!same_type(alloc_pointee(arg->type),sh_parameter(sh_.shared)->type)||
           !same_type(alloc_pointee(arg->next->type),sc_.control->type)||arg->next->next->name||
           !opt_id(sh_init(f,0,2,sh_.view),arg->name)||!opt_id(sh_init(f,1,2,sh_.group),arg->next->name)||
           !search_type(sh_.owner[16]->type->params[0],SearchType::Null)||sh_.owner[16]->scope->bindings->name||
           !sh_raw())return false;
        for(unsigned i=18;i<=23;++i)
            if(!sh_copy(sh_.owner[i],i==19||i>=22,i<20,false))return false;
        const auto* drop=sh_.owner[11];
        if(!IsVoid(drop->type->element)||!sh_call(slot_expression(sh_.owner[24]->body->body->items[0]),drop->name))return false;
        const auto* c=sh_local(drop,0,true,static_cast<const AliasDecl*>(sh_.shared->templ->definition->members[1])->name);
        const auto& q=drop->body->body->items;
        if(!c||!same_type(alloc_pointee(c->declared->type),sc_.control->type)||!opt_id(c->initializer->expression,sh_.group)||
           !slot_nullptr(sh_set(q[1],sh_.group))||!slot_nullptr(sh_set(q[2],sh_.view))||
           !sh_conditional(q[3],c->declared->name,SC::Release))return false;
        const auto* retain=sh_.owner[10];
        const auto* branch=search_if(retain->body->body->items[0]);
        const auto* trap=branch?alloc_call(slot_expression(branch->then_branch),0):nullptr;
        return IsVoid(retain->type->element)&&trap&&(sh_.trap=trap->callee)&&
            sh_lock_guard(branch->condition.expression,true);
    }
    bool sh_lock_guard(const Expr* e,bool negated) {
        const auto* both=expected_binary(e,TokenKind::OP_LAND);
        if(!both||!opt_id(both->left,sh_.group))return false;
        const auto* call=alloc_call(negated?slot_unary(both->right,TokenKind::OP_LNOT):both->right,0);
        return call&&opt_id(sh_arrow(opt_member(call->callee,sc_.fn[SC::Retain]->name),sc_.strong->name),sh_.group);
    }
    bool sh_swap_call(const FunctionEntity* f,bool observer,bool move,bool empty=false) {
        const auto& q=f->body->body->items;
        const auto* call=alloc_call(slot_expression(q[0]),1);
        if(!call||!view_keyword(slot_unary(call->arguments[0],TokenKind::OP_STAR),TokenKind::KW_THIS))return false;
        const auto* member=observer?sh_.observer[19]:sh_.owner[32];
        const auto* temp=sh_construct(opt_member(call->callee,member->name),empty?0:1);
        if(!temp||!view_named(temp->type[0],(observer?sh_.weak:sh_.shared)->name))return false;
        if(empty)return true;
        const auto* src=temp->arguments[0];
        return opt_id(move?opt_forwarded(f,src,true):src,f->scope->bindings->name);
    }
    bool sh_swap(const FunctionEntity* f,const ClassEntity* c,bool observer) {
        const auto* other=f->scope->bindings->name;
        const auto& q=f->body->body->items;
        if(!other||other==sh_.group||other==sh_.view||!IsVoid(f->type->element)||
           !same_type(alloc_pointee(f->type->params[0],true),c->type))return false;
        for(unsigned i=0;i<2;++i) {
            const auto* field=i?sh_.group:sh_.view;const auto* p=sh_parameter(c);
            const auto* tmp=sh_local(f,3*i,true,i?nullptr:p->name,i&&observer);
            if(!tmp||(!(i&&observer)&&!same_type(alloc_pointee(tmp->declared->type),i?sc_.control->type:p->type))||
               !opt_id(tmp->initializer->expression,field)||
               !opt_receiver(sh_set(q[3*i+1],field),field,other)||
               !opt_id(sh_set(q[3*i+2],field,other),tmp->declared->name))return false;
        }
        return true;
    }
    bool sh_count(const FunctionEntity* f) {
        const auto* e=inert_return(f->body->body->items[0]);
        if(!e||e->kind!=ExprKind::Conditional||e->facts||f->type->element->kind!=TypeKind::Fundamental||
           f->type->element->fundamental!=FundamentalType::LongInt||f->type->element->cv)return false;
        const auto& q=static_cast<const ConditionalExpr&>(*e);
        if(!opt_id(q.condition,sh_.group)||!expected_literal(q.else_expr,"0")||
           !q.then_expr||q.then_expr->kind!=ExprKind::Cast)return false;
        const auto& x=static_cast<const CastExpr&>(*q.then_expr);const auto* call=alloc_call(x.operand,0);
        return call&&x.cast==TokenKind::KW_STATIC_CAST&&x.type&&x.type->specifiers.size==1&&
            selector_empty_declarator(x.type->declarator)&&search_word(x.type->specifiers[0],TokenKind::KW_LONG)&&
            opt_id(sh_arrow(opt_member(call->callee,sc_.fn[SC::Read]->name),sc_.strong->name),sh_.group);
    }
    bool sh_assignments(bool observer) {
        const auto* c=observer?sh_.weak:sh_.shared;
        for(unsigned i=0;i<(observer?5u:4u);++i) {
            const auto* f=observer?sh_.observer[i+13]:sh_.owner[i+25];
            const bool moved=observer?(i==1||i==4):i>=2;
            if(!sh_arg(f,observer&&i==2?sh_.shared:c,moved)||
               !sh_swap_call(f,observer,moved)||!opt_return_this(f->body->body->items[1]))return false;
        }
        const auto* reset=observer?sh_.observer[18]:sh_.owner[30];
        const auto* swap=observer?sh_.observer[19]:sh_.owner[32];
        const auto* count=observer?sh_.observer[20]:sh_.owner[37];
        if(!IsVoid(reset->type->element)||!sh_swap(swap,c,observer)||!sh_count(count))return false;
        if(observer)return sh_swap_call(reset,true,false,true);
        const auto* assign=sh_.owner[29];
        const auto* assign_ptr=sh_.owner[31];
        const auto* p=HeadOf(assign_ptr)->parameters[0];const auto* r=sh_requires(up_requirement(assign_ptr),1,1);
        const auto* arg=sh_requires_pointer(r,0,p->name);
        const auto* init=r?sh_construct(r->requirements[0].expression,1):nullptr;
        return arg&&init&&view_named(init->type[0],c->name)&&opt_id(init->arguments[0],arg)&&
            !assign->scope->bindings->name&&search_type(assign->type->params[0],SearchType::Null)&&
            sh_call(slot_expression(assign->body->body->items[0]),reset->name)&&opt_return_this(assign->body->body->items[1])&&
            sh_call(slot_expression(reset->body->body->items[0]),sh_.owner[11]->name)&&
            assign_ptr->name==reset->name&&IsVoid(assign_ptr->type->element)&&
            same_type(alloc_pointee(assign_ptr->type->params[0]),p->type)&&sh_swap_call(assign_ptr,false,false);
    }
    bool sh_accessors() {
        const auto* p=sh_parameter(sh_.shared);
        for(unsigned i=33;i<=36;++i) {
            const auto* f=sh_.owner[i];const auto* body=inert_return(f->body->body->items[0]);
            const auto* type=f->type->element;
            if(i==36) {
                const auto* expr=expected_binary(body,TokenKind::OP_NE);
                if(!f->is_explicit||!opt_bool(type)||!expr||!opt_id(expr->left,sh_.view)||!slot_nullptr(expr->right))return false;
            }else if(i==34) {
                const auto* condition=invoke_trait(slot_unary(up_requirement(f),TokenKind::OP_LNOT),GnuTrait::IsVoid,1);
                if(!f->is_operator||f->operator_token!=TokenKind::OP_STAR||!condition||
                   !expected_param_name(invocation_name(condition->types[0]),p->name)||
                   !opt_id(slot_unary(body,TokenKind::OP_STAR),sh_.view)||
                   type->kind!=TypeKind::TemplateParameter||!type->entity||type->entity->kind!=EntityKind::TemplateParameter)
                    return false;
                const auto* result=static_cast<const TemplateParameterEntity*>(type->entity);
                if(shape_ref_input(result->expression,GnuTrait::AddLvalueReference,false)!=p->name)return false;
            }else if(!same_type(alloc_pointee(type),p->type)||!opt_id(body,sh_.view)||
                     (i==33?f->name!=sh_.get:!f->is_operator||f->operator_token!=TokenKind::OP_ARROW))return false;
        }
        return true;
    }
    bool sh_self() {
        return sh_methods()&&sh_external()&&sh_block()&&sh_fields()&&sh_constructs()&&
            sh_assignments(false)&&sh_assignments(true)&&sh_accessors()&&sh_weak()&&sh_bind()&&sh_acquire();
    }
    bool sh_weak() {
        const auto* w=sh_.observer;
        if(!sh_copy(w[7],false,false,true)||!sh_copy(w[8],false,false,true)||!sh_copy(w[10],true,false,true)||
           !sh_conditional(w[12]->body->body->items[0],sh_.group,SC::Unobserve))return false;
        // Adjust a converting weak view only through a live, held owner.
        const auto* f=w[9];const auto* source=f->scope->bindings->name;
        const auto& q=f->body->body->items;const auto* hold=sh_local(f,0,false,nullptr,true);
        if(!hold||!sh_arg(f,sh_.weak,false)||!opt_receiver(sh_init(f,0,1,sh_.group),sh_.group,source)||
           !sh_call(hold->initializer->expression,w[22]->name,0,source)||
           !sh_call(sh_set(q[1],sh_.view),sh_.get,0,hold->declared->name)||
           !sh_conditional(q[2],sh_.group,SC::Observe))return false;
        const auto* moved=w[11];const auto* id=moved->scope->bindings->name;
        if(!sh_arg(moved,sh_.weak,true)||!opt_id(sh_init(moved,0,1,sh_.weak->name),id)||
           !sh_call(slot_expression(moved->body->body->items[0]),w[18]->name,0,id))return false;
        const auto* check=expected_binary(inert_return(w[21]->body->body->items[0]),TokenKind::OP_EQ);
        if(!opt_bool(w[21]->type->element)||!check||!expected_literal(check->right,"0")||
           !sh_call(check->left,w[20]->name))return false;
        const auto& body=w[22]->body->body->items;
        const auto* guard=search_if(body[0]);const auto* empty=inert_return(body[1]);
        const auto* x=guard?sh_construct(inert_return(guard->then_branch),3):nullptr;
        const auto* p=sh_parameter(sh_.weak);
        return x&&sh_lock_guard(guard->condition.expression,false)&&sh_type(w[22]->type->element,sh_.shared,p->type)&&
            sh_application(sh_name(x->type[0]),sh_.shared,p->name)&&opt_id(x->arguments[0],sh_.view)&&
            opt_id(x->arguments[1],sh_.group)&&sh_adopt_token(x->arguments[2],p->name)&&
            empty&&empty->kind==ExprKind::BracedInit&&!empty->facts&&
            static_cast<const BracedInitList*>(empty)->elements.empty();
    }
    static const IfStmt* sh_constexpr(const Stmt* stmt) {
        if(!stmt||stmt->kind!=StmtKind::If)return nullptr;
        const auto* q=static_cast<const IfStmt*>(stmt);
        return q->is_constexpr&&!q->constexpr_value&&q->consteval_kind==IfStmt::Consteval::None&&
            !q->condition.declaration&&!q->else_branch&&search_block(q->then_branch,1)?q:nullptr;
    }
    bool sh_bind() {
        const auto* link=sh_.base[2];const auto* associate=sh_.base[3];const auto* bind=sh_.owner[9];
        if(!same_type(alloc_pointee(link->type->element,false,true),sh_.self->type)||
           !same_type(link->type->element,link->type->params[0])||
           !opt_id(inert_return(link->body->body->items[0]),link->scope->bindings->name)||
           !same_type(alloc_pointee(bind->type->params[0]),HeadOf(bind)->parameters[0]->type)||
           !IsVoid(bind->type->element)||!IsVoid(associate->type->element))return false;
        const auto* source=bind->scope->bindings->name;
        const auto* available=sh_constexpr(bind->body->body->items[0]);
        const auto* r=available?sh_requires(available->condition.expression,0,1):nullptr;
        const auto* test=r?sh_call(r->requirements[0].expression,link->name,1):nullptr;
        const auto* branch=test?search_if(search_block(available->then_branch,1)->items[0]):nullptr;
        if(!branch||!opt_id(test->arguments[0],source)||!opt_id(branch->condition.expression,source))return false;
        const auto* call=alloc_call(slot_expression(branch->then_branch),2);
        const auto* base=call?sh_call(sh_arrow(call->callee,associate->name),link->name,1):nullptr;
        if(!base||!opt_id(base->arguments[0],source)||!opt_id(call->arguments[1],source)||
           !view_keyword(slot_unary(call->arguments[0],TokenKind::OP_STAR),TokenKind::KW_THIS))return false;
        const auto* a=associate->scope->bindings;const auto* p=HeadOf(associate)->parameters;
        const auto& q=associate->body->body->items;
        const auto* raw=sh_local_alias(q[0]);const auto* n=raw?invocation_name(raw->type):nullptr;
        if(!n||!sh_type(alloc_pointee(a->type,true,true),sh_.shared,p[0]->type)||
           !same_type(alloc_pointee(a->next->type),p[1]->type)||
           !associate->definition_ordinal||!element_namespace(associate->scope,n,allocator_rt(),2,1,associate->definition_ordinal)||
           !invoke_component(n->last(),1)||!selector_written_type_arg(n->last().arguments[0],p[1]->name))return false;
        const auto* cv=graph_.names.find(allocator_rt(),n->last().identifier);
        const auto alias=transform_forward_aliases_.find(cv?cv->type:nullptr);
        if(alias==transform_forward_aliases_.end())return false;
        const auto cvop=cv_compositions_.find(alias->second);
        if(cvop==cv_compositions_.end()||cvop->second.ref_first||
           !transform_mask(cvop->second.inner,transform_volatile)||!transform_mask(cvop->second.outer,transform_const))
            return false;
        const auto* gate=sh_constexpr(q[1]);const auto* target=sh_parameter(sh_.self);
        const auto* set=gate?search_if(search_block(gate->then_branch,1)->items[0]):nullptr;
        if(!set||!up_converts(gate->condition.expression,raw->name,target->name,true)||
           !sh_call(set->condition.expression,sh_.observer[21]->name,0,sh_.link))return false;
        const auto* x=sh_construct(sh_set(set->then_branch,sh_.link),2);
        return x&&sh_application(sh_name(x->type[0]),sh_.shared,target->name)&&opt_id(x->arguments[0],a->name)&&
            opt_id(sh_cast(x->arguments[1],raw->name,true),a->next->name);
    }
    bool sh_acquire() {
        const auto* b=sh_.base;
        const auto* p=sh_parameter(sh_.self);
        const auto* f=b[4];const auto& q=f->body->body->items;
        const auto* hold=sh_local(f,0,false,nullptr,true);
        const auto* guard=search_if(q[1]);const auto* fail=guard?guard->then_branch:nullptr;
        if(!hold||!fail||fail->kind!=StmtKind::Throw||!sh_type(f->type->element,sh_.shared,p->type)||
           !sh_call(hold->initializer->expression,sh_.observer[22]->name,0,sh_.link)||
           !opt_id(slot_unary(guard->condition.expression,TokenKind::OP_LNOT),hold->declared->name)||
           !opt_id(inert_return(q[2]),hold->declared->name))return false;
        const auto* err=sh_construct(static_cast<const ValueStmt*>(fail)->value,0);
        const auto* n=err?sh_name(err->type[0]):nullptr;
        const auto* entry=plain_name(n)&&!n->qualified()?graph_.names.find(alloc_.api,n->last().identifier):nullptr;
        const auto* tag=entry&&entry->type==entry->tag?entry->tag:nullptr;
        if(!tag||tag->introduced_by_using||!tag->entity||tag->entity->kind!=EntityKind::Class||
           !interfaces_.contains(static_cast<const ClassEntity*>(tag->entity)))return false;
        const auto* ex=static_cast<const ClassEntity*>(tag->entity);
        if(ex->owner!=alloc_.api||ex->member_count||!ex->bases||ex->bases->next||ex->bases->is_virtual||
           ex->bases->access!=Access::Public||!ex->bases->base||ex->bases->base->kind!=EntityKind::Class||
           !interfaces_.contains(static_cast<const ClassEntity*>(ex->bases->base)))return false;
        for(unsigned i=7;i<=8;++i)
            if(!same_type(alloc_pointee(b[i]->type->params[0],true,true),sh_.self->type)||b[i]->scope->bindings->name)
                return false;
        if(!opt_return_this(b[8]->body->body->items[0]))return false;
        for(unsigned i=11;i<=14;++i) {
            const auto* e=inert_return(b[i]->body->body->items[0]);
            if(!sh_type(b[i]->type->element,i<13?sh_.shared:sh_.weak,p->type,i%2?0:kConst)||
               (i<13?!sh_call(e,f->name):!opt_id(e,sh_.link))||
               (i%2==0&&b[i]->name!=b[i-1]->name))return false;
        }
        return true;
    }
    bool sh_adopt_token(const Expr* e,const Identifier* p) {
        if(!e||e->kind!=ExprKind::FunctionalCast||e->facts)return false;
        const auto& x=static_cast<const FunctionalCastExpr&>(*e);
        const auto* n=x.type.size==1?sh_name(x.type[0]):nullptr;
        return n&&!n->global&&n->typename_keyword&&n->components.size==2&&
            invoke_component(n->components[0],1)&&n->components[0].identifier==sh_.shared->name&&
            selector_written_type_arg(n->components[0].arguments[0],p)&&invoke_component(n->last(),0)&&
            n->last().identifier==sh_.adopt->name&&!x.compound_type&&x.arguments.empty()&&
            !x.aggregate&&x.braced&&!x.braced->designators&&x.braced->elements.empty();
    }
    bool sh_make(const TemplateDecl& t) {
        const SharedMethodMode mode{Access::Public,true,false};
        const auto* f=up_method(&t,alloc_.api,1,2,false,false,false,false,false,false,false,false,&mode);
        if(!f||f!=sh_.factory||f->is_operator||!sh_pack(f)||f->body->body->items.size!=8)return false;
        const auto& q=f->body->body->items;
        const auto* p=HeadOf(f)->parameters[0];const auto* a=sh_local_alias(q[0]);
        const auto* n=a?invocation_name(a->type):nullptr;
        const auto* block=a?invocation_instance(a->declared->type,1):nullptr;
        if(!n||!f->definition_ordinal||!element_namespace(f->scope,n,sc_.control->owner,3,1,f->definition_ordinal)||!invoke_tag(sh_.block,sc_.control->owner,n->last())||
           !invoke_component(n->last(),1)||!block||block->templ->pattern!=sh_.block||
           !sh_form(sh_.block,block->templ->arguments[0],n->last().location,0))return false;
        const auto* unqualified=invocation_name(n->last().arguments[0].type);
        if(!unqualified||!unqualified->typename_keyword||unqualified->components.size!=4)return false;
        const auto& trait=unqualified->components[2];
        const auto* remove=alloc_tag(allocator_rt(),trait.identifier);
        auto prefix=*unqualified;prefix.typename_keyword=false;
        if(!prefix.dependent_qualifier)prefix.components.size=3;
        if(!element_namespace(f->scope,&prefix,allocator_rt(),2,prefix.components.size-2,f->definition_ordinal)||
           !remove||!transform_mask(remove,transform_const)||transform_member(remove)!=unqualified->last().identifier||
           !invoke_component(trait,1)||
           !selector_written_type_arg(trait.arguments[0],p->name)||
           !same_type(dependent_member_argument(block->templ->arguments[0],remove,unqualified->last().identifier),p->type))return false;
        SharedStorage storage;
        const auto* owned=sh_local(f,3,true,a->name);
        const auto* attempt=sh_catch(q[4],1);const auto* result=sh_local(f,5,false,nullptr,false,3);
        if(!owned||!attempt||!result||!sh_storage(f,1,a->declared->type,storage)||
           !same_type(alloc_pointee(owned->declared->type),a->declared->type)||
           !sh_type(result->declared->type,sh_.shared,p->type))return false;
        const auto* id=owned->declared->name;
        if(!sh_allocation(owned->initializer->expression,f,storage,0)||
           !sh_allocation(slot_expression(attempt->body->items[0]),f,storage,4,id)||
           !sh_allocation(slot_expression(attempt->handlers[0].body->items[0]),f,storage,1,id))return false;
        const auto& args=result->initializer->arguments;
        const auto* bind=sh_call(slot_expression(q[6]),sh_.owner[9]->name,1,result->declared->name);
        return opt_id(sh_arrow(args[0],sh_.object),id)&&opt_id(args[1],id)&&sh_adopt_token(args[2],p->name)&&
            bind&&opt_id(sh_arrow(bind->arguments[0],sh_.object),id)&&opt_id(inert_return(q[7]),result->declared->name);
    }
    bool sh_operator(const TemplateDecl& t) {
        const bool cast=sh_.next==SH::Cast||sh_.next==SH::MoveCast;
        const bool moved=sh_.next==SH::MoveCast;
        const bool both=sh_.next==SH::Equal;
        const SharedMethodMode mode{Access::Public,false,false};
        const auto* f=up_method(&t,alloc_.api,cast?1:2,cast||both?2:1,false,true,false,false,
                                cast||both,false,false,false,&mode);
        if(!f||f->type->function_cv||f->is_explicit||f->body->body->items.size!=1+unsigned(moved))return false;
        const auto* a=f->scope->bindings;
        const auto* p=HeadOf(f)->parameters;
        const auto& q=f->body->body->items;
        const auto* e=inert_return(q[moved]);
        if(cast) {
            const auto* r=sh_requires(up_requirement(f),1,1);
            const auto* arg=sh_requires_pointer(r,0,p[1]->name);
            if(!arg||!opt_id(sh_cast(r->requirements[0].expression,p[0]->name),arg)||
               f->is_operator||!sh_type(f->type->element,sh_.shared,p[0]->type))return false;
            const auto* u=up_param_class(f);
            if(!sh_application(u,sh_.shared,p[1]->name)||(moved&&a->type->kind!=TypeKind::RValueReference)||
               !sh_type(moved?a->type->element:alloc_pointee(a->type,true,true),sh_.shared,p[1]->type)||
               (!moved&&!sh_form(sh_.shared,p[1]->type,u->last().location,2)))return false;
            const auto* result=sh_construct(e,2);
            if(!result||!sh_application(sh_name(result->type[0]),sh_.shared,p[0]->name)||
               !opt_id(moved?opt_forwarded(f,result->arguments[0],true):result->arguments[0],a->name))return false;
            const auto* pointer=result->arguments[1];
            if(moved) {
                const auto* temp=sh_local(f,0,true,p[0]->name);
                if(!temp||!same_type(alloc_pointee(temp->declared->type),p[0]->type)||
                   !opt_id(pointer,temp->declared->name)||f->name!=sh_.cast)return false;
                pointer=temp->initializer->expression;
            }else sh_.cast=f->name;
            // The adjustment must happen before consuming the source.
            const auto* spec=sh_cast(pointer,p[0]->name);
            const auto* call=alloc_call(spec,0);
            const auto* accessor=call?static_cast<const MemberExpr*>(
                call->callee->kind==ExprKind::Member?call->callee:nullptr):nullptr;
            if(!accessor||accessor->op!=TokenKind::OP_DOT||!opt_id(accessor->base,a->name)||
               !plain_name(accessor->member)||accessor->member->qualified())return false;
            const auto* id=accessor->member->last().identifier;
            if(!id||(sh_.get&&sh_.get!=id))return false;
            sh_.get=id;
            return true;
        }
        if(!f->is_operator||f->operator_token!=TokenKind::OP_EQ||!opt_bool(f->type->element))return false;
        if(!both) {
            const bool reverse=sh_.next==SH::NullLeft;
            const auto* value=reverse?a->next:a;const auto* empty=reverse?a:a->next;
            return sh_type(alloc_pointee(value->type,true,true),sh_.shared,p[0]->type)&&
                search_type(empty->type,SearchType::Null)&&!empty->name&&opt_id(slot_unary(e,TokenKind::OP_LNOT),value->name);
        }
        const auto* r=sh_requires(up_requirement(f),2,1);
        const auto* cond=r?expected_binary(r->requirements[0].expression,TokenKind::OP_EQ):nullptr;
        const auto* op=expected_binary(e,TokenKind::OP_EQ);
        return cond&&op&&opt_id(cond->left,sh_requires_pointer(r,0,p[0]->name))&&
            opt_id(cond->right,sh_requires_pointer(r,1,p[1]->name))&&
            sh_type(alloc_pointee(a->type,true,true),sh_.shared,p[0]->type)&&
            sh_type(alloc_pointee(a->next->type,true,true),sh_.shared,p[1]->type)&&
            sh_call(op->left,sh_.get,0,a->name)&&sh_call(op->right,sh_.get,0,a->next->name);
    }
    bool sh_related(const Entity* e) const {
        if(!e)return false;
        if(sh_.members.contains(e))return true;
        const auto* owner=e->owner;
        if(!owner||owner->kind!=ScopeKind::Class||!owner->entity||owner->entity->kind!=EntityKind::Class)return false;
        const auto* c=static_cast<const ClassEntity*>(owner->entity);
        return sh_.members.contains(c)||(c->templ&&sh_.members.contains(c->templ->pattern));
    }
    bool sh_demand(const Entity* e) const {
        if(!e||sh_related(e))return true;
        if(e->kind==EntityKind::Function) {
            const auto* f=static_cast<const FunctionEntity*>(e);
            return sh_related(f->primary)||sh_related(PatternOf(f));
        }
        if(e->kind==EntityKind::Class) {
            const auto* c=static_cast<const ClassEntity*>(e);
            return c->templ&&sh_related(c->templ->pattern);
        }
        if(e->kind==EntityKind::Variable) {
            const auto* v=static_cast<const VariableEntity*>(e);
            return v->templ&&sh_related(v->templ->pattern);
        }
        return false;
    }
    bool sh_instance(const SpecializationKey& key,const Entity* e) {
        if(e->kind==EntityKind::Class) {
            const auto* c=static_cast<const ClassEntity*>(e);
            auto i=sh_.forms.find(c);
            if(i!=sh_.forms.end()) {
                const auto* f=c->templ;
                if(!f||i->second||f->arguments!=key.arguments||key.primary!=f->pattern||key.count!=1)return false;
                i->second=true;
                return true;
            }
        }
        return !sh_demand(key.primary)&&!sh_demand(e);
    }
    bool sh_complete() {
        if(!sh_.array&&!sh_.extra)return true;
        const auto* uses=analyzer_.native_function_uses();
        if(!uses||!sc_.trap||!opt_id(sh_.trap,sc_.trap->name)||sh_.next!=SH::Complete||
           sh_.functions.size()!=71||sh_.forms.size()!=15||sh_.guards.size()!=2||
           sh_.extra!=(up_.next==UP::Complete?3u:0u)||
           (sh_.extra&&(sh_.prior[0]!=sh_.shared||sh_.prior[1]!=sh_.weak||sh_.prior[2]!=sh_.self))||
           !NativeStrictTemplateAudit::dormant_constraints(analyzer_,budget_,sh_.members)||
           !NativeStrictTemplateAudit::dormant_conversion(analyzer_,budget_,sh_.conversion,
                sh_parameter(sh_.shared)->type,HeadOf(sh_.owner[17])->parameters[0]->type))return false;
        for(const auto& [c,seen]:sh_.forms)
            if(!step(UINT32_MAX)||!seen||!c||c->complete||c->scope||c->layout!=FactState::NotStarted)return false;
        for(const auto& u:*uses)
            if(!step(UINT32_MAX)||(u.caller&&sh_demand(u.caller))||sh_demand(u.target))return false;
        for(auto* f:analyzer_.explicit_instantiations())if(!step(UINT32_MAX)||sh_demand(f))return false;
        for(auto* c:analyzer_.explicit_class_instantiations())if(!step(UINT32_MAX)||sh_demand(c))return false;
        for(auto* v:analyzer_.demanded_variables())if(!step(UINT32_MAX)||sh_demand(v))return false;
        for(auto* f:sh_.functions)
            if(!step(UINT32_MAX)||!alloc_quiet(f)||definitions_.contains(f)||template_patterns_.contains(f))return false;
        const auto* constraints=analyzer_.native_constraint_uses();
        if(!constraints)return false;
        for(const auto& use:*constraints)
            if(!step(UINT32_MAX)||!use.predicate||sh_related(use.predicate)||(use.caller&&sh_demand(use.caller)))return false;
        unsigned requests=0;
        for(const auto& form:sh_.forms)requests+=1u+form.first->templ->dependent_repeats;
        if(requests!=53)return false;
        out_.lookup_identity_checks+=requests+sh_.conversion->head->alias_requests+sh_.functions.size();
        out_.dormant_shared_functions.assign(sh_.functions.begin(),sh_.functions.end());
        out_.dormant_shared_forms=sh_.forms.size();
        out_.dormant_shared_requests=requests;
        out_.dormant_shared_alias_requests=sh_.conversion->head->alias_requests;
        return true;
    }
