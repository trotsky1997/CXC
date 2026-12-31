// SPDX-License-Identifier: Apache-2.0
// Typed adapter cases only; actual proof kernels have independent controls.
#include "gpu_compile/native_formal_proof.hpp"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
namespace formal=cxc::formal;
namespace {
struct Fixture {
    NativeProgramCallerAbiSeal seal;
    NativeProgramSelectedAbiObservation selected;
    NativeProgramPhysicalAbiObservation physical;
    Fixture(){
        seal.formal_attempted=true;seal.error=nullptr;seal.caller=4;seal.control.error=nullptr;
        selected.error=nullptr;selected.caller=4;
        physical.error.clear();physical.control.error=nullptr;
        seal.provider_machine.error=nullptr;physical.provider_machine.error=nullptr;
        seal.layout.error=nullptr;physical.layout_elf.error.clear();physical.layout_elf.image_reused=true;
        seal.scoped_lifetime.error=nullptr;seal.scoped_lifetime.caller=4;
        physical.target_abi.error=nullptr;physical.target_abi.caller=4;
    }
    NativeFormalProofObservation run(){return observe_native_formal_proof(seal,selected,physical);}
};
void pending(const NativeFormalProofObservation& r) {
    assert(!r.final_admission);
    for(unsigned j=9;j<r.obligations.size();++j)
        assert(r.obligations[j].state==formal::State::pending&&!r.obligations[j].reason.empty());
}
template<class Mutation>void refuse(unsigned failed,Mutation m) {
    Fixture f;m(f);auto r=f.run();pending(r);assert(r.status==formal::Status::refused);
    for(unsigned j=0;j<failed;++j)assert(r.obligations[j].state==formal::State::observed);
    assert(r.obligations[failed].state==formal::State::refused&&!r.obligations[failed].reason.empty());
    for(unsigned j=failed+1;j<9;++j)assert(r.obligations[j].state==formal::State::not_run);
}
}
int main(){
    Fixture f;auto r=f.run();pending(r);assert(r.status==formal::Status::observed);
    for(unsigned j=0;j<9;++j)assert(r.obligations[j].state==formal::State::observed&&r.obligations[j].reason.empty());
    NativeProgramCallerAbiSeal seal;NativeProgramSelectedAbiObservation selected;NativeProgramPhysicalAbiObservation physical;
    auto absent=observe_native_formal_proof(seal,selected,physical);pending(absent);
    assert(absent.status==formal::Status::not_applicable);
    for(unsigned j=0;j<9;++j)assert(absent.obligations[j].state==formal::State::not_run);
    refuse(0,[](auto& f){f.seal.formal_attempted=false;});
    refuse(1,[](auto& f){f.seal.error="actual failed ABI";});
    refuse(1,[](auto& f){f.seal.caller=lowir::kNoId;});
    refuse(2,[](auto& f){f.selected.error="actual selection refusal";});
    refuse(2,[](auto& f){f.selected.caller=5;});
    refuse(3,[](auto& f){f.physical.error="actual decoder refusal";});
    refuse(4,[](auto& f){f.seal.control.error="actual scalar seal refusal";});
    refuse(4,[](auto& f){f.physical.control.error="actual scalar path refusal";});
    // Rich counters alone cannot authorize a predicate whose real result refused.
    refuse(4,[](auto& f){f.physical.control.hypotheses=1024;f.physical.control.error="actual refusal";});
    refuse(5,[](auto& f){f.seal.provider_machine.error="actual source closure refusal";});
    refuse(5,[](auto& f){f.physical.provider_machine.error="actual machine provider refusal";});
    refuse(6,[](auto& f){f.seal.layout.error="actual source data refusal";});
    refuse(6,[](auto& f){f.physical.layout_elf.error="actual decoded ELF refusal";});
    refuse(6,[](auto& f){f.physical.layout_elf.image_reused=false;});
    refuse(7,[](auto& f){f.seal.scoped_lifetime={};});
    refuse(7,[](auto& f){f.seal.scoped_lifetime.error="actual active-init refusal";});
    refuse(7,[](auto& f){f.seal.scoped_lifetime.caller=5;});
    refuse(7,[](auto& f){f.seal.scoped_lifetime.caller=lowir::kNoId;});
    Fixture invalid_identity;invalid_identity.seal.scoped_lifetime.caller=lowir::kNoId;
    assert(invalid_identity.run().obligations[7].reason=="scoped-lifetime-caller-identity");
    refuse(8,[](auto& f){f.physical.target_abi={};});
    refuse(8,[](auto& f){f.physical.target_abi.error="actual target ABI refusal";});
    refuse(8,[](auto& f){f.physical.target_abi.caller=5;});
    refuse(8,[](auto& f){f.physical.target_abi.caller=lowir::kNoId;});
    assert(formal::name(formal::Status::observed)=="observed");
    assert(formal::name(formal::Status::refused)=="refused");
    assert(formal::name(formal::Status::not_applicable)=="not-applicable");
    assert(formal::name(formal::State::not_run)=="not-run");
    assert(formal::name(formal::State::pending)=="pending");
    std::cout<<"native formal typed outcomes 2 shapes + 22 refusals\n";
}
