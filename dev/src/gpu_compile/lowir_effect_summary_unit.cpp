#include "lowir_effect_summary.hpp"
#include <cassert>
using namespace cxc::gpu_compile;
int main(){
    lowir::FunctionBody body;
    LocalInstructionFacts facts;
    LowirMemoryAccessRangeInput access;access.known_slot_base=true;facts.accesses.push_back(access);
    access.known_slot_base=false;access.access=PointerAccessKind::store;facts.accesses.push_back(access);
    facts.calls.emplace_back();
    auto summary=lowir_effect_summary(body,facts);
    assert(summary.local_reads==1&&summary.unknown_reads==1&&summary.unknown_writes==2&&summary.unknown_calls==1);
}
