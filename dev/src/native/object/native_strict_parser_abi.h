// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/object/native_strict_parser_plan.h"

namespace cxc::gpu_compile { struct NativeParserContracts; }
namespace native {
// Owned by one driver invocation. The borrowed input has already passed
// source, lowering and CPU analyses. The object compiler fills machine
// only after checking every selected site and locating every definition.
struct NativeStrictParserAbi {
    const cxc::gpu_compile::NativeParserContracts* contracts=nullptr;
    NativeStrictParserMachinePlan machine{};
    bool bound=false;
private:
    friend class NativeStrictParserEntry;
    friend bool BindNativeStrictParserMachine(const lowir::Program&,const object::ObjectFile&,
        const std::vector<uint32_t>&,const std::vector<MachineFunctionRange>&,NativeStrictParserAbi&);
    const object::ObjectFile* placed_=nullptr;
    std::string export_name_;
};
NativeStrictAbiResult ValidateNativeStrictParserAbi(const lowir::Program&,uint32_t,
    const Function&,const cxc::gpu_compile::NativeParserContracts&);
bool BindNativeStrictParserMachine(const lowir::Program&,const object::ObjectFile&,
    const std::vector<uint32_t>& object_symbols,const std::vector<MachineFunctionRange>&,
    NativeStrictParserAbi&);
}
