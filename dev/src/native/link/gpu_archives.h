#pragma once
#include "gpu_relocations.h"
#include <cstdint>
#include <string>
#include <vector>

namespace native { namespace link {
struct ArchiveSymbolRow
{
	std::uint32_t name_id;
	std::uint32_t member_id;
};
struct ArchiveMemberMatch
{
	bool found = false;
	std::uint32_t member_id = 0;
};
struct NativeArchiveLookup
{
	RelocationDevice used = RelocationDevice::cpu;
	std::vector<ArchiveMemberMatch> matches;
	std::string error;
	explicit operator bool() const noexcept { return error.empty(); }
};

// Name IDs are local to one real archive index. The caller retains original
// wanted order and rechecks its defined set before consuming each member.
NativeArchiveLookup lookup_archive_members(const std::vector<ArchiveSymbolRow>&,
	const std::vector<std::uint32_t>& names, RelocationDevice);

struct ArchiveDeviceBatch
{
	std::string path, format, reason;
	std::uint32_t index_offset_bits = 0;
	RelocationDevice requested = RelocationDevice::cpu;
	RelocationDevice used = RelocationDevice::cpu;
	std::uint64_t candidates = 0, queries = 0, cpu_queries = 0, gpu_queries = 0;
	std::uint64_t original_cpu_queries = 0, selected_members = 0, rounds = 0;
    std::uint64_t member_decodes=0,prior_object_visits=0,prior_symbol_visits=0,selected_symbol_visits=0;
    std::uint64_t wanted_visits=0,index_lookups=0,index_hits=0,synthetic_main_moves=0;
	bool archive = false, eligible = false, attempted = false, completed = false, fallback = false;
};
} } // namespace native::link
