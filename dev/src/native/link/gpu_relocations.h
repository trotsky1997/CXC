#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace native {
namespace link {

enum class RelocationDevice { cpu, gpu, automatic };
enum class RelocationArchitecture { x86_64, aarch64 };

// A resolved ELF64 relocation. Type is the real relocation number in the
// selected architecture's ELF namespace.
// symbol_value is the final numeric address, including for PLT32.
struct ResolvedRelocation
{
	std::uint64_t offset;
	std::uint64_t symbol_value;
	std::int64_t addend;
	std::uint32_t type;
};

struct NativeRelocationResult
{
	RelocationDevice used = RelocationDevice::cpu;
	std::string error;
	explicit operator bool() const noexcept { return error.empty(); }
};

// Apply x86-64 R_X86_64_64/32/32S/PC32/PLT32/PC64, or AArch64 ABS64/ABS32/PREL32/PREL64/CALL26/JUMP26 and matching adjacent ADRP/ADD pairs.
// section_address is the numeric address of section byte zero. Records may
// be unordered. Overlapping or out-of-bounds writes fail without changing
// section. No object-file symbol lookup or executable memory is involved.
// Automatic device selection and explicit GPU errors follow the stage dispatcher.
NativeRelocationResult apply_native_relocations(
	std::vector<std::uint8_t>& section,
	const std::vector<ResolvedRelocation>& relocations,
	std::uint64_t section_address,
	RelocationDevice requested,
	RelocationArchitecture architecture = RelocationArchitecture::x86_64);

} // namespace link
} // namespace native
