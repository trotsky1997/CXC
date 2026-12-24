#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace archive {

struct Member
{
	std::string name;
	size_t offset, size;
};

// The shared System V / BSD archive envelope. Member payloads stay in the
// input buffer until their object-format reader consumes them.
bool members(const std::vector<uint8_t>& bytes, std::vector<Member>& output, std::string& error);

struct SymbolIndexEntry
{
	std::string name;
	size_t member;
};
struct SymbolIndex
{
	bool supported = false;
	uint32_t offset_bits = 0;
	std::string format, reason;
	std::vector<SymbolIndexEntry> entries;
};
// Reads an actual System V GNU32 or GNU64 symbol index. Offset widths describe
// archive byte positions, independent of the device's compact member IDs.
// Unsupported/missing metadata preserves members()' ordinary CPU behavior.
SymbolIndex symbol_index(const std::vector<uint8_t>&, const std::vector<Member>&);

} // namespace archive
