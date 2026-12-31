// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
namespace lowir { struct Program; }
namespace native {
struct Function;
class NativeProgramCandidateAbiBoundary;
// The emitter reuses the Function storage. Preserve only validated final
// MIR sites in block/encoding order, including repeated calls to one target.
// Object placement later fills object_symbol from its existing symbol map.
struct NativeStrictDirectCall {
    uint32_t instruction,target;
    bool tail;
    uint32_t object_symbol=UINT32_MAX;
};
struct NativeStrictTransferPlan {
    uint32_t owner=UINT32_MAX;
    std::vector<NativeStrictDirectCall> calls;
};
struct NativeStrictAbiResult {
    std::string unsupported;
    uint32_t instruction=UINT32_MAX;
    std::size_t functions=0,calls=0,parameter_checks=0,return_checks=0;
    std::size_t register_arguments=0,stack_arguments=0,stack_argument_bytes=0;
    NativeStrictTransferPlan transfers{};
    bool supported() const {return unsupported.empty();}
};
// Read actual final selected MIR, not a second call-classification pass.
// Only the closed Linux x86-64 fixed direct scalar profile is admitted.
struct NativeStrictAllocationAbiIdentity {
    uint32_t function=UINT32_MAX,allocate=UINT32_MAX,release=UINT32_MAX;
};
// Only the exact finalized source-backed provider diagnostic route supplies
// this numeric identity. Own entry only; never an outgoing call contract.
struct NativeStrictExpectedProviderAbiIdentity {
    uint32_t function=UINT32_MAX;
};
NativeStrictAbiResult ValidateNativeStrictAbi(const lowir::Program&,uint32_t symbol,
                                                const Function&,const NativeStrictAllocationAbiIdentity* allocation=nullptr,
                                                const NativeStrictExpectedProviderAbiIdentity* provider=nullptr,
                                                const NativeProgramCandidateAbiBoundary* candidate=nullptr);
}
