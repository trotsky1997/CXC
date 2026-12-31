// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/object/native_strict_parser_abi.h"

namespace cxc::gpu_compile { struct NativeParserForwardAbi; }
namespace native {
struct ObjectStats;
// Ephemeral export of the strong parse entry. Only a completed provider
// object with bound MIR and machine witnesses can produce this token.
// The driver must retain it only after all provider obligations pass.
class NativeStrictParserEntry {
    std::string name_;
public:
    static NativeStrictParserEntry observe(const object::ObjectFile&,const ObjectStats&);
    bool observed() const {return !name_.empty();}
    const std::string& name() const {return name_;}
};
struct NativeStrictParserForward {
    const cxc::gpu_compile::NativeParserForwardAbi* lowir=nullptr;
    const NativeStrictParserEntry* provider=nullptr;
    uint32_t caller_object=UINT32_MAX,target_object=UINT32_MAX;
    std::string caller_name;
    bool bound=false;
    bool placed(const object::ObjectFile& object) const {
        return bound&&placed_==&object&&provider==provider_&&lowir==lowir_;
    }
private:
    friend bool BindNativeStrictParserForward(const lowir::Program&,const object::ObjectFile&,
        const std::vector<uint32_t>&,const std::vector<MachineFunctionRange>&,NativeStrictParserForward&);
    const object::ObjectFile* placed_=nullptr;
    const NativeStrictParserEntry* provider_=nullptr;
    const cxc::gpu_compile::NativeParserForwardAbi* lowir_=nullptr;
};
NativeStrictAbiResult ValidateNativeStrictParserForwardAbi(const lowir::Program&,uint32_t,
    const Function&,const NativeStrictParserForward&);
bool BindNativeStrictParserForward(const lowir::Program&,const object::ObjectFile&,
    const std::vector<uint32_t>&,const std::vector<MachineFunctionRange>&,NativeStrictParserForward&);
NativeStrictMachineResult ValidateNativeStrictParserForwardMachine(const object::ObjectFile&,
    const std::vector<MachineFunctionRange>&,const NativeStrictParserForward&);
}
