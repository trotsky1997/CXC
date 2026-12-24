#pragma once

#include "gpu_compile/lowir_pointer_origins.hpp"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class StackAddressStoreDestination : std::uint8_t { global, unknown };

struct LowirStackAddressStore {
    lowir::InstId instruction = lowir::kNoId;
    lowir::TempId value_temp = lowir::kNoId;
    lowir::SlotId slot = lowir::kNoId;
    lowir::TempId address_temp = lowir::kNoId;
    StackAddressStoreDestination destination = StackAddressStoreDestination::unknown;
    lowir::SymbolId symbol = lowir::kNoId;
    // True when the stored value has exactly this slot as its origin.
    bool definite_slot_origin = false;
    // A store to a global or unknown destination is a potential escape.
    // This observation does not establish a leak or a lifetime violation.
    lowir::DebugLocation location{};
};

// Observe Store instructions using the supplied advisory pointer origins.
// One row is emitted per known slot origin and qualifying destination.
// Unknown destinations retain the address temporary when available.
std::vector<LowirStackAddressStore> lowir_stack_address_stores(
    const lowir::FunctionBody& body, const LowirPointerOrigins& origins);

} } // namespace cxc::gpu_compile
