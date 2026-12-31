// SPDX-License-Identifier: Apache-2.0
#include "sema/native_expected_constraint_observations.h"
#include "sema/entity_records.h"
#include "syntax/ast_declarations.h"

using namespace sema;
namespace {
// Actual object identities, valid distinct local storage; no fabricated
// pointer values, deref-based equality, or reconstructed proof.
ClassEntity owners[3]{};
syntax::ClassSpecifier patterns[3]{};
syntax::Decl decls[3]{};
VariableEntity members[3]{};
Type types[3]{};

ExpectedPrimaryConstraintObservation expected() {
    ExpectedPrimaryConstraintObservation x;
    x.owner=&owners[0];x.alternative=&owners[1];x.pattern=&patterns[0];x.copy=&patterns[1];
    x.original=&decls[0];x.concrete=&decls[1];x.selected=&members[0];
    x.argument=&types[0];x.result=&types[1];x.bits=1;x.new_demands=2;
    x.demand_begin=7;x.complete_suffix=true;x.suffix.push_back(&members[0]);x.suffix.push_back(&members[1]);
    return x;
}
UnexpectedConstraintObservation unexpected() {
    UnexpectedConstraintObservation x;
    x.owner=&owners[0];x.alternative=&owners[1];x.pattern=&patterns[0];x.copy=&patterns[1];
    x.original=&decls[0];x.concrete=&decls[1];x.selected=&members[0];
    x.argument=&types[0];x.result=&types[1];x.bits=1;x.new_demands=2;x.complete_suffix=true;
    x.suffix.push_back(&members[0]);x.suffix.push_back(&members[1]);
    return x;
}
}
int main() {
    types[0].canonical=&types[0];types[1].canonical=&types[1];types[2].canonical=&types[0];
    const auto base=expected();auto x=expected();
    if(!(base==x)||!(x==base)||base.selected_index()!=0)return 1;
#define CHANGE(F,V,N) x=expected();x.F=V;if(base==x||x==base)return N
    CHANGE(owner,&owners[2],2);
    CHANGE(pattern,&patterns[2],3);
    CHANGE(copy,&patterns[2],4);
    CHANGE(original,&decls[2],5);
    CHANGE(concrete,&decls[2],6);
    CHANGE(alternative,&owners[2],7);
    CHANGE(selected,&members[2],8);
    CHANGE(argument,&types[2],9);
    CHANGE(result,&types[2],10);
    CHANGE(bits,2,11);
    CHANGE(new_demands,3,12);
    CHANGE(prior_demands,1,13);
    CHANGE(demand_begin,8,14);
    CHANGE(consumed,1,15);
    CHANGE(consumed_member,&members[0],16);
    CHANGE(ordinal,1,17);
    CHANGE(prior_storage_read,true,18);
    CHANGE(complete_suffix,false,19);
#undef CHANGE
    x=expected();x.suffix[1]=&members[2];if(base==x||x==base)return 20;
    x=expected();x.suffix[0]=&members[1];x.suffix[1]=&members[0];if(base==x||x==base||x.selected_index()!=1)return 21;
    x=expected();x.suffix.push_back(&members[2]);if(base==x||x==base)return 22;
    x=expected();x.suffix[1]=&members[0];if(base==x||x.selected_index()!=x.suffix.size())return 23;
    std::vector<const VariableEntity*> empty1,empty2;
    if(!same_expected_constraint_suffix(empty1,empty2)||same_expected_constraint_suffix(base.suffix,empty1))return 24;
    ExpectedPrimaryConstraintObservations seen;
    x=expected();x.argument=&types[2];seen.remember(std::move(x));
    if(!seen.has_site(&decls[1])||!seen.find(&decls[1])||seen.rows().size()!=1||
        seen.find(&decls[1])->argument!=&types[0])return 25;
    seen.remember(expected());
    if(!seen.find(&decls[1])||seen.rows().size()!=1)return 26;
    x=expected();x.suffix[0]=&members[1];x.suffix[1]=&members[0];seen.remember(std::move(x));
    if(seen.find(&decls[1])||seen.rows().size()!=1||seen.rows()[0].owner)return 27;
    seen.remember(expected());if(seen.find(&decls[1])||seen.rows().size()!=1)return 28;
    UnexpectedConstraintObservations u;
    auto y=unexpected();y.argument=&types[2];u.remember(std::move(y));u.remember(unexpected());
    if(!u.has_site(&owners[0])||u.rows().size()!=1||u.rows()[0].owner!=&owners[0]||u.rows()[0].argument!=&types[0])return 29;
    y=unexpected();y.suffix[0]=&members[1];y.suffix[1]=&members[0];u.remember(std::move(y));
    if(u.rows().size()!=1||u.rows()[0].owner)return 30;
    u.remember(unexpected());if(u.rows().size()!=1||u.rows()[0].owner)return 31;
    return 42;
}
