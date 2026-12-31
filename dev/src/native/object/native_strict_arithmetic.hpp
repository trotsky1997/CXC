// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/object/native_strict_abi.h"
#include "native/mir/mir.h"

namespace native {
// Frozen before emission. An arithmetic function is replayed in its
// entirety, not as unrelated instruction matches. Neither Function nor
// its frame bindings can be kept by reference across selector invocations.
struct NativeStrictArithmeticPlan {
    NativeStrictArithmeticFunction identity;
    std::string name;
    bool local=false;
    bool weak=false;
    struct Address {uint32_t instruction,symbol;std::string name;};
    std::vector<Address> addresses;
    uint32_t stack_size=0,preserve_mask=0;
    uint32_t aggregate_calls=0,output_stores=0,output_copies=0;
    std::vector<Inst> insts;
    std::vector<Block> blocks;
    std::vector<uint32_t> jump_targets;
    std::vector<uint32_t> call_sites;
    std::vector<NativeStrictPairAccess> pairs;
};
}
