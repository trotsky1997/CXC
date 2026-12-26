#pragma once

#include <cstdint>

// Exact target vocabulary records shared with the existing target model.
namespace target_model {

enum class MemberFunctionTag : std::uint8_t
{
	Function,
	Adjustment
};

struct CxxAbi
{
	std::uint8_t word_bytes;
	MemberFunctionTag member_function_tag;
	bool indirect_member_function;
	bool structor_returns_this;
	std::uint8_t guard_bytes;
};

enum class ByteOrder : std::uint8_t
{
	Little,
	Big
};

enum class ExtendedFloat : std::uint8_t
{
	X87,
	Binary64,
	Binary128
};

struct DataLayout
{
	std::uint8_t pointer_bytes;
	std::uint8_t long_bytes;
	std::uint8_t long_double_bytes;
	std::uint8_t long_double_alignment;
	ExtendedFloat long_double_format;
	ByteOrder byte_order;
};

struct OptimizationModel
{
	bool scaled_memory_operands;
	bool locals_survive_calls;
	bool floating_literal_loads;
	bool packed_i32_multiply;
	// The vector registers that hold floating values in a loop (a Wasm
	// engine's are its host's; SSE2's sixteen are the smaller bank).
	std::uint8_t floating_registers;
	// Two adjacent float stores are worth one eight-byte store of a lane pair,
	// so that a later eight-byte copy of the pair forwards from one store
	// (AArch64's stp already writes the pair at once; a Wasm engine's code is
	// counted in instructions).
	bool pairs_float_stores;
};

} // namespace target_model
