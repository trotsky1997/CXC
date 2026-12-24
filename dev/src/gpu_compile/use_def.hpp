#pragma once
#include "stages.hpp"
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#if defined(__CUDACC__)
#define CXC_USE_DEF_HD __host__ __device__
#else
#define CXC_USE_DEF_HD
#endif

namespace cxc { namespace gpu_compile {

constexpr std::uint32_t use_def_unresolved = std::numeric_limits<std::uint32_t>::max();

// Each operand is an SSA value id. definitions[i] is instruction i's value,
// or use_def_unresolved for an instruction without a result. Duplicate defined
// values are rejected. Missing definitions remain unresolved in the result.
struct UseDefInput {
    std::vector<std::uint32_t> definitions;
    std::vector<std::uint32_t> operands;
    // Optional CSR operand ranges, one per instruction. Empty offsets means
    // one operand per instruction (or no operands at all when operands is empty).
    std::vector<std::uint32_t> operand_offsets;
};

struct UseRecord {
    std::uint32_t value_id = 0;
    std::uint32_t instruction_id = 0;
    std::uint32_t defining_instruction_id = use_def_unresolved;
};

struct UseDefIndex {
    // Indexed in operand order, one record for each input operand.
    std::vector<UseRecord> uses;
    // CSR use lists indexed by defining instruction id. Offsets has
    // definitions.size()+1 entries; uses are ordered by instruction then operand.
    std::vector<std::uint32_t> use_offsets;
    std::vector<std::uint32_t> use_indices;
};

// Rejects ids outside the dense owner table and counts that cannot be
// represented by the 32-bit index fields.
bool valid_use_def_input(const UseDefInput&, std::size_t value_count, std::string& error);
Outcome<UseDefIndex> use_def_cpu(const UseDefInput&, std::size_t value_count);
Outcome<UseDefIndex> use_def_gpu(const UseDefInput&, std::size_t value_count);
Outcome<UseDefIndex> build_use_def(const UseDefInput&, std::size_t value_count, Device requested);

namespace use_def_detail {
// Host assembly of deterministic use lists after CPU or CUDA owner lookup.
UseDefIndex assemble(const UseDefInput&, const std::vector<std::uint32_t>& owners);
}

// CUDA translation units use this batch lookup kernel; CPU translation units
// can use the same semantics through the host helper.
CXC_USE_DEF_HD inline std::uint32_t use_def_owner(const std::uint32_t* owners,
        std::size_t owner_count, std::uint32_t value_id) noexcept {
    return static_cast<std::size_t>(value_id) < owner_count ? owners[value_id] : use_def_unresolved;
}

} } // namespace cxc::gpu_compile
#undef CXC_USE_DEF_HD
