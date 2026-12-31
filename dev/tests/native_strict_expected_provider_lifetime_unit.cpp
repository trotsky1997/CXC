// SPDX-License-Identifier: Apache-2.0
// Synthetic actual numeric event interval controls. No target execution.
#include "gpu_compile/native_strict_expected_provider_lifetime.hpp"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
namespace {
struct Fixture {
    NativeProgramProviderSite site;
    unsigned load=1,returned=10,instructions=11;
    explicit Fixture(bool error=true) {
        site.symbol=17;site.error=error;site.count=error?3:2;
        if(!error){returned=7;instructions=8;}
        site.stores[site.count-1].instruction=returned-1;
        auto& e=site.lifetime;e.symbol=site.symbol;e.observed=true;e.source_identity=true;
        e.destination=0;e.first=load;e.after_begin=load;e.after_fields=returned;
        e.after_cleanup=returned;e.returned=returned;
        e.destructor_checks=error?4:3;e.terminated=true;
    }
    bool run(){return match_expected_provider_lifetime(site,load,returned,instructions);}
};
template<class M>void reject(M m){Fixture f;m(f);assert(!f.run());}
}
int main(){
    Fixture a;assert(a.run());Fixture b(false);b.site.lifetime.region=true;b.site.lifetime.active_begin=true;assert(b.run());
    reject([](auto& f){f.site.lifetime.observed=false;});
    reject([](auto& f){f.site.lifetime.source_identity=false;});
    reject([](auto& f){f.site.lifetime.symbol=19;});
    reject([](auto& f){f.site.lifetime.destination=1;});
    reject([](auto& f){f.site.lifetime.destructor_checks=3;});
    reject([](auto& f){f.site.lifetime.destructor_symbols[0]=18;});
    reject([](auto& f){f.site.lifetime.cleanup_first=1;});
    reject([](auto& f){f.site.lifetime.cleanup_fields=1;});
    reject([](auto& f){f.site.lifetime.cleanup_closed=1;});
    reject([](auto& f){f.site.lifetime.cleanup_returned=1;});
    reject([](auto& f){f.site.lifetime.temporaries_returned=1;});
    reject([](auto& f){f.site.lifetime.active_before=true;});
    reject([](auto& f){f.site.lifetime.active_begin=true;});
    reject([](auto& f){f.site.lifetime.active_closed=true;});
    reject([](auto& f){f.site.lifetime.shared=true;});
    reject([](auto& f){f.site.lifetime.returned_local=true;});
    reject([](auto& f){f.site.lifetime.throwing_local=true;});
    reject([](auto& f){f.site.lifetime.result_destruction=true;});
    reject([](auto& f){f.site.lifetime.other_cleanup=true;});
    reject([](auto& f){f.site.lifetime.terminated=false;});
    reject([](auto& f){f.site.lifetime.exceptions=true;});
    reject([](auto& f){f.site.lifetime.first=2;});
    reject([](auto& f){f.site.lifetime.after_begin=2;});
    reject([](auto& f){f.site.stores[2].instruction-=1;});
    reject([](auto& f){f.site.lifetime.after_cleanup+=1;});
    reject([](auto& f){f.site.lifetime.returned-=1;});
    reject([](auto& f){f.instructions+=1;});
    std::cout<<"provider normal full-expression interval 2 shapes + 27 mutations\n";
}
