// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lowir/program.h"

#include <cstdint>

namespace cxc { namespace gpu_compile {
// Decode only a direct local Slot or an exact, bounded Addr/Copy/Index
// chain with fixed signed byte offset. No may-origin or dynamic inference.
bool decode_local_slot_address(const lowir::FunctionBody&,lowir::Value,
                               lowir::SlotId&,std::int64_t&);
} }
