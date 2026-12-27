// SPDX-License-Identifier: Apache-2.0
// Direct typed identity and error propagation controls; synthetic result
// records test only the joint boundary, not a full Program proof.
#include "gpu_compile/native_program_scoped_lifetime.hpp"
#include <cassert>
#include <iostream>
#include <string_view>
using namespace lowir;
using namespace cxc::gpu_compile;
namespace {
SymbolId add_caller(Program& program){
    Symbol symbol{};symbol.kind=SymbolKind::FunctionDefinition;symbol.detail=program.functions.size();
    Function function{};function.body=std::make_unique<FunctionBody>();
    const auto id=SymbolId(program.symbols.size());
    program.functions.push_back(std::move(function));program.symbols.push_back(symbol);return id;
}
struct Fixture {
    Program program,other;
    SymbolId caller=add_caller(program),different=add_caller(program),same_number=add_caller(other);
    NativeProgramClosedNoUnwind closed;
    NativeProgramActiveInit active;
    Fixture(){
        assert(caller==same_number&&caller!=different);
        closed.error=nullptr;closed.live_program=&program;closed.caller=caller;
        active.error=nullptr;active.live_program=&program;active.caller=caller;
    }
    NativeProgramScopedLifetimeSeal run(){return seal_native_program_scoped_lifetime(program,caller,closed,active);}
};
}
int main(){
    Fixture positive;auto seal=positive.run();
    assert(seal.observed()&&seal.caller==positive.caller);
    unsigned blocked=0;
    const auto reject=[&](auto change,const char* reason){
        Fixture f;change(f);auto out=f.run();
        assert(!out.observed()&&out.caller==kNoId&&out.error&&std::string_view(out.error)==reason);++blocked;
    };
    reject([](auto& f){f.closed.error="actual closed failure";f.active.error="actual active failure";},"actual closed failure");
    reject([](auto& f){f.active.error="actual active failure";},"actual active failure");
    reject([](auto& f){f.closed=NativeProgramClosedNoUnwind{};},"no-closed-program");
    reject([](auto& f){f.active=NativeProgramActiveInit{};},"no-active-init");
    reject([](auto& f){f.closed.live_program=nullptr;},"closed-no-unwind identity");
    reject([](auto& f){f.active.live_program=nullptr;},"active-init identity");
    reject([](auto& f){f.closed.live_program=&f.other;},"closed-no-unwind identity");
    reject([](auto& f){f.active.live_program=&f.other;},"active-init identity");
    reject([](auto& f){f.closed.caller=f.different;},"closed-no-unwind identity");
    reject([](auto& f){f.active.caller=f.different;},"active-init identity");
    reject([](auto& f){f.caller=kNoId;},"scoped lifetime caller identity");
    reject([](auto& f){f.program.functions[f.program.symbols[f.caller].detail].body.reset();},"scoped lifetime caller identity");
    // A reduced transfer could have its own success status but not actual
    // caller/Program identity. Neither successful-looking counts nor an
    // identity from a different Program permit admission.
    reject([](auto& f){f.active=NativeProgramActiveInit{};f.active.error=nullptr;f.active.graph_nodes=71;},"active-init identity");
    assert(blocked==13);
    std::cout<<"scoped lifetime joint identity 1 typed control + "<<blocked<<" refusals; no Program proof\n";
}
