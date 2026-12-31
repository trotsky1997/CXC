// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_memory_initialization_copy.hpp"
#include <optional>
using Record=cxc::gpu_compile::LowirMemoryInitializationCopy;
extern "C" {
unsigned char lowir_owned_record_extent[sizeof(std::optional<Record>)]={};
unsigned char lowir_init_record_extent[sizeof(Record)]={};
unsigned char lowir_init_record_alignment[alignof(Record)]={};
unsigned char lowir_scalar_optional_extent[sizeof(std::optional<std::uint64_t>)]={};
}
extern "C" std::uint64_t scalar_optional_value(std::uint64_t value) {
    std::optional<std::uint64_t> selected(value);
    return selected.has_value()?*selected:0;
}
