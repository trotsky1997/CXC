// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native_strict_parser_lowir.hpp"

namespace cxc::gpu_compile {

// Caller and import identities and signatures belong to the forwarding
// program. Bind target_object to the independently accepted provider, never
// by comparing ids from different Programs. The driver owns source and
// physical matching, layout/member evidence, and the caller lifetime proof.
struct NativeParserForwardContracts {
    NativeParserFunction caller,target;
    lowir::InstId call=lowir::kNoId;
    std::string caller_object,target_object;
    uint32_t text_bytes=0,text_alignment=0,result_bytes=0;
};

struct NativeParserForwardAbi {
    lowir::SymbolId caller=lowir::kNoId,target=lowir::kNoId;
    lowir::SignatureId caller_signature=lowir::kNoId,target_signature=lowir::kNoId;
    lowir::NameId caller_object=0,target_object=0;
    lowir::InstId call=lowir::kNoId,result=lowir::kNoId;
    lowir::SlotId slots[2]={lowir::kNoId,lowir::kNoId};
    lowir::TempId arguments[2]={lowir::kNoId,lowir::kNoId};
    lowir::TempId returned=lowir::kNoId;
    uint32_t text_bytes=0,result_bytes=0;
    // Completeness of an observation, never a substitute for checking
    // the original program and the selected transfer.
    bool observed() const {
        return caller!=lowir::kNoId&&target!=lowir::kNoId&&caller!=target&&
               caller_signature!=lowir::kNoId&&target_signature!=lowir::kNoId&&
               caller_object&&target_object&&caller_object!=target_object&&
               call<6&&result<6&&call!=result&&text_bytes==40&&result_bytes==1&&
               slots[0]<2&&slots[1]<2&&slots[0]!=slots[1]&&
               arguments[0]>=2&&arguments[0]<5&&arguments[1]>=2&&arguments[1]<5&&
               returned>=2&&returned<5&&arguments[0]!=arguments[1]&&
               arguments[0]!=returned&&arguments[1]!=returned;
    }
};
struct NativeParserForwardEffects {
    std::size_t inputs=0,calls=0,arguments=0,returns=0;
    NativeParserForwardAbi abi;
};

// Projection only. The solver, driver and selected MIR must each consume
// the same closed identity before any acceptance or publication.
LowirSlotInitPartitions lower_native_strict_parser_forward_partitions(
    const lowir::Program&,lowir::SymbolId,const NativeParserForwardContracts&,NativeParserForwardEffects&);

} // namespace cxc::gpu_compile
