#include "../native/link/gpu_relocations.h"
#include "../native/object/object_file.h"
#include "../aarch64/link.h"
#include "relocation.hpp"
#include "aarch64_branch_relocation.hpp"
#include "aarch64_branch_relocation_cuda.hpp"
#include "aarch64_address_pair_relocation.hpp"
#include "aarch64_conditional_relocation.hpp"
#include "aarch64_literal_relocation.hpp"
#include <map>
#include <algorithm>

#include <utility>

namespace native {
namespace link {
namespace {

bool to_stage_device(RelocationDevice device, cxc::gpu_compile::Device& out)
{
	using cxc::gpu_compile::Device;
	switch (device)
	{
	case RelocationDevice::cpu: out = Device::cpu; return true;
	case RelocationDevice::gpu: out = Device::gpu; return true;
	case RelocationDevice::automatic: out = Device::automatic; return true;
	}
	return false;
}

RelocationDevice from_stage_device(cxc::gpu_compile::Device device)
{
	switch (device)
	{
	case cxc::gpu_compile::Device::cpu: return RelocationDevice::cpu;
	case cxc::gpu_compile::Device::gpu: return RelocationDevice::gpu;
	case cxc::gpu_compile::Device::automatic: return RelocationDevice::automatic;
	}
	return RelocationDevice::cpu;
}

} // namespace

NativeRelocationResult apply_native_relocations(
	std::vector<std::uint8_t>& section,
	const std::vector<ResolvedRelocation>& relocations,
	std::uint64_t section_address,
	RelocationDevice requested,
	RelocationArchitecture architecture)
{
	NativeRelocationResult result;
	cxc::gpu_compile::Device device;
	if (!to_stage_device(requested, device))
	{
		result.error = "invalid relocation device";
		return result;
	}
	if (architecture != RelocationArchitecture::x86_64 && architecture != RelocationArchitecture::aarch64)
	{
		result.error = "unsupported relocation architecture";
		return result;
	}

	std::vector<cxc::gpu_compile::RelocationInput> inputs;
	std::vector<cxc::gpu_compile::AArch64BranchRelocationInput> branches;
    std::vector<cxc::gpu_compile::AArch64AddressPairRelocationInput> address_pairs;
    std::vector<cxc::gpu_compile::AArch64ConditionalRelocationInput> conditionals;
    std::vector<cxc::gpu_compile::AArch64LiteralRelocationInput> literals;
    std::map<std::uint64_t,const ResolvedRelocation*> positions;
    if (architecture == RelocationArchitecture::aarch64)
        for (const auto& relocation : relocations) positions.emplace(relocation.offset, &relocation);
	inputs.reserve(relocations.size());
	for (const ResolvedRelocation& relocation : relocations)
    {
        if (architecture == RelocationArchitecture::aarch64 &&
            (relocation.type == aarch64::AdrPrelPage21 || relocation.type == aarch64::AddLo12)) {
            const bool page = relocation.type == aarch64::AdrPrelPage21;
            if ((page && relocation.offset > UINT64_MAX - 4) || (!page && relocation.offset < 4)) {
                result.error = "missing adjacent AArch64 address-pair relocation"; return result;
            }
            const auto match = positions.find(page ? relocation.offset + 4 : relocation.offset - 4);
            if (match == positions.end() || match->second->type != (page ? aarch64::AddLo12 : aarch64::AdrPrelPage21) ||
                match->second->symbol_value != relocation.symbol_value || match->second->addend != relocation.addend) {
                result.error = "missing matching AArch64 address-pair relocation"; return result;
            }
            if (page) address_pairs.push_back({relocation.symbol_value, relocation.offset, relocation.addend});
            continue;
        }
        if(architecture==RelocationArchitecture::aarch64 &&
           (relocation.type==aarch64::LdPrelLo19 || relocation.type==aarch64::AdrPrelLo21)) {
            literals.push_back({relocation.symbol_value,relocation.offset,relocation.addend,
                relocation.type==aarch64::LdPrelLo19?cxc::gpu_compile::AArch64LiteralRelocationKind::ld_prel_lo19:
                    cxc::gpu_compile::AArch64LiteralRelocationKind::adr_prel_lo21});
            continue;
        }
        if(architecture==RelocationArchitecture::aarch64 &&
           (relocation.type==aarch64::CondBranch19 || relocation.type==aarch64::TestBranch14)) {
            conditionals.push_back({relocation.symbol_value,relocation.offset,relocation.addend,
                relocation.type==aarch64::CondBranch19?cxc::gpu_compile::AArch64ConditionalRelocationKind::condbr19:
                    cxc::gpu_compile::AArch64ConditionalRelocationKind::tstbr14});
            continue;
        }
        if(architecture==RelocationArchitecture::aarch64 &&
           (relocation.type==aarch64::Call26 || relocation.type==aarch64::Jump26)) {
            branches.push_back({relocation.symbol_value,relocation.offset,relocation.addend,
                relocation.type==aarch64::Call26?cxc::gpu_compile::AArch64BranchRelocationKind::call26:
                    cxc::gpu_compile::AArch64BranchRelocationKind::jump26});
            continue;
        }
		cxc::gpu_compile::RelocationInput input;
		input.symbol_value = relocation.symbol_value;
		input.place_offset = relocation.offset;
		input.addend = relocation.addend;
		if (architecture == RelocationArchitecture::aarch64)
		{
			switch (relocation.type)
			{
			case aarch64::Abs64:
				input.kind = cxc::gpu_compile::RelocationKind::absolute64;
				break;
			case aarch64::Abs32:
                input.kind = cxc::gpu_compile::RelocationKind::absolute32;
                break;
			case aarch64::Prel32:
				input.kind = cxc::gpu_compile::RelocationKind::signed_pc_relative32;
				break;
			case aarch64::Prel64:
				input.kind = cxc::gpu_compile::RelocationKind::pc_relative64;
				break;
			default:
				result.error = "unsupported AArch64 relocation type " + std::to_string(relocation.type);
				return result;
			}
		}
		else switch (relocation.type)
		{
		case object::R_X86_64_64:
			input.kind = cxc::gpu_compile::RelocationKind::absolute64;
			break;
		case object::R_X86_64_32:
            input.kind = cxc::gpu_compile::RelocationKind::absolute32;
            break;
        case object::R_X86_64_32S:
            input.kind = cxc::gpu_compile::RelocationKind::signed_absolute32;
            break;
		case object::R_X86_64_PC32:
		case object::R_X86_64_PLT32:
			input.kind = cxc::gpu_compile::RelocationKind::signed_pc_relative32;
			break;
		case object::R_X86_64_PC64:
			input.kind = cxc::gpu_compile::RelocationKind::pc_relative64;
			break;
		default:
			result.error = "unsupported relocation type " + std::to_string(relocation.type);
			return result;
		}
		inputs.push_back(input);
	}

	if(!branches.empty() || !address_pairs.empty() || !conditionals.empty() || !literals.empty()) {
		std::vector<std::pair<std::uint64_t,std::uint64_t>> ranges;
		const auto add_range=[&](std::uint64_t offset,std::uint64_t width) {
			if(offset>section.size() || width>section.size()-offset)return false;
			ranges.emplace_back(offset,offset+width);return true;
		};
		for(const auto& input:inputs)
			if(!add_range(input.place_offset,(input.kind==cxc::gpu_compile::RelocationKind::absolute64 || input.kind==cxc::gpu_compile::RelocationKind::pc_relative64)?8:4))
				{result.error="AArch64 relocation exceeds section";return result;}
		for(const auto& branch:branches)
			if(!add_range(branch.place_offset,4))
				{result.error="AArch64 branch relocation exceeds section";return result;}
        for(const auto& pair:address_pairs)
            if(!add_range(pair.place_offset,8)) {result.error="AArch64 address pair exceeds section";return result;}
        for(const auto& literal:literals)
            if(!add_range(literal.place_offset,4)) {result.error="AArch64 literal relocation exceeds section";return result;}
        for(const auto& branch:conditionals)
            if(!add_range(branch.place_offset,4)) {result.error="AArch64 conditional branch exceeds section";return result;}
		std::sort(ranges.begin(),ranges.end());
		for(std::size_t i=1;i<ranges.size();++i)if(ranges[i].first<ranges[i-1].second)
			{result.error="overlapping AArch64 relocations";return result;}
		auto apply_all=[&](cxc::gpu_compile::Device selected,std::vector<std::uint8_t>& scratch,std::string& error) {
			if(!inputs.empty()) {
				auto numeric=cxc::gpu_compile::relocate(inputs,scratch.size(),selected,section_address);
				if(!numeric) {error=numeric.error;return false;}
				if(!cxc::gpu_compile::apply_relocation_patches(scratch,numeric.value,error))return false;
			}
			if(selected==cxc::gpu_compile::Device::gpu) {
#if defined(CXC_GPU_CUDA)
				if(!branches.empty() && !cxc::gpu_compile::apply_aarch64_branch_relocations_gpu(scratch,branches,section_address,error)) return false;
                if(!conditionals.empty()) {
                    auto patches=cxc::gpu_compile::relocate_aarch64_conditionals_gpu(conditionals,scratch,section_address);
                    if(!patches){error=patches.error;return false;}
                    if(!cxc::gpu_compile::apply_relocation_patches(scratch,patches.value,error))return false;
                }
                if(!literals.empty()) {
                    auto patches=cxc::gpu_compile::relocate_aarch64_literals_gpu(literals,scratch,section_address);
                    if(!patches){error=patches.error;return false;}
                    if(!cxc::gpu_compile::apply_relocation_patches(scratch,patches.value,error))return false;
                }
                if(address_pairs.empty()) return true;
                auto patches=cxc::gpu_compile::relocate_aarch64_address_pairs_gpu(address_pairs,scratch,section_address);
                if(!patches) {error=patches.error;return false;}
                return cxc::gpu_compile::apply_relocation_patches(scratch,patches.value,error);
#else
				error="CUDA AArch64 branch relocation unavailable";return false;
#endif
			}
			if(!branches.empty() && !cxc::gpu_compile::apply_aarch64_branch_relocations(scratch,branches,section_address,error)) return false;
            if(!conditionals.empty() && !cxc::gpu_compile::apply_aarch64_conditional_relocations(scratch,conditionals,section_address,error))return false;
            if(!literals.empty() && !cxc::gpu_compile::apply_aarch64_literal_relocations(scratch,literals,section_address,error))return false;
            return address_pairs.empty() || cxc::gpu_compile::apply_aarch64_address_pair_relocations(scratch,address_pairs,section_address,error);
		};
		using cxc::gpu_compile::Device;
		auto selected=device==Device::automatic?Device::gpu:device;
		std::vector<std::uint8_t> scratch(section);
		if(!apply_all(selected,scratch,result.error)) {
			if(device!=Device::automatic)return result;
			selected=Device::cpu;scratch=section;result.error.clear();
			if(!apply_all(selected,scratch,result.error))return result;
		}
		result.used=from_stage_device(selected);
		result.error.clear();
		section.swap(scratch);
		return result;
	}
	// The dispatcher owns device selection and GPU fallback policy.
	auto outcome = cxc::gpu_compile::relocate(inputs, section.size(), device, section_address);
	result.used = from_stage_device(outcome.used);
	if (!outcome)
	{
		result.error = std::move(outcome.error);
		return result;
	}

	// Commit only after patch application succeeds, including all range checks.
	std::vector<std::uint8_t> updated(section);
	if (!cxc::gpu_compile::apply_relocation_patches(updated, outcome.value, result.error))
	{
		if (result.error.empty())
			result.error = "relocation patch application failed";
		return result;
	}
	result.error.clear();
	section.swap(updated);
	return result;
}

} // namespace link
} // namespace native
