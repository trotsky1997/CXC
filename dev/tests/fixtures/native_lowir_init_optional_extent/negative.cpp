// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_memory_initialization_copy.hpp"
#include <optional>
using Record=cxc::gpu_compile::LowirMemoryInitializationCopy;
extern "C" unsigned long long require_owned_record_optional() {
    std::optional<Record> selected;
    return sizeof(selected);
}
