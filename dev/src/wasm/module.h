#pragma once

#include <vector>

#include "lowir/program.h"
#include "wasm/abi.h"

namespace wasm {

struct SourceAssembly;

struct Module
{
	std::vector<Signature> signatures;
	std::vector<ValueType> global_types{ ValueType::I32 };
	std::vector<bool> mutable_globals{ true };
	std::vector<Boundary> boundaries;
	std::vector<uint32_t> signature_types;
	std::vector<uint32_t> function_indices;
	std::vector<lowir::SymbolId> object_symbols;
	std::vector<lowir::SymbolId> alias_targets;
	std::vector<uint32_t> definition_types;
	std::vector<uint32_t> tag_types;
	std::vector<uint8_t> declared_functions;
	uint32_t memory_count = 1;
	uint32_t table_count = 1;
	ValueType address_type = ValueType::I32;
	bool wide_addresses() const { return address_type == ValueType::I64; }
	Op address_op(Op narrow, Op wide) const { return wide_addresses() ? wide : narrow; }
	std::vector<uint32_t> addresses;
	std::vector<lowir::SymbolId> definitions;
	uint32_t stack_floor = 0;
	uint32_t initializer = lowir::kNoId;
	bool relocatable = false;
	bool atomics = false;
	const SourceAssembly* source_assembly = nullptr;
	uint32_t assembly_global_symbol = lowir::kNoId;
	uint32_t stack_symbol = lowir::kNoId;
	uint32_t stack_low_symbol = lowir::kNoId;
	uint32_t table_symbol = lowir::kNoId;
	bool exception_regions = false;
	lowir::ExceptionAbi exception_abi = lowir::ExceptionAbi::Opaque;
	uint32_t personality_symbol = lowir::kNoId;
	uint32_t exception_context = lowir::kNoId;
	uint32_t exception_tag_symbol = lowir::kNoId;
	uint32_t exception_pair_type = lowir::kNoId;
	std::vector<lowir::NonlocalFunction> nonlocal_calls;
	std::vector<lowir::SymbolId> nonlocal_wrappers;
	uint32_t nonlocal_tag_symbol = lowir::kNoId;
	uint32_t nonlocal_tag_index = lowir::kNoId;
	uint32_t nonlocal_pair_type = lowir::kNoId;
	lowir::NonlocalFunction nonlocal_function(lowir::SymbolId id) const
	{
		return nonlocal_calls.empty() ? lowir::NonlocalFunction::None : nonlocal_calls[id];
	}
};

void prepare_module(const lowir::Program& program, Module& module);
void validate_function(const Function& function, const Signature& signature, const Module& module);
void dump_module(const lowir::Program& program, const Module& module, std::string& output);
void dump_function(
	const Function& function, const lowir::Program& program, lowir::SymbolId symbol, std::string& output);

} // namespace wasm
