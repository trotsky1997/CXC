// SPDX-License-Identifier: Apache-2.0
// The ordinary analyzer can cache a layout before the Strict declaration
// walk. Inspect the exact LP64 graph, never request another layout or
// enroll an exception class as an object in the Strict value domain.
    struct MessageLayouts {
        const ClassEntity* storage=nullptr;
        const ClassEntity* parents[2]{};
        const ClassEntity* leaf=nullptr;
        unsigned count=0;
        bool queried[2]{};
    } layouts_;
    static bool cached_layout(const ClassEntity* c,unsigned bytes) {
        return c->layout==FactState::Done&&c->size==bytes&&c->nvsize==bytes&&
            c->alignment==8&&!c->contains_empty&&!c->contains_volatile&&!c->contains_volatile_or_union;
    }
    bool message_layout(const ClassEntity* c,const Record* base,unsigned members) {
        auto& g=layouts_;
        // field() already bound the sole private member to its declaration
        // and its exact opaque pointee or checked owner. Offsets are in bits.
        const auto* m=c->members;
        if(!m||m->width||m->unit_offset||m->unit_bytes||m->unit_split||m->unit_shared||
           !m->variable||m->variable->kind!=EntityKind::Variable)return false;
        const auto* t=static_cast<const VariableEntity*>(m->variable)->type;
        if(!t||!s.checked_type(t)||t->target!=target_model::Target::Linux)return false;
        if(!base) {
            if(members!=8||g.storage||!cached_layout(c,8)||m->offset||t->kind!=TypeKind::Pointer||
               !s.inert_opaque_classes_.contains(ClassOf(t->element)))return false;
            g.storage=c;
        }else {
            if(members!=9||g.count==2||!g.storage||deletion_root_!=base->type||
               !c->bases||c->bases->offset||!cached_layout(c,16)||m->offset!=64||
               ClassOf(t)!=g.storage||!s.same_type(t,g.storage->type))return false;
            g.parents[g.count++]=c;
        }
        return true;
    }
    bool complete_message_layouts() const {
        const auto& g=layouts_;
        if(!g.storage)return true;
        if(!adapters_.closed||!g.count)return false;
        const auto* logic=adapter_record(A::Logic);
        const auto* runtime=adapter_record(A::Runtime);
        if(!logic||!runtime||logic==runtime)return false;
        for(const auto* r:{logic,runtime}) {
            const auto* c=r->type;
            if(!c->members||!c->members->variable||!c->bases||c->bases->base!=deletion_root_||
               c->members->variable->kind!=EntityKind::Variable||
               ClassOf(static_cast<const VariableEntity*>(c->members->variable)->type)!=g.storage)return false;
        }
        // Every cached parent needs its own witness. A checked sibling or
        // an unrelated implicit destructor cannot cover another demand.
        for(unsigned i=0;i<g.count;++i) {
            if(g.parents[i]!=logic->type&&g.parents[i]!=runtime->type)return false;
            if(!g.queried[i]&&!(g.parents[i]==logic->type&&g.leaf))return false;
        }
        return true;
    }
public:
    // Only type-form sizeof or alignof of a directly named parent in
    // a global ABI assertion. The existing assertion checker separately
    // proves each constant, conversion, comparison and conjunction.
    bool message_layout_term(const Scope* owner,const TypeId* id,bool align,uint64_t value) {
        if(!layouts_.count||owner!=s.graph_.global||!id||id->declarator||id->specifiers.size!=1||
           id->specifiers[0].kind!=DeclSpecKind::Name)return false;
        const auto* n=id->specifiers[0].name;
        if(!s.plain_name(n)||n->global||n->typename_keyword||n->components.size!=2)return false;
        const auto* ns=s.invoke_namespace(owner,n->components[0]);
        if(!ns||!s.isolated_at(ns,0))return false;
        const auto* slot=s.graph_.names.find(ns,n->last().identifier);
        const auto* b=slot&&slot->type==slot->tag&&!slot->value?slot->type:nullptr;
        if(!b||b->kind!=BindingKind::Type||b->declared_in!=ns||b->introduced_by_using||b->aligned_alias||
           b->hidden||b->invisible||!s.binding_identity(b))return false;
        for(unsigned i=0;i<layouts_.count;++i) {
            const auto* c=layouts_.parents[i];
            if(b->entity!=c)continue;
            if(c->owner!=ns||b->name!=c->name||!s.same_type(b->type,c->type)||value!=(align?c->alignment:c->size))return false;
            layouts_.queried[i]=true;
            ++s.out_.lookup_identity_checks;
            return true;
        }
        return false;
    }
private:
