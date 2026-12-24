// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "memory.hpp"
#include <string_view>

namespace cxc { namespace interpret {

// Owns the C program's writable argument strings and pointer table inside Memory.
// Values are symbolic interpreter addresses, never host pointer representations.
class ProgramArguments {
    Memory* memory_;
    std::vector<Address> allocations_;
    Scalar count_;
    Address table_;
    explicit ProgramArguments(Memory& memory) : memory_(&memory) {}
public:
    static constexpr std::size_t max_arguments = 256; // Excludes argv[0].
    ProgramArguments(const ProgramArguments&) = delete;
    ProgramArguments& operator=(const ProgramArguments&) = delete;
    ProgramArguments(ProgramArguments&&) noexcept;
    ProgramArguments& operator=(ProgramArguments&&) = delete;
    ~ProgramArguments();

    static Result<ProgramArguments> create(Memory&, std::string_view program_name,
                                           const std::vector<std::string>& arguments);
    Scalar argc() const noexcept { return count_; }
    Address argv() const noexcept { return table_; }
};

} } // namespace cxc::interpret
