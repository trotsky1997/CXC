// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_slot_init_partitions.hpp"
#include "lowir/text_reader.h"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
static const std::string view_begin=
"function @view(%r : ptr [pass=by_address, object_bytes=4], %n : u32) -> u32 {\n"
" slot $r : ptr\n block ^entry:\n store typed ptr %r,$r\n %p = load typed ptr $r\n";
static const std::string good=view_begin+
" %cell = index inbounds u8 [projection=array_element] %p, 2\n %v = load u8 %cell\n %w = convert zext u32 u8 %v\n return u32 %w\n}\n";
static unsigned cases=0;
enum class Expected { accepted,uninitialized,rejected };
static uint32_t symbol(const lowir::Program& p,const char* name) {
    for(uint32_t i=0;i<p.symbols.size();++i)if(std::string(p.spelling(p.symbols[i].name))==name)return i;
    assert(false);return UINT32_MAX;
}
static void caller(const std::string& code,Expected expected) {
    lowir::Program p;std::string error;assert(lowir::read_program_text(p,code+good,"readonly-view.lowir",error));
    auto call=symbol(p,"caller"),view=symbol(p,"view");
    LowirBorrowContracts contracts{{call,{}},{view,{lowir::Type::object(4,0),lowir::Type::scalar(lowir::TypeKind::Void)}}};
    LowirArrayViewSymbols views{view};
    const auto& body=*p.functions[p.symbols[call].detail].body;
    std::vector<LowirObjectFieldRegion> cells;
    for(uint32_t i=0;i<4;++i)cells.push_back({0,i,lowir::Type::scalar(lowir::TypeKind::U8),"byte",true});
    auto graphs=lower_closed_borrow_slot_init_partitions(body,cells,call,contracts,{},nullptr,&views);
    assert(graphs.supported()==(expected!=Expected::rejected));
    if(graphs.supported()) {
        assert(graphs.array_view_calls.size()==1&&graphs.array_view_calls[0].first==view&&graphs.array_view_owner_cells==4);
        std::vector<StrictFactsResult> results;
        for(const auto& g:graphs.partitions){auto r=analyze_init_facts(g,Device::cpu,4096);assert(r);results.push_back(std::move(r.value));}
        assert(slot_init_partition_diagnostics(graphs,results).empty()==(expected==Expected::accepted));
    }
    ++cases;
}
static void callee(const std::string& code,bool accepted) {
    lowir::Program p;std::string error;assert(lowir::read_program_text(p,code,"readonly-view-callee.lowir",error));
    auto view=symbol(p,"view");
    LowirBorrowContracts contracts{{view,{lowir::Type::object(4,0),lowir::Type::scalar(lowir::TypeKind::Void)}}};
    LowirArrayViewSymbols views{view};
    auto proof=lower_closed_borrow_slot_init_partitions(*p.functions[p.symbols[view].detail].body,{},view,contracts,{},nullptr,&views);
    assert(proof.supported()==accepted);
    if(accepted)assert(proof.array_view_read_offsets==std::vector<uint32_t>{2});
    ++cases;
}
int main() {
    const std::string local="function @caller() -> u32 {\n slot $bytes : obj<4x1>\n block ^entry:\n %a = addr $bytes\n";
    const std::string cell0=" %b0 = index inbounds u8 [projection=array_element] %a, 0\n store typed u8 1,%b0\n";
    const std::string rest=" %b1 = index inbounds u8 [projection=array_element] %a, 1\n store typed u8 2,%b1\n"
        " %b2 = index inbounds u8 [projection=array_element] %a, 2\n store typed u8 3,%b2\n"
        " %b3 = index inbounds u8 [projection=array_element] %a, 3\n store typed u8 4,%b3\n";
    const std::string call=" %v = call u32 @view(%a, 4)\n return u32 %v\n}\n";
    caller(local+cell0+rest+call,Expected::accepted);
    caller(local+rest+call,Expected::uninitialized); // all four required, not merely callee's used cell
    caller(local+cell0+rest+" %v = call u32 @view(%b0, 4)\n return u32 %v\n}\n",Expected::rejected);
    callee(good,true);
    callee(view_begin+" %cell = index inbounds u8 [projection=array_element] %p, 4\n %v = load u8 %cell\n return u32 0\n}\n",false);
    callee(view_begin+" %cell = index inbounds u8 [projection=array_element] %p, %n\n %v = load u8 %cell\n return u32 0\n}\n",false);
    callee(view_begin+" %cell = index inbounds u8 [projection=array_element] %p, 0\n store typed u8 7,%cell\n return u32 0\n}\n",false);
    callee(view_begin+" %v = call u32 @view(%p, %n)\n return u32 %v\n}\n",false);
    std::cout<<"Native actual readonly four-byte view closure "<<cases<<" PASS\n";
}
