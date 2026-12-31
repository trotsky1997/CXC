// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
namespace lowir { struct Program; }
namespace native {
struct Function;
class NativeProgramCandidateAbiBoundary;
// Supplied only for a complete, independently checked owner set. A count
// here is the number of guarded LowIR sites for this symbol. It cannot
// itself establish a divisor is nonzero or a variable shift in bounds.
enum class NativeStrictArithmeticRole : uint8_t { Value,WordOutput,PairOutput,Aggregate,
    ByteScalar,ByteText,ByteRecord,ByteAggregate };
struct NativeStrictArithmeticFunction {
    uint32_t symbol;
    NativeStrictArithmeticRole role;
    uint32_t divisions=0,left_shifts=0,right_shifts=0;
};
struct NativeStrictArithmeticAbi {
    std::vector<NativeStrictArithmeticFunction> functions;
    // One closed domain per object. No authority to admit arbitrary pointers.
    bool byte_domain=false;
};
struct NativeStrictArithmeticPlan;
// The emitter reuses the Function storage. Preserve only validated final
// MIR sites in block/encoding order, including repeated calls to one target.
// Object placement later fills object_symbol from its existing symbol map.
struct NativeStrictDirectCall {
    uint32_t instruction,target;
    bool tail;
    uint32_t object_symbol=UINT32_MAX;
    // Retained only when the selected call has been checked against
    // the live LowIR of its physical owner (arithmetic profile).
    uint32_t lowir_instruction=UINT32_MAX;
};
// Validated operations of the two INTEGER eightbytes in a fixed stack
// frame. Offsets are MIR frame-relative, before RBP/RSP addressing.
enum class NativeStrictPairKind : uint8_t { Entry,Argument,Result,Return,Copy };
struct NativeStrictPairAccess {
    NativeStrictPairKind kind;
    uint32_t instruction;
    int32_t home,destination;
    uint8_t first,second;
};
struct NativeStrictTransferPlan {
    uint32_t owner=UINT32_MAX;
    std::vector<NativeStrictDirectCall> calls;
    uint32_t frame_bytes=0;
    std::vector<NativeStrictPairAccess> pairs;
    std::shared_ptr<const NativeStrictArithmeticPlan> arithmetic{};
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
// Only closed fixed scalar and checked Linux x64 two-INTEGER boundaries.
// Source object validity, field lifetime and padding are separate obligations.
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
                                                const NativeProgramCandidateAbiBoundary* candidate=nullptr,
                                                const NativeStrictArithmeticAbi* arithmetic=nullptr);
}
