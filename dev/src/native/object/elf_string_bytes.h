// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <vector>

namespace native::object {
struct ElfStringByteWork { std::size_t copied=0; };

// Actual ELF strtab/shstrtab char owners contain counted byte payloads,
// not a C string. Reserve the full destination before clear (actual
// allocator failure retains prior value), then append one explicit byte
// at a time; no further allocation or throwing element conversion.
template<bool Measure=false>
void assign_elf_string_bytes(std::vector<uint8_t>& destination,
                             const std::vector<char>& source,
                             ElfStringByteWork* work=nullptr)
{
    if constexpr(Measure){if(!work)return;}
    destination.reserve(source.size());
    destination.clear();
    for(char value:source){
        destination.push_back(static_cast<uint8_t>(static_cast<unsigned char>(value)));
        if constexpr(Measure)++work->copied;
    }
}
}
