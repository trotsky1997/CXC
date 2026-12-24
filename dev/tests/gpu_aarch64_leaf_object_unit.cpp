#include "../src/aarch64/backend.h"
#include "../src/native/object/gpu_leaf.h"
#include "../src/aarch64/error.h"
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {
using namespace lowir;
namespace obj = native::object;
using Device = cxc::gpu_compile::Device;

void require(bool condition)
{
	if (!condition)
		std::abort();
}

uint32_t word(const std::vector<uint8_t>& bytes, size_t offset)
{
	require(offset <= bytes.size() && bytes.size() - offset >= 4);
	return uint32_t(bytes[offset]) | uint32_t(bytes[offset + 1]) << 8 |
		uint32_t(bytes[offset + 2]) << 16 | uint32_t(bytes[offset + 3]) << 24;
}

uint32_t find_symbol(const obj::ObjectFile& object, const char* name)
{
	for (uint32_t i = 1; i < object.symbols.size(); ++i)
		if (std::strcmp(object.symbol_name(i), name) == 0)
			return i;
	std::abort();
}

uint32_t find_section(const obj::ObjectFile& object, const char* name)
{
	for (uint32_t i = 1; i < object.sections.size(); ++i)
		if (std::strcmp(object.string(object.sections[i].name), name) == 0)
			return i;
	std::abort();
}

void check_function(const obj::ObjectFile& object, const char* name)
{
	const auto id = find_symbol(object, name);
	const auto& symbol = object.symbols[id];
	require(symbol.type == obj::SymbolType::Function);
	require(symbol.section != obj::kUndefinedSection && symbol.section < object.sections.size());
	const auto& text = object.sections[symbol.section];
	require(text.kind == obj::SectionKind::Text);
	require(symbol.size >= 4 && symbol.size % 4 == 0);
	require(symbol.value <= text.bytes.size() && symbol.size <= text.bytes.size() - symbol.value);
	require(word(text.bytes, symbol.value + symbol.size - 4) == 0xd65f03c0u);
}

void check_unwind(const obj::ObjectFile& object, uint32_t symbol_id)
{
	const auto& symbol = object.symbols[symbol_id];
	const auto& eh = object.sections[find_section(object, ".eh_frame")];
	bool found = false;
	for (const auto& relocation : eh.relocations)
	{
		const auto& target = object.symbols.at(relocation.symbol);
		if (target.section != symbol.section || relocation.addend != static_cast<int64_t>(symbol.value))
			continue;
		// FDE initial location is followed by its four-byte range.
		require(word(eh.bytes, relocation.offset + 4) == symbol.size);
		found = true;
	}
	require(found);
}

void check_layout(const obj::ObjectFile& object)
{
	require(object.architecture == target_model::Architecture::AArch64);
	check_function(object, "leaf_constant");
	check_function(object, "leaf_add");
	check_unwind(object, find_symbol(object, "leaf_constant"));
	check_unwind(object, find_symbol(object, "leaf_add"));
}
}

int main()
{
	// Construct the same LowIR function bodies used by the native compiler.
	Program program;
	program.target = target_model::Target::LinuxAArch64;
	program.explicit_target = true;
	const auto constant_name = program.names.intern("leaf_constant", 13);
	const auto add_name = program.names.intern("leaf_add", 8);
	Symbol constant_symbol{};
	constant_symbol.name = constant_name;
	constant_symbol.kind = SymbolKind::FunctionDefinition;
	constant_symbol.detail = 0;
	constant_symbol.metadata.binding = ir_model::SBM_GLOBAL;
	Symbol add_symbol = constant_symbol;
	add_symbol.name = add_name;
	add_symbol.detail = 1;
	program.symbols.push_back(constant_symbol);
	program.symbols.push_back(add_symbol);
	program.order.push_back(0);
	program.order.push_back(1);
	Signature constant_signature{};
	Signature add_signature{};
	constant_signature.parameter_count = 0;
	add_signature.first_parameter = 0;
	add_signature.parameter_count = 2;
	program.signatures.push_back(constant_signature);
	program.signatures.push_back(add_signature);
	Parameter parameter{};
	parameter.pass = ir_model::PPM_DIRECT;
	program.parameters.push_back(parameter);
	program.parameters.push_back(parameter);
	Function constant{};
	constant.signature = 0;
	constant.body.reset(new FunctionBody{});
	Function add{};
	add.signature = 1;
	add.body.reset(new FunctionBody{});
	// The fixtures use the standard LowIR construction helpers.
	constant.body->blocks.resize(1);
	constant.body->layout.push_back(0);
	add.body->blocks.resize(1);
	add.body->layout.push_back(0);
	Instruction ret{};
	ret.op = Opcode::Return;
	ret.next = kNoId;
	constant.body->instructions.push_back(ret);
	constant.body->blocks[0].first = 0;
	add.body->instructions.push_back(ret);
	add.body->blocks[0].first = 0;
	program.functions.push_back(std::move(constant));
	program.functions.push_back(std::move(add));
	obj::ObjectFile cpu;
	aarch64::CompileStats cpu_stats;
	aarch64::compile_object(program, cpu, 0, false, nullptr, false, false, false, false, false, false, true,
		Device::cpu, &cpu_stats);
	check_layout(cpu);
	require(cpu_stats.leaf_gpu == 0);
	obj::ObjectFile automatic;
	aarch64::CompileStats auto_stats;
	aarch64::compile_object(program, automatic, 0, false, nullptr, false, false, false, false, false, false, true,
		Device::automatic, &auto_stats);
	check_layout(automatic);
#ifndef CXC_GPU_CUDA
	require(auto_stats.leaf_gpu == 0 && auto_stats.leaf_fallback == 2);
	for (const auto& report : auto_stats.leaves)
		require(!report.emitted && !report.reason.empty());
	obj::ObjectFile required;
	bool failed = false;
	try
	{
		aarch64::compile_object(program, required, 0, false, nullptr, false, false, false, false, false, false, true,
			Device::gpu);
	}
	catch (const aarch64::AArch64Error&)
	{
		failed = true;
	}
	require(failed);
#endif
}
