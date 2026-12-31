#include "native/link/inputs.h"
#include "native/link/elf_shared.h"

#include <cstring>

#include <map>
#include <set>
#include "native/object/elf_object.h"
#include "native/object/macho_object.h"
#include "support/archive.h"

namespace native::link {
namespace obj = native::object;
namespace {

void collect(const obj::ObjectFile& file, std::set<std::string>& defined, std::vector<std::string>& wanted,uint64_t& visits)
{
	for (unsigned i = 1; i < file.symbols.size(); ++i)
	{
		++visits;
		const auto& sym = file.symbols[i];
		if (sym.binding == obj::Binding::Local)
			continue;
		if (sym.section != obj::kUndefinedSection)
			defined.insert(file.symbol_name(i));
		else if (sym.binding == obj::Binding::Global)
			wanted.emplace_back(file.symbol_name(i));
	}
}
bool provides(const obj::ObjectFile& file,const std::string& name)
{
	for (unsigned s = 1; s < file.symbols.size(); ++s)
		if (file.symbols[s].binding != obj::Binding::Local && file.symbols[s].section != obj::kUndefinedSection &&
			name == file.symbol_name(s)) return true;
	return false;
}
}

bool read_link_input(const std::string& path, std::vector<obj::ObjectFile>& objects, std::string& error,
    target_model::Target target, bool implicit_main, RelocationDevice device, ArchiveDeviceBatch* archive_stats, ArchiveSelectionState* persistent,const std::vector<uint8_t>* pinned_bytes, bool system_heap)
{
	using Device = RelocationDevice;
	const auto darwin = target_model::is_darwin(target);
	native::link::ArchiveDeviceBatch local;
	auto& report = archive_stats ? *archive_stats : local;
	report = native::link::ArchiveDeviceBatch(); report.path = path; report.requested = device;
	std::vector<uint8_t> read_bytes;
	if (!pinned_bytes && !obj::read_object_bytes(path, read_bytes, error))
		return false;
    const auto& bytes=pinned_bytes?*pinned_bytes:read_bytes;
	const auto decode = darwin ? obj::decode_macho_object : obj::decode_elf_object;
	if (bytes.size() < 8 || std::memcmp(bytes.data(), "!<arch>\n", 8))
	{
		if (device != Device::cpu && bytes.size() >= 8 && !std::memcmp(bytes.data(),"!<thin>\n",8)) {
			report.archive = true; report.format = "thin"; report.fallback = true;
			report.reason = "thin archives are unsupported by native member extraction";
			error = path+": "+report.reason; return false;
		}
		objects.emplace_back();
		objects.back().path = path;
		return decode(bytes, objects.back(), error);
	}
	report.archive = true; report.format = "ar";
	std::vector<archive::Member> members;
	if (!archive::members(bytes, members, error))
	{
		report.reason = error;
		error = path + ": " + error;
		return false;
	}
	std::vector<obj::ObjectFile> candidates(members.size());
	std::map<std::string, size_t> index;
	bool duplicate_providers = false;
	for (size_t i = 0; i < members.size(); ++i)
	{
		const auto& member = members[i];
		auto& file = candidates[i];
		file.path = path + "(" + member.name + ")";
		const auto first = bytes.begin() + member.offset;
		if (!decode(std::vector<uint8_t>(first, first + member.size), file, error)) {
			report.reason = error;
			return false;
		}
		++report.member_decodes;
		for (unsigned s = 1; s < file.symbols.size(); ++s)
			if (file.symbols[s].binding != obj::Binding::Local && file.symbols[s].section != obj::kUndefinedSection)
			{
				const auto inserted = index.emplace(file.symbol_name(s), i);
				if (!inserted.second && inserted.first->second != i) duplicate_providers = true;
			}
	}
    if(system_heap) {
        // Decode the complete pinned archive as usual. Its standalone
        // allocator is not a candidate for a shared application.
        if(!pinned_bytes || device!=Device::cpu || target!=target_model::Target::Linux) {
            error="system allocation requires a selected Linux CPU runtime";
            return false;
        }
        for (const auto& function : kSystemHeap)
            if (index.erase(function.name)!=1) {
                error="incomplete standalone allocation family in selected runtime";
                return false;
            }
    }
	archive::SymbolIndex material;
	std::map<std::string,uint32_t> name_ids;
	std::vector<native::link::ArchiveSymbolRow> rows;
	if (device != Device::cpu)
	{
		material = archive::symbol_index(bytes,members);
		report.format = material.format;
		report.index_offset_bits = material.offset_bits;
		bool matching_architecture = true;
		const auto architecture = target_model::describe(target).architecture;
		for (const auto& file : candidates)
			if (file.architecture != architecture) matching_architecture = false;
		report.eligible = !darwin && matching_architecture && material.supported && !duplicate_providers &&
			members.size() <= UINT32_MAX && material.entries.size() <= UINT32_MAX;
		if (report.eligible)
			for (const auto& entry : material.entries)
				if (!provides(candidates[entry.member],entry.name)) {
					report.eligible = false;
					report.reason = "archive index entry has no definition in its named member";
					break;
				}
		if (!report.eligible)
		{
			report.fallback = true;
			if (report.reason.empty()) report.reason = darwin ? "Mach-O archives retain the original CPU member resolver" :
				!matching_architecture ? "archive member architecture retains the original CPU path and diagnostic" :
				duplicate_providers ? "duplicate archive providers retain original input-order CPU selection" :
				members.size() > UINT32_MAX ? "archive member identifiers exceed the device stage domain" :
				material.entries.size() > UINT32_MAX ? "archive name identifiers exceed the device stage domain" : material.reason;
		}
		else for (const auto& entry : material.entries)
		{
			const auto id = static_cast<uint32_t>(name_ids.size());
			name_ids.emplace(entry.name,id);
			rows.push_back(native::link::ArchiveSymbolRow{id,static_cast<uint32_t>(entry.member)});
		}
		report.candidates = rows.size();
	}
    ArchiveSelectionState local_selection;
    auto& selection=persistent && device==Device::cpu && target==target_model::Target::Linux ? *persistent : local_selection;
    auto& defined=selection.defined;
    auto& wanted=selection.wanted;
    // Each previously appended object is collected once across the ordered
    // input stream. Selected members below are already collected on insertion.
    for(;selection.object_prefix<objects.size();++selection.object_prefix) {
        ++report.prior_object_visits;
        collect(objects[selection.object_prefix],defined,wanted,report.prior_symbol_visits);
    }
    // A synthetic main reference is temporary, after existing real
    // references but before references from members selected in this archive.
    // Keeping it in persistent state would change later archive order.
    const size_t main_reference=implicit_main && !defined.count("_start") ? wanted.size() : SIZE_MAX;
    if(main_reference!=SIZE_MAX) wanted.emplace_back("main");
	if (report.eligible)
	{
		bool accelerated = true;
		for (size_t cursor = 0; cursor < wanted.size();)
		{
			const auto end = wanted.size();
			std::vector<uint32_t> queries;
			std::vector<size_t> positions;
			std::vector<size_t> selected(end-cursor,SIZE_MAX);
			if (accelerated) for (size_t at = cursor; at < end; ++at)
			{
				if (defined.count(wanted[at])) continue;
				const auto name = name_ids.find(wanted[at]);
				if (name != name_ids.end()) { queries.push_back(name->second); positions.push_back(at-cursor); }
			}
			if (!queries.empty())
			{
				report.attempted = true; ++report.rounds; report.queries += queries.size();
				const auto lookup = native::link::lookup_archive_members(rows,queries,device);
				if (!lookup || lookup.matches.size() != queries.size())
				{
					report.reason = lookup ? "archive lookup did not return its complete query batch" : lookup.error;
					if (device == Device::gpu) { error = path+": GPU archive lookup stage: "+report.reason; return false; }
					report.fallback = true; accelerated = false;
				}
				else
				{
					report.used = lookup.used;
					if (lookup.used == Device::gpu) report.gpu_queries += queries.size();
					else {
						report.cpu_queries += queries.size(); report.fallback = true;
						if (report.reason.empty()) report.reason = "automatic archive lookup selected CPU";
					}
					for (size_t query = 0; query < queries.size(); ++query)
						if (lookup.matches[query].found) {
							if (lookup.matches[query].member_id >= candidates.size()) {
								report.reason = "archive lookup selected an unavailable member";
								if (device == Device::gpu) { error = path+": GPU archive lookup stage: "+report.reason; return false; }
								report.fallback = true; accelerated = false;
								selected.assign(end-cursor,SIZE_MAX); break;
							}
							selected[positions[query]] = lookup.matches[query].member_id;
						}
				}
			}
			// Consume in the original queue order. An earlier extraction can satisfy
			// a later query; appended references are processed by the next wave.
			for (size_t at = cursor; at < end; ++at)
			{
				if (defined.count(wanted[at])) continue;
				auto member = selected[at-cursor];
				if (member == SIZE_MAX || !provides(candidates[member],wanted[at]))
				{
					++report.original_cpu_queries;
					report.fallback = true;
					if (report.reason.empty()) report.reason = "unindexed or unavailable query uses the original CPU lookup";
					const auto old = index.find(wanted[at]);
					if (old == index.end()) continue;
					member = old->second;
				}
				auto& file = candidates[member];
				collect(file,defined,wanted,report.selected_symbol_visits); objects.push_back(std::move(file)); ++report.selected_members;
			}
			cursor = end;
		}
		report.completed = true;
		return true;
	}
	for (size_t i = 0; i < wanted.size(); ++i)
	{
        ++report.wanted_visits;
		if (defined.count(wanted[i]))
			continue;
		++report.original_cpu_queries;
        ++report.index_lookups;
		const auto member = index.find(wanted[i]);
		if (member == index.end())
			continue;
        ++report.index_hits;
		auto& file = candidates[member->second];
		collect(file, defined, wanted,report.selected_symbol_visits);
		objects.push_back(std::move(file));
		++report.selected_members;
	}
    selection.object_prefix=objects.size();
    if(main_reference!=SIZE_MAX) {
        // Only selected-member references appended since this archive began
        // move; no traversal or copy of the old object prefix.
        report.synthetic_main_moves=wanted.size()-main_reference-1;
        wanted.erase(wanted.begin()+main_reference);
    }
	report.completed = true;
	return true;
}

} // namespace native::link
