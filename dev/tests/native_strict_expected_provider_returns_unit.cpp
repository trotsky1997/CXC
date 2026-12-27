// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_strict_expected_provider_returns.hpp"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
namespace {
struct Fixture {
    std::array<NativeStrictExpectedProviderReturnIdentity,3> source{{{7,true,1},{9,true,2},{4,false,0}}};
    NativeProgramUnitSites sites;
    Fixture() {
        // Deliberately different orders; numeric identity not an ordinal.
        for(unsigned i:{2u,0u,1u}) {
            const auto& id=source[i];NativeProgramProviderSite site;
            site.symbol=id.symbol;site.error=id.error;site.enum_bits=id.enum_bits;site.count=id.error?3:2;
            sites.providers.push_back(site);
        }
    }
    bool run()const{return match_strict_expected_provider_returns(source,sites);}
};
template<class Mutate>void reject(Mutate m){Fixture f;m(f);assert(!f.run());}
}
int main() {
    Fixture f;assert(f.run());
    reject([](auto& f){f.sites.providers.pop_back();});
    reject([](auto& f){f.sites.providers.push_back(f.sites.providers[0]);});
    reject([](auto& f){f.sites.providers[1].symbol=f.sites.providers[0].symbol;});
    reject([](auto& f){f.sites.providers[1].symbol=33;});
    reject([](auto& f){f.sites.providers[0].error=true;});
    reject([](auto& f){f.sites.providers[1].enum_bits=2;});
    reject([](auto& f){f.sites.providers[0].enum_bits=1;});
    reject([](auto& f){f.sites.providers[1].count=2;});
    reject([](auto& f){f.source[0].symbol=f.source[1].symbol;});
    reject([](auto& f){f.source[0].symbol=lowir::kNoId;});
    reject([](auto& f){f.source[0].enum_bits=256;});
    reject([](auto& f){f.sites.reads.push_back({});});
    reject([](auto& f){f.sites.lexical_locals.push_back({});});
    std::cout<<"expected provider source/site identity 1 shape + 13 mutations\n";
}
