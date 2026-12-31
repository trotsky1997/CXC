// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <vector>
#include <utility>
#include "sema/semantic_types.h"
#include "support/pointer_map.h"

namespace syntax { struct Decl; struct ClassSpecifier; }
namespace sema {
struct ClassEntity;
struct VariableEntity;

// Actual historical constraint suffix order and identity, not a generic
// container comparison or pointee comparison.
inline bool same_expected_constraint_suffix(const std::vector<const VariableEntity*>& a,
                                            const std::vector<const VariableEntity*>& b) {
    if(a.size()!=b.size())return false;
    for(size_t i=0;i<a.size();++i)if(a[i]!=b[i])return false;
    return true;
}

// Sparse origin observation retains the actual raw suffix independently
// from any exactly consumed selected member. The before-index correlates
// only a still-retained, unconsumed prior identity.
struct ExpectedPrimaryConstraintObservation {
    const ClassEntity* owner=nullptr;
    const syntax::ClassSpecifier* pattern=nullptr;
    const syntax::ClassSpecifier* copy=nullptr;
    const syntax::Decl* original=nullptr;
    const syntax::Decl* concrete=nullptr;
    const ClassEntity* alternative=nullptr;
    const VariableEntity* selected=nullptr;
    const Type* argument=nullptr;
    const Type* result=nullptr;
    uint64_t bits=0,new_demands=0,prior_demands=0,demand_begin=0,consumed=0;
    const VariableEntity* consumed_member=nullptr;
    uint8_t ordinal=0;
    bool prior_storage_read=false,complete_suffix=false;
    std::vector<const VariableEntity*> suffix;
    // Return the exact relative index only when the raw bounded suffix
    // has precisely one selected identity and no earlier storage demand.
    size_t selected_index() const {
        if(!selected||!complete_suffix||new_demands!=suffix.size()||suffix.size()>4||
           prior_demands||prior_storage_read)return suffix.size();
        size_t index=suffix.size();
        for(size_t i=0;i<suffix.size();++i)if(suffix[i]==selected) {
            if(index!=suffix.size())return suffix.size();
            index=i;
        }
        return index;
    }
    bool operator==(const ExpectedPrimaryConstraintObservation& x)const {
        return owner==x.owner&&pattern==x.pattern&&copy==x.copy&&original==x.original&&
            concrete==x.concrete&&alternative==x.alternative&&selected==x.selected&&
            argument==x.argument&&result==x.result&&bits==x.bits&&new_demands==x.new_demands&&
            prior_demands==x.prior_demands&&demand_begin==x.demand_begin&&consumed==x.consumed&&
            consumed_member==x.consumed_member&&ordinal==x.ordinal&&prior_storage_read==x.prior_storage_read&&
            complete_suffix==x.complete_suffix&&same_expected_constraint_suffix(suffix,x.suffix);
    }
};
struct ExpectedPrimaryConstraintObservations {
    bool has_site(const syntax::Decl* site)const{return sites.find(site)!=PointerMap::kMissing;}
    void remember(ExpectedPrimaryConstraintObservation x) {
        if(!x.owner||!x.pattern||!x.copy||x.pattern==x.copy||!x.original||!x.concrete||
           x.original==x.concrete||!x.alternative||!x.selected||!x.argument||!x.result||
           !x.argument->canonical||!x.result->canonical||x.bits!=1||x.ordinal>1||x.suffix.size()>4||
           (x.complete_suffix?x.new_demands!=x.suffix.size():x.new_demands<=4)||
           x.consumed>1||(x.consumed?(x.consumed_member!=x.selected||x.selected_index()==x.suffix.size()):
               x.consumed_member!=nullptr))return;
        x.argument=x.argument->canonical;x.result=x.result->canonical;
        const auto i=sites.find(x.concrete);
        if(i!=PointerMap::kMissing) {
            auto& old=observed[i];if(!(old==x))old={};return;
        }
        if(observed.size()>=PointerMap::kMissing)return;
        sites.set(x.concrete,static_cast<uint32_t>(observed.size()));observed.push_back(std::move(x));
    }
    const ExpectedPrimaryConstraintObservation* find(const syntax::Decl* site)const {
        const auto i=sites.find(site);return i==PointerMap::kMissing||!observed[i].owner?nullptr:&observed[i];
    }
    const std::vector<ExpectedPrimaryConstraintObservation>& rows()const{return observed;}
private:
    PointerMap sites;
    std::vector<ExpectedPrimaryConstraintObservation> observed;
};

// Sparse diagnostic-only observation of the actual selected concrete
// unexpected class's Boolean constraint; retain raw suffix and any exact
// locally consumed selected member separately.
struct UnexpectedConstraintObservation {
    const ClassEntity* owner=nullptr;
    const syntax::ClassSpecifier* pattern=nullptr;
    const syntax::ClassSpecifier* copy=nullptr;
    const syntax::Decl* original=nullptr;
    const syntax::Decl* concrete=nullptr;
    const ClassEntity* alternative=nullptr;
    const VariableEntity* selected=nullptr;
    const Type* argument=nullptr;
    const Type* result=nullptr;
    uint64_t bits=0,new_demands=0,prior_demands=0,consumed=0;
    const VariableEntity* consumed_member=nullptr;
    const syntax::Decl* prior_expected_primary=nullptr;
    bool prior_storage_read=false;
    bool complete_suffix=false;
    // Obstruction observer only; preserve exact bounded suffix identities.
    std::vector<const VariableEntity*> suffix;
};
struct UnexpectedConstraintObservations {
    bool has_site(const ClassEntity* owner) const{return sites.find(owner)!=PointerMap::kMissing;}
    void remember(UnexpectedConstraintObservation x) {
        if(!x.owner||!x.pattern||!x.copy||x.pattern==x.copy||!x.original||!x.concrete||
           x.original==x.concrete||!x.alternative||!x.selected||!x.argument||!x.result||
           !x.argument->canonical||!x.result->canonical||x.bits!=1||x.suffix.size()>4||
           (x.complete_suffix?x.new_demands!=x.suffix.size():x.new_demands<=4)||
           x.consumed>1||bool(x.consumed_member)!=bool(x.consumed)||
           (x.prior_expected_primary&&(x.prior_demands!=1||x.new_demands||x.prior_storage_read))||
           (x.consumed&&(!x.complete_suffix||x.new_demands!=1||x.suffix[0]!=x.selected||
                         x.consumed_member!=x.selected||x.prior_demands||x.prior_storage_read)))return;
        x.argument=x.argument->canonical;x.result=x.result->canonical;
        const auto i=sites.find(x.owner);
        if(i!=PointerMap::kMissing) {
            auto& old=observed[i];
            if(old.owner!=x.owner||old.pattern!=x.pattern||old.copy!=x.copy||
               old.original!=x.original||old.concrete!=x.concrete||old.alternative!=x.alternative||
               old.selected!=x.selected||old.argument!=x.argument||old.result!=x.result||
               old.bits!=x.bits||old.new_demands!=x.new_demands||old.prior_demands!=x.prior_demands||
               old.consumed!=x.consumed||old.consumed_member!=x.consumed_member||
               old.prior_expected_primary!=x.prior_expected_primary||
               old.prior_storage_read!=x.prior_storage_read||old.complete_suffix!=x.complete_suffix||
               !same_expected_constraint_suffix(old.suffix,x.suffix))old={};
            return;
        }
        if(observed.size()>=PointerMap::kMissing)return;
        sites.set(x.owner,static_cast<uint32_t>(observed.size()));observed.push_back(std::move(x));
    }
    const std::vector<UnexpectedConstraintObservation>& rows()const{return observed;}
private:
    PointerMap sites;
    std::vector<UnexpectedConstraintObservation> observed;
};

} // namespace sema
