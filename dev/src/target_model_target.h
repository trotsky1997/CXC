#pragma once

#include <cstdint>

// The shared target identity is independent of the full model algorithms.
namespace target_model {

enum class Target : std::uint8_t
{
	Linux,
	MacOS,
	Wasm32,
	Wasi,
	Emscripten,
	AArch64Linux,
	AArch64MacOS,
	I386Linux,
	Wasm64
};

} // namespace target_model
