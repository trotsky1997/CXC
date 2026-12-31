// SPDX-License-Identifier: Apache-2.0
#include "native/target.h"

int main()
{
	using native::Target;
	struct Case
	{
		const char* text;
		Target expected;
	};
	const Case valid[] = {
		{"linux", Target::Linux},
		{"macos", Target::MacOS},
		{"wasm32-unknown-unknown", Target::Wasm32},
		{"wasm64-unknown-unknown", Target::Wasm64},
		{"wasm32-wasip1", Target::Wasi},
		{"wasm32-unknown-emscripten", Target::Emscripten},
		{"arm64-apple-macos11", Target::AArch64MacOS},
		{"aarch64-linux-gnu", Target::AArch64Linux},
		{"i386-linux-gnu", Target::I386Linux},
		{"darwin", Target::MacOS},
		{"osx", Target::MacOS},
		{"x86_64-apple-darwin23", Target::MacOS},
		{"x86_64-apple-macos14", Target::MacOS},
		{"x86_64-linux", Target::Linux},
		{"x86_64-unknown-linux-gnu", Target::Linux},
		{"x86_64-vendor-linux-musl", Target::Linux},
	};
	for (unsigned i = 0; i < sizeof(valid) / sizeof(valid[0]); ++i)
	{
		Target result = Target::Wasm64;
		if (!native::parse_target(valid[i].text, result) || result != valid[i].expected)
			return static_cast<int>(i + 1);
	}
	const std::string malformed[] = {
		"x86_64-linuxx",
		"x86_64-vendor-linuxx",
		"x86_64-vendor-win32",
		"x86_64-gnu",
		"x86_64-vendor--linux",
		"wasm128-unknown-unknown",
		"arm64-apple-macos10",
		std::string("x86_64-\0linux", 13),
	};
	for (unsigned i = 0; i < sizeof(malformed) / sizeof(malformed[0]); ++i)
	{
		Target result = Target::AArch64MacOS;
		if (native::parse_target(malformed[i], result) || result != Target::AArch64MacOS)
			return static_cast<int>(17 + i);
	}
	return 42;
}
