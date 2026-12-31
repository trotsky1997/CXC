// SPDX-License-Identifier: Apache-2.0
// Private to BorrowFacts. A storage identity is a pair of actual typed
// entity IDs (local object, optional immediate non-overlapping member).
// A transfer changes which block owns the allocation, not its elements.
    struct Container {
        const ClassEntity* type;
        const syntax::CompoundStmt* block;
        const char* kind;
        uint32_t origin;
        uint64_t size;
        bool ended=false;
        uint32_t temporary=0,materialization=kNoLocation;
    };
    std::unordered_map<uint64_t,Container> containers_;
    std::vector<uint64_t> holders_;
    size_t changes_=0;
    uint64_t key(const Entity* object,const Entity* field=nullptr) const {
        if(!id(object)||(field&&!id(field)))return 0;
        return (uint64_t(id(object))<<32)|id(field);
    }
    uint64_t path(const syntax::Expr* expr) const {
        if(!expr||!expr->facts)return 0;
        if(expr->kind==syntax::ExprKind::Id)return key(variable(expr));
        if(expr->kind!=syntax::ExprKind::Member)return 0;
        const auto& field=static_cast<const syntax::MemberExpr&>(*expr);
        const auto* base=variable(field.base);
        const auto* record=base&&base->type?ClassOf(base->type):nullptr;
        const auto* member=expr->facts->entity;
        if(field.op!=TokenKind::OP_DOT||!record||!member||member->kind!=EntityKind::Variable||
           member->owner!=record->scope||!static_cast<const VariableEntity*>(member)->member)return 0;
        return key(base,member);
    }
    static bool runtime(const Scope* scope) {
        return scope&&scope->kind==ScopeKind::Namespace&&named(scope->entity,"rt")&&
               scope->parent&&named(scope->parent->entity,"cx");
    }
    const char* container(const ClassEntity* cls) const {
        if(!cls||!cls->templ||cls->templ->role!=TemplateRole::Specialization||cls->templ->dependent||
           !cls->members||cls->members->next||cls->bases||!named(cls->members->variable,"storage_"))
            return nullptr;
        const auto* primary=cls->templ->pattern;
        if(!primary||!primary->owner||primary->owner->parent!=global_||
           !named(primary->owner->entity,"std")||!cls->members->variable->type)return nullptr;
        const auto* backing=ClassOf(cls->members->variable->type);
        if(!backing||!backing->owner)return nullptr;
        if(named(primary,"basic_string")&&cls->templ->argument_count==3&&
           named(backing,"owned_char_storage")&&runtime(backing->owner))return "basic_string";
        if(named(primary,"vector")&&cls->templ->argument_count==2&&named(backing,"owner")&&
           named(backing->owner->entity,"finite_vector_detail")&&runtime(backing->owner->parent)&&
           cls->templ->arguments&&cls->templ->arguments[0]->canonical->kind==TypeKind::Fundamental)
            return "vector";
        return nullptr;
    }
    static bool text_size(const syntax::Expr* expr,uint64_t& size) {
        if(!expr||expr->kind!=syntax::ExprKind::Literal)return false;
        if(!expr->facts||!expr->facts->type)return false;
        const auto* type=expr->facts->type->canonical;
        if(type->kind!=TypeKind::Array||type->bound>65536)return false;
        StringLiteralFacts facts{};
        std::vector<uint64_t> scratch;
        const auto text=ReadStringCodeUnits(static_cast<const syntax::LiteralExpr&>(*expr),scratch,&facts);
        if(!text||facts.suffix_length||facts.element!=FundamentalType::Char||text.size()!=type->bound)
            return false;
        size=0;
        while(size<text.size()&&text[size])++size;
        return size<text.size();
    }
    static const syntax::Expr* move_operand(const syntax::Expr* expr) {
        if(!expr||expr->kind!=syntax::ExprKind::Call||!expr->facts||
           !(expr->facts->flags&kDirectCall)||expr->facts->category!=ValueCategory::XValue)return nullptr;
        const auto* fn=function(expr->facts->entity);
        const auto& args=static_cast<const syntax::CallExpr*>(expr)->arguments;
        if(!fn||!fn->instantiated||!runtime(fn->owner)||!named(fn,"move")||args.size!=1||
           fn->type->canonical->element->kind!=TypeKind::RValueReference)return nullptr;
        return args[0];
    }
    static bool transfers_storage(const FunctionEntity* ctor,const ClassEntity* cls) {
        if(!ctor->scope||ctor->init_count!=1||!ctor->inits||!ctor->nothrow)return false;
        const auto& storage=ctor->inits[0];
        if(storage.member!=cls->members||!storage.constructor||
           storage.constructor->copy_kind!=CopyKind::MoveConstructor||
           !storage.mem_initializer||storage.mem_initializer->arguments.size!=1)return false;
        const auto* expr=move_operand(storage.mem_initializer->arguments[0]);
        if(!expr||expr->kind!=syntax::ExprKind::Member||!expr->facts||
           expr->facts->entity!=storage.member->variable)return false;
        const auto* base=static_cast<const syntax::MemberExpr*>(expr)->base;
        const auto* source=ctor->scope->bindings;
        return source&&source->kind==BindingKind::Parameter&&base&&base->facts&&base->facts->entity==source->entity;
    }
    bool change(uint64_t from,uint64_t to,const char* operation,uint32_t at,
                bool transfer=false,const char* invalidation=nullptr) {
        for(const auto& item:views_) {
            if(!item.second.active)continue;
            auto& loan=loans_[item.second.active-1];
            if(loan.holder!=from||loan.invalidation)continue;
            if(++changes_>2048)return unknown("observation-budget",at);
            loan.changes.push_back({operation,at,to});
            if(transfer) {
                loan.holder=to;
                loan.end=containers_.find(to)->second.block->items.closing_location;
            }
            loan.invalidation=invalidation;
        }
        return true;
    }
    bool establish(uint64_t k,const ClassEntity* cls,const char* kind,
                   const syntax::CompoundStmt& scope,uint32_t at) {
        if(!k||!scope.items.closing_location||containers_.size()>=256||
           !containers_.emplace(k,Container{cls,&scope,kind,at,0}).second)
            return unknown("untracked-storage",at);
        holders_.push_back(k);
        return true;
    }
    bool local_owner(const VariableEntity* object,const syntax::Initializer* init,
                     const syntax::CompoundStmt& scope,uint32_t at) {
        using namespace syntax;
        const auto* cls=ClassOf(object->type);
        const auto* ctor=object->constructor;
        if(!cls||!ctor||!ctor->constructor||ctor->owner!=cls->scope)return unknown("untracked-local",at);
        const auto* category=container(cls);
        if(!category) {
            // Only direct default-initialized fields. Do not conflate two
            // instances of the same record or infer aliases through unions.
            if(init||cls->key==TokenKind::KW_UNION||cls->bases||!cls->members||
               !ctor->implicit||!ctor->inits)return unknown("untracked-local",at);
            uint32_t i=0;
            for(const auto* field=cls->members;field;field=field->next,++i) {
                const auto* member=field->variable;
                if(!member||member->kind!=EntityKind::Variable||!member->type||field->overlapping||
                   static_cast<const VariableEntity*>(member)->member_initializer||i>=ctor->init_count||
                   ctor->inits[i].member!=field||!ctor->inits[i].constructor)
                    return unknown("untracked-field",at);
                const auto* type=ClassOf(member->type);
                const auto* tag=container(type);
                if(!tag||ctor->inits[i].constructor->owner!=type->scope)return unknown("untracked-field",at);
                if(!establish(key(object,member),type,tag,scope,at))return false;
            }
            return true;
        }
        const auto slot=key(object);
        if(!establish(slot,cls,category,scope,at))return false;
        auto& owner=containers_.find(slot)->second;
        if(!init)return true;
        auto* value=init->expression;
        const auto* list=value&&value->kind==ExprKind::BracedInit?static_cast<const BracedInitList*>(value):nullptr;
        Slice<Expr*> args=init->arguments;
        if(list)args=list->elements;
        else if(init->kind==InitializerKind::Assign&&value)args={&value,1};
        if(ctor->copy_kind==CopyKind::MoveConstructor||ctor->copy_kind==CopyKind::CopyConstructor) {
            if(args.size!=1)return unknown("untracked-transfer",at);
            const auto* operand=move_operand(args[0]);
            const auto src=path(operand?operand:args[0]);
            const auto previous=containers_.find(src);
            if(previous==containers_.end()||src==slot||previous->second.type!=cls||previous->second.ended)
                return unknown("untracked-transfer",at);
            owner.size=previous->second.size;
            if(ctor->copy_kind==CopyKind::CopyConstructor)
                return change(src,slot,"copy-construction",at);
            if(!operand||!transfers_storage(ctor,cls))return unknown("untracked-transfer",at);
            previous->second.size=0;
            return change(src,slot,"move-construction",at,true);
        }
        return initial_size(owner,ctor,args,list!=nullptr,init->kind==InitializerKind::Parenthesized,at);
    }
    bool initial_size(Container& owner,const FunctionEntity* ctor,syntax::Slice<syntax::Expr*> args,
                      bool list,bool parenthesized,uint32_t at) {
        using namespace syntax;
        if(std::string_view(owner.kind)=="basic_string"&&args.size==1&&text_size(args[0],owner.size))return true;
        if(std::string_view(owner.kind)=="vector"&&list) {
            for(const auto* element:args) {
                uint64_t n=0;
                if(!integer(element,n))return unknown("unknown-container-size",at);
            }
            owner.size=args.size;
            return true;
        }
        if(parenthesized&&(args.size==1||args.size==2)&&
           !ctor->templated&&ctor->type->canonical->param_count&&
           ctor->type->canonical->params[0]->kind==TypeKind::Fundamental&&integer(args[0],owner.size)&&
           (args.size==1||args[1]->kind==ExprKind::Literal))return true;
        return unknown("unknown-container-size",at);
    }
    // The view conversion does not extend this prvalue. A direct binding
    // to a local const reference does, provided there is no intervening
    // user conversion, pointer, returned reference or borrowed parameter.
    bool materialize(const syntax::Expr* expr,Container& result,uint32_t at) {
        using namespace syntax;
        if(!expr||expr->kind!=ExprKind::FunctionalCast||!expr->facts||!expr->facts->type||
           expr->facts->category!=ValueCategory::PRValue)return unknown("untracked-temporary",at);
        const auto* cls=ClassOf(expr->facts->type);
        const auto* ctor=function(expr->facts->entity);
        const auto* tag=container(cls);
        if(!tag||!ctor||!id(ctor)||!ctor->constructor||ctor->owner!=cls->scope||!cls->destructor||
           ctor->copy_kind==CopyKind::CopyConstructor||ctor->copy_kind==CopyKind::MoveConstructor)
            return unknown("untracked-temporary",at);
        const auto& cast=static_cast<const FunctionalCastExpr&>(*expr);
        result={cls,nullptr,tag,expr->location,0,false,id(ctor),expr->location};
        return initial_size(result,ctor,cast.braced?cast.braced->elements:cast.arguments,
                            cast.braced!=nullptr,!cast.braced,at);
    }
    bool extended_owner(const Entity* object,const syntax::Initializer* init,
                        const syntax::CompoundStmt& scope,uint32_t at) {
        const auto* ref=object->type->canonical;
        const auto* e=init&&init->kind==syntax::InitializerKind::Assign?init->expression:nullptr;
        const auto* c=e&&e->facts?e->facts->conversion:nullptr;
        if(ref->element->cv!=kConst||!c||c->form!=ConversionForm::Reference||
           c->constructor||c->argument||c->after||!c->target||c->target->canonical!=ref||
           !e->facts->type||ClassOf(ref->element)!=ClassOf(e->facts->type))
            return unknown("untracked-local",at);
        Container temp{};
        if(!materialize(e,temp,at))return false;
        const auto slot=key(object);
        if(!establish(slot,temp.type,temp.kind,scope,at))return false;
        auto& owner=containers_.find(slot)->second;
        owner.size=temp.size;
        owner.temporary=temp.temporary;
        owner.materialization=temp.materialization;
        return true;
    }
    bool temporary_data(const Entity* view,View& state,syntax::Slice<syntax::Expr*> args,uint32_t at) {
        using namespace syntax;
        const auto& call=static_cast<const CallExpr&>(*args[0]);
        auto* fn=call.facts?function(call.facts->entity):nullptr;
        if(!fn||!(call.facts->flags&kDirectCall)||!named(fn,"data")||!call.arguments.empty()||
           !call.callee||call.callee->kind!=ExprKind::Member)return unknown("untracked-storage",at);
        const auto& member=static_cast<const MemberExpr&>(*call.callee);
        Container temp{};
        if(!materialize(member.base,temp,at))return false;
        if(member.op!=TokenKind::OP_DOT||fn->owner!=temp.type->scope)return unknown("untracked-storage",at);
        return borrow_container(0,view,state,args,at,false,&temp);
    }
    uint64_t call_owner(const syntax::Expr* expr,std::string_view method) const {
        if(!expr||expr->kind!=syntax::ExprKind::Call||!expr->facts||!(expr->facts->flags&kDirectCall))return 0;
        const auto& call=static_cast<const syntax::CallExpr&>(*expr);
        const auto* fn=function(expr->facts->entity);
        if(!fn||!named(fn,method)||!call.callee||call.callee->kind!=syntax::ExprKind::Member||
           !call.arguments.empty())return 0;
        const auto& member=static_cast<const syntax::MemberExpr&>(*call.callee);
        const auto slot=path(member.base);
        const auto found=containers_.find(slot);
        if(!slot||found==containers_.end()||found->second.ended||
           fn->owner!=found->second.type->scope||member.op!=TokenKind::OP_DOT)return 0;
        return slot;
    }
    // The SDK string conversion and vector constructor each forward the
    // same owner's data() and size(). Verify the actual selected body or
    // delegating initializer before accepting an implicit whole-range view.
    bool whole_range(const Entity* view,View& state,const FunctionEntity* ctor,
                     const syntax::Expr* value,uint32_t at) {
        using namespace syntax;
        const auto slot=path(value);
        const auto source=containers_.find(slot);
        Container temp{};
        if(!slot&&value&&value->kind==ExprKind::FunctionalCast) {
            if(!materialize(value,temp,at))return false;
        } else if(source==containers_.end()||source->second.ended)return unknown("unsupported-view-construction",at);
        const auto* type=slot?source->second.type:temp.type;
        Slice<Expr*> args{};
        const Entity* parameter=nullptr;
        if(ctor&&ctor->owner==state.type->scope&&ctor->scope&&ctor->delegation&&
           stores_range(ctor->delegate,state.type)) {
            const auto* first=ctor->scope->bindings;
            if(!first||first->kind!=BindingKind::Parameter||!first->entity)
                return unknown("untracked-owner-conversion",at);
            parameter=first->entity;
            args=ctor->delegation->arguments;
        } else {
            const auto* conversion=value->facts?value->facts->conversion:nullptr;
            const auto* op=conversion?conversion->constructor:nullptr;
            if(!op||op->constructor||op->owner!=type->scope||!op->body||!op->body->body||
               op->body->body->items.size!=1||op->body->body->items[0]->kind!=StmtKind::Return||
               ClassOf(op->type->canonical->element)!=state.type)
                return unknown("untracked-owner-conversion",at);
            const auto* result=static_cast<const ValueStmt*>(op->body->body->items[0])->value;
            if(!result||result->kind!=ExprKind::FunctionalCast||!result->facts||
               !stores_range(function(result->facts->entity),state.type))
                return unknown("untracked-owner-conversion",at);
            args=static_cast<const FunctionalCastExpr*>(result)->arguments;
        }
        if(args.size!=2)return unknown("untracked-owner-conversion",at);
        for(unsigned i=0;i<2;++i) {
            const auto* expr=args[i];
            if(!expr||expr->kind!=ExprKind::Call||!expr->facts||!(expr->facts->flags&kDirectCall))
                return unknown("untracked-owner-conversion",at);
            const auto& call=static_cast<const CallExpr&>(*expr);
            const auto* accessor=function(expr->facts->entity);
            if(!accessor||accessor->owner!=type->scope||!named(accessor,i?"size":"data")||
               !call.arguments.empty())return unknown("untracked-owner-conversion",at);
            if(parameter) {
                const auto* base=call.callee&&call.callee->kind==ExprKind::Member?
                    static_cast<const MemberExpr*>(call.callee)->base:nullptr;
                if(!base||base->kind!=ExprKind::Id||!base->facts||base->facts->entity!=parameter)
                    return unknown("untracked-owner-conversion",at);
            } else if(!(expr->facts->flags&kImplicitThis))return unknown("untracked-owner-conversion",at);
        }
        return borrow_container(slot,view,state,args,at,true,slot?nullptr:&temp);
    }
    bool borrow_container(uint64_t slot,const Entity* view,View& state,syntax::Slice<syntax::Expr*> args,
                          uint32_t at,bool forwarded=false,const Container* temp=nullptr) {
        const auto& owner=temp?*temp:containers_.find(slot)->second;
        if(!args[0]||!args[0]->facts||!args[0]->facts->type)return unknown("untracked-storage",at);
        const auto* pointer=args[0]->facts->type->canonical;
        if(pointer->kind!=TypeKind::Pointer||pointer->element->unqualified->kind!=TypeKind::Fundamental)
            return unknown("untracked-storage",at);
        uint64_t n=owner.size;
        if(!forwarded&&(!slot||call_owner(args[1],"size")!=slot)&&!integer(args[1],n))
            return unknown("untracked-extent",args[1]->location);
        if(loans_.size()>=256)return unknown("observation-budget",at);
        loans_.push_back({id(current_),id(view),static_cast<uint32_t>(slot>>32),state.kind,nullptr,
                          owner.size,n,owner.origin,at,owner.block?owner.block->items.closing_location:kNoLocation});
        state.active=loans_.size();
        auto& loan=loans_.back();
        loan.holder=slot;
        loan.field=static_cast<uint32_t>(slot);
        loan.container=owner.kind;
        loan.temporary=owner.temporary;
        loan.materialization=owner.materialization;
        loan.element=pointer->element->unqualified;
        if(n>loan.bound){loan.issue="extent-exceeds-storage";loan.violation=args[1]->location;}
        return true;
    }
    bool assign_owner(const syntax::BinaryExpr& expr,uint64_t slot,const FunctionEntity* op) {
        auto& owner=containers_.find(slot)->second;
        if(!op||owner.ended||op->owner!=owner.type->scope)return unknown("untracked-assignment",expr.location);
        if(op->copy_kind==CopyKind::MoveAssignment||op->copy_kind==CopyKind::CopyAssignment) {
            const auto* operand=move_operand(expr.right);
            const auto src=path(operand?operand:expr.right);
            const auto previous=containers_.find(src);
            if(src==slot||previous==containers_.end()||previous->second.type!=owner.type||previous->second.ended)
                return unknown("untracked-transfer",expr.location);
            if(!change(slot,slot,"replace",expr.location,false,"read-after-possible-invalidation"))return false;
            owner.size=previous->second.size;
            if(op->copy_kind==CopyKind::CopyAssignment)
                return change(src,slot,"copy-assignment",expr.location);
            if(!operand||!op->nothrow)return unknown("untracked-transfer",expr.location);
            previous->second.size=0;
            return change(src,slot,"move-assignment",expr.location,true);
        }
        if(std::string_view(owner.kind)!="basic_string"||!text_size(expr.right,owner.size))
            return unknown("untracked-assignment",expr.location);
        return change(slot,slot,"assign",expr.location,false,"read-after-possible-invalidation");
    }
    bool owner_call(const syntax::CallExpr& expr,const FunctionEntity* target) {
        using namespace syntax;
        const auto* cast=move_operand(&expr);
        if(cast&&containers_.count(path(cast)))return true; // discarded cast, no consuming operation
        if(!expr.callee||expr.callee->kind!=ExprKind::Member)return unknown("untracked-effect",expr.location);
        const auto& member=static_cast<const MemberExpr&>(*expr.callee);
        const auto slot=path(member.base);
        const auto found=containers_.find(slot);
        if(!slot||found==containers_.end()||found->second.ended||target->owner!=found->second.type->scope)
            return unknown("untracked-effect",expr.location);
        auto& owner=found->second;
        if(named(target,"clear")&&expr.arguments.empty()) {
            owner.size=0;
            return change(slot,slot,"clear",expr.location,false,"read-after-clear");
        }
        if(expr.arguments.size!=1)return unknown("untracked-effect",expr.location);
        uint64_t value=0;
        if(!integer(expr.arguments[0],value))return unknown("untracked-effect",expr.location);
        if(named(target,"reserve")) {
            if(value<=owner.size)return true;
            return change(slot,slot,"reserve",expr.location,false,"read-after-possible-invalidation");
        }
        if(named(target,"push_back")) {
            ++owner.size;
            return change(slot,slot,"push_back",expr.location,false,"read-after-possible-invalidation");
        }
        return unknown("untracked-effect",expr.location);
    }
