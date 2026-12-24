// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "frame.hpp"
#include "heap_calls.hpp"
#include <optional>
namespace cxc::interpret {
// The native frontend's replaceable basic new/delete ABI over interpreter-owned
// allocations. Definitions supplied by the program run normally before imports.
std::optional<Result<RuntimeValue>> cpp_allocation_call(const lowir::Program&, lowir::SymbolId,
    const lowir::Signature&, const std::vector<RuntimeValue>&, HeapAllocations&, std::size_t pointer_bytes);
}
