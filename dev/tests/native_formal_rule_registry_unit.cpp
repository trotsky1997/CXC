// SPDX-License-Identifier: Apache-2.0
#include "formal/native_rule_registry.hpp"
#include "gpu_compile/native_formal_proof.hpp"
#include <cassert>
#include <iostream>
using namespace cxc::formal;
using namespace cxc::gpu_compile;
template<class M>void reject(M mutate){
    auto r=native_expected_rule_registry;mutate(r);assert(!valid_native_rule_registry(r));
}
int main(){
    const auto& r=native_expected_rule_registry;
    assert(valid_native_rule_registry(r)&&r.size()==10&&native_rule_registry_revision==5);
    const Mask expected[]={0,1,2,4,10,29,32,17,108,496};
    NativeFormalProofObservation status;
    for(unsigned i=0;i<r.size();++i){
        assert(unsigned(r[i].id)==i&&r[i].prerequisites==expected[i]);
        assert(rule_id(r[i].id)==status.obligations[i].id);
        assert(r[i].implementation==(i<9?RuleImplementation::active:RuleImplementation::pending));
        assert(status.obligations[i].state==(i<9?State::not_run:State::pending));
    }
    assert(!status.final_admission&&status.status==Status::not_applicable);
    assert(diagnostic_categories[0].code=="CXN0001"&&diagnostic_categories[0].category=="unsupported");
    assert(diagnostic_categories[1].code=="CXN1003"&&diagnostic_categories[1].category=="possibly-uninitialized-read");
    assert(r[7].diagnostics==mask(Diagnostic::unsupported,Diagnostic::possibly_uninitialized_read));
    reject([](auto& a){a[1].id=RuleId::source_normal_handoff_effects;});
    reject([](auto& a){a[0].prerequisites=1;});
    reject([](auto& a){a[2].prerequisites=bit(RuleId::selected_caller_abi);});
    reject([](auto& a){a[2].prerequisites=bit(RuleId::general_abi);});
    reject([](auto& a){a[4].prerequisites=0;});
    reject([](auto& a){a[9].implementation=RuleImplementation::active;});
    reject([](auto& a){a[3].implementation=RuleImplementation::pending;});
    reject([](auto& a){a[2].requirements=0;});
    reject([](auto& a){a[2].requirements=Mask(1)<<31;});
    reject([](auto& a){a[4].invalidated_by=0;});
    reject([](auto& a){a[4].invalidated_by=Mask(1)<<31;});
    reject([](auto& a){a[7].diagnostics=0;});
    reject([](auto& a){a[7].diagnostics=Mask(1)<<31;});
    std::cout<<"native strict typed rule registry 1 catalog + 13 structural refusals\n";
}
