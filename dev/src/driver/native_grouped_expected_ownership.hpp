// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "support/json_string.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>
namespace lowir { struct Program; }
namespace native { struct ObjectStats; namespace object { struct ObjectFile; } }
namespace cxc::gpu_compile { struct NativeProgramPhysicalAbiObservation; }
namespace driver {
class NativeProgramGroupedFinalInput;
struct NativeProgramPhysicalScopeIdentity;
enum class GroupedExpectedRole:uint8_t { none,provider,caller,tag };
struct GroupedExpectedDefinition {
    uint32_t symbol=UINT32_MAX,signature=UINT32_MAX,unit=UINT32_MAX;
    GroupedExpectedRole role=GroupedExpectedRole::none;
    uint32_t placed=UINT32_MAX,decoded=UINT32_MAX;
    std::string name;
};
struct GroupedExpectedEdge {
    uint32_t caller=UINT32_MAX,callee=UINT32_MAX,signature=UINT32_MAX,
        call=UINT32_MAX,slot=UINT32_MAX;
    bool provider=false;
};
struct GroupedExpectedOwner {
    uint32_t ordinal=UINT32_MAX,slot=UINT32_MAX,provider=UINT32_MAX;
};
struct GroupedExpectedRead {
    uint32_t caller=UINT32_MAX,callee=UINT32_MAX,tag=UINT32_MAX,slot=UINT32_MAX,
        instruction=UINT32_MAX;
    uint64_t offset=0;
    unsigned width=0,guard=UINT32_MAX;
};
// The final scoped result has no live source/Program/MIR/image pointers.
// This is a distinct contract, not a scalar type-tag extension.
class NativeProgramGroupedOwnership {
    friend class NativeProgramGroupedFinalInput;
    const char* error_="no-grouped-final";
    unsigned edition_=0;
    uint64_t bytes_=0;
    std::array<std::string,2> sources_{};
    std::array<GroupedExpectedDefinition,5> definitions_{};
    std::array<GroupedExpectedEdge,8> edges_{};
    std::array<GroupedExpectedOwner,4> owners_{};
    std::array<GroupedExpectedRead,6> reads_{};
    uint32_t caller_=UINT32_MAX,layout_=UINT32_MAX;
    uint32_t layout_placed_=UINT32_MAX,layout_decoded_=UINT32_MAX;
    unsigned layout_items_=0,layout_bytes_=0,layout_alignment_=0;
    unsigned generic_instructions_=0,generic_bytes_=0,mir_instructions_=0;
    unsigned abi_functions_=0,abi_calls_=0,abi_parameters_=0,abi_returns_=0,
        abi_register_arguments_=0,control_hypotheses_=0,provider_echoes_=0;
public:
    static constexpr const char* scope="grouped-expected-closed-program-v1";
    static constexpr unsigned pending_provider_mask=15,pending_caller_mask=7,pending_rows=7;
    bool observed()const{return error_==nullptr;}
    const char* error()const{return error_;}
    unsigned edition()const{return edition_;}
    uint64_t bytes()const{return bytes_;}
    uint32_t caller()const{return caller_;}
    static NativeProgramGroupedOwnership seal(const NativeProgramGroupedFinalInput&,
        const lowir::Program&,const native::object::ObjectFile&,const native::ObjectStats&,
        const cxc::gpu_compile::NativeProgramPhysicalAbiObservation&,
        const NativeProgramPhysicalScopeIdentity&,const std::vector<uint8_t>&);
    bool write(support::JsonSink& sink,const std::array<std::string,2>& sources,unsigned edition,
               const std::string& object,uint64_t bytes)const {
        if(!observed()||sources[0]!=sources_[0]||sources[1]!=sources_[1]||edition!=edition_||object.empty()||object=="-"||
           bytes!=bytes_||!bytes)return false;
        support::JsonWriter out(sink);
        const auto quote=[&](const std::string& value){support::write_json_string(out,value);};
        out<<"{\"schema\":\"cxc.native-grouped-expected-ownership.v1\",\"scope\":\""<<scope
           <<"\",\"accepted\":true,\"target\":\"linux-x64\",\"cxxEdition\":"<<edition_
           <<",\"exceptionProfile\":\"no-language-eh\",\"bodySafety\":\"proved-closed-source\",\"fullStrict\":false,\"object\":";
        quote(object);out<<",\"objectBytes\":"<<bytes_<<",\"sources\":[";
        quote(sources_[0]);out<<',';quote(sources_[1]);out<<"],\"callerSymbol\":"<<caller_<<",\"functions\":[";
        for(unsigned i=0;i<definitions_.size();++i) {
            const auto& r=definitions_[i];if(i)out<<',';
            out<<"{\"symbolId\":"<<r.symbol<<",\"unitIndex\":"<<r.unit<<",\"signatureId\":"<<r.signature
               <<",\"role\":\""<<(r.role==GroupedExpectedRole::provider?"provider":
                   r.role==GroupedExpectedRole::caller?"caller":"tag")<<"\",\"placedSymbol\":"<<r.placed
               <<",\"decodedSymbol\":"<<r.decoded<<",\"name\":";quote(r.name);out<<'}';
        }
        out<<"],\"edges\":[";
        for(unsigned i=0;i<edges_.size();++i) {
            const auto& r=edges_[i];if(i)out<<',';
            out<<"{\"caller\":"<<r.caller<<",\"callee\":"<<r.callee<<",\"signatureId\":"<<r.signature
               <<",\"callId\":"<<r.call<<",\"slotId\":"<<r.slot<<",\"role\":\""<<(r.provider?"provider":"tag")<<"\"}";
        }
        out<<"],\"owners\":[";
        for(unsigned i=0;i<owners_.size();++i) {
            const auto& r=owners_[i];if(i)out<<',';
            out<<"{\"ordinal\":"<<r.ordinal<<",\"slotId\":"<<r.slot<<",\"provider\":"<<r.provider<<'}';
        }
        out<<"],\"reads\":[";
        for(unsigned i=0;i<reads_.size();++i) {
            const auto& r=reads_[i];if(i)out<<',';
            out<<"{\"caller\":"<<r.caller<<",\"callee\":"<<r.callee<<",\"tag\":"<<r.tag
               <<",\"slotId\":"<<r.slot<<",\"instructionId\":"<<r.instruction<<",\"offset\":"<<r.offset
               <<",\"width\":"<<r.width<<",\"guardBit\":"<<r.guard<<'}';
        }
        out<<"],\"layout\":{\"symbolId\":"<<layout_<<",\"placedSymbol\":"<<layout_placed_
           <<",\"decodedSymbol\":"<<layout_decoded_<<",\"items\":"<<layout_items_<<",\"bytes\":"<<layout_bytes_
           <<",\"alignment\":"<<layout_alignment_<<"},\"work\":{\"translationUnits\":"<<sources_.size()
           <<",\"functions\":"<<definitions_.size()<<",\"edges\":"<<edges_.size()<<",\"crossUnitEdges\":4"
           <<",\"owners\":"<<owners_.size()<<",\"reads\":"<<reads_.size()<<",\"providerPendingMask\":"<<pending_provider_mask
           <<",\"callerPendingMask\":"<<pending_caller_mask<<",\"pendingRowsDischarged\":"<<pending_rows
           <<",\"genericMachineFunctions\":"<<abi_functions_<<",\"genericMachineInstructions\":"<<generic_instructions_
           <<",\"genericMachineBytes\":"<<generic_bytes_<<",\"mirInstructions\":"<<mir_instructions_
           <<",\"abiFunctions\":"<<abi_functions_<<",\"abiCalls\":"<<abi_calls_<<",\"abiParameters\":"<<abi_parameters_
           <<",\"abiReturns\":"<<abi_returns_<<",\"abiRegisterArguments\":"<<abi_register_arguments_
           <<",\"abiStackArguments\":0,\"controlHypotheses\":"<<control_hypotheses_
           <<",\"providerEchoes\":"<<provider_echoes_<<",\"retainedFunctions\":"<<definitions_.size()
           <<",\"prunedFunctions\":0}}\n";
        return bool(out);
    }
};
} // namespace driver
