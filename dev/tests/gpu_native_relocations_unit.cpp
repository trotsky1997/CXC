#include "../src/native/link/gpu_relocations.h"
#include "../src/native/object/object_file.h"

#include <cassert>
#include <cstdint>
#include <vector>

namespace {

using native::link::apply_native_relocations;
using native::link::RelocationDevice;
using native::link::ResolvedRelocation;
using namespace native::object;

void test_resolved_relocations()
{
	std::vector<std::uint8_t> section(24, 0xaa);
	const std::vector<ResolvedRelocation> records = {
		{16, 0x1008, -4, R_X86_64_PLT32},
		{0, 0x1122334455667788ull, 2, R_X86_64_64},
		{8, 0x1020, -4, R_X86_64_PC32}
	};
	const auto result = apply_native_relocations(section, records, 0x1000, RelocationDevice::cpu);
	assert(result);
	assert(result.used == RelocationDevice::cpu);
	const std::vector<std::uint8_t> expected = {
		0x8a, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11,
		0x14, 0, 0, 0, 0xaa, 0xaa, 0xaa, 0xaa,
		0xec, 0xff, 0xff, 0xff, 0xaa, 0xaa, 0xaa, 0xaa
	};
	assert(section == expected);
}

void test_atomic_errors()
{
	std::vector<std::uint8_t> section(16, 0x55);
	const auto original = section;
	std::vector<ResolvedRelocation> records = {
		{0, 1, 0, R_X86_64_64}, {4, 0, 0, R_X86_64_PC32}
	};
	auto result = apply_native_relocations(section, records, 0, RelocationDevice::cpu);
	assert(!result && section == original);

	records[1] = ResolvedRelocation{14, 0, 0, R_X86_64_64};
	result = apply_native_relocations(section, records, 0, RelocationDevice::cpu);
	assert(!result && section == original);

	records[1] = ResolvedRelocation{8, 0x100000000ull, 0, R_X86_64_PC32};
	result = apply_native_relocations(section, records, 0, RelocationDevice::cpu);
	assert(!result && section == original);

	records[1] = ResolvedRelocation{8, 0, 0, R_X86_64_GOTPCREL};
	result = apply_native_relocations(section, records, 0, RelocationDevice::cpu);
	assert(!result && section == original);
}

void test_device_dispatch()
{
	const std::vector<ResolvedRelocation> records = {{0, 42, 0, R_X86_64_64}};
	std::vector<std::uint8_t> cpu(8, 0), automatic(8, 0), gpu(8, 0);
	const auto cpu_result = apply_native_relocations(cpu, records, 0, RelocationDevice::cpu);
	const auto auto_result = apply_native_relocations(automatic, records, 0, RelocationDevice::automatic);
	assert(cpu_result && auto_result && cpu == automatic);
	assert(auto_result.used == RelocationDevice::cpu || auto_result.used == RelocationDevice::gpu);
	const auto gpu_result = apply_native_relocations(gpu, records, 0, RelocationDevice::gpu);
	if (gpu_result)
	{
		assert(gpu_result.used == RelocationDevice::gpu);
		assert(gpu == cpu);
	}
	else
		assert(gpu == std::vector<std::uint8_t>(8, 0));
}

} // namespace

int main()
{
	test_resolved_relocations();
	test_atomic_errors();
	test_device_dispatch();
}
