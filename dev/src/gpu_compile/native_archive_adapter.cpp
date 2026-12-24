#include "../native/link/gpu_archives.h"
#include "name_lookup.hpp"
#include <utility>

namespace native { namespace link {
NativeArchiveLookup lookup_archive_members(const std::vector<ArchiveSymbolRow>& rows,
	const std::vector<std::uint32_t>& names, RelocationDevice requested)
{
	NativeArchiveLookup result;
	if (requested != RelocationDevice::cpu && requested != RelocationDevice::gpu && requested != RelocationDevice::automatic)
	{
		result.error = "invalid archive lookup device";
		return result;
	}
	std::vector<cxc::gpu_compile::SymbolRow> symbols;
	symbols.reserve(rows.size());
	for (const auto& row : rows) symbols.push_back({row.name_id,0,row.member_id});
	std::vector<cxc::gpu_compile::LookupQuery> queries;
	queries.reserve(names.size());
	for (const auto name : names) queries.push_back({name,0});
	const std::vector<std::uint32_t> parents{cxc::gpu_compile::lookup_root};
	cxc::gpu_compile::Outcome<std::vector<cxc::gpu_compile::LookupResult>> outcome;
	if (requested == RelocationDevice::cpu)
		outcome = cxc::gpu_compile::lookup_cpu(symbols,parents,queries);
	else
	{
#ifdef CXC_GPU_CUDA
		outcome = cxc::gpu_compile::lookup_gpu(symbols,parents,queries);
		if (!outcome && requested == RelocationDevice::automatic)
			outcome = cxc::gpu_compile::lookup_cpu(symbols,parents,queries);
#else
		if (requested == RelocationDevice::gpu)
		{
			result.used = RelocationDevice::gpu;
			result.error = "GPU archive lookup backend unavailable";
			return result;
		}
		outcome = cxc::gpu_compile::lookup_cpu(symbols,parents,queries);
#endif
	}
	result.used = outcome.used == cxc::gpu_compile::Device::gpu ? RelocationDevice::gpu : RelocationDevice::cpu;
	if (!outcome) { result.error = std::move(outcome.error); return result; }
	for (const auto& match : outcome.value)
	{
		if (match.ambiguous)
		{
			result.matches.clear(); result.error = "archive index has ambiguous member providers"; return result;
		}
		ArchiveMemberMatch selected;
		selected.found = match.found;
		selected.member_id = match.symbol_id;
		result.matches.push_back(selected);
	}
	return result;
}
} } // namespace native::link
