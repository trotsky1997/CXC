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
		{"arm64-apple-macos", Target::AArch64MacOS},
		{"arm64-apple-macos11.0", Target::AArch64MacOS},
		{"arm64-apple-macos11.0.0", Target::AArch64MacOS},
		{"arm64-apple-darwin", Target::AArch64MacOS},
		{"arm64-apple-darwin20", Target::AArch64MacOS},
		{"aarch64-apple-macos", Target::AArch64MacOS},
		{"aarch64-apple-macos11", Target::AArch64MacOS},
		{"aarch64-apple-macos11.0", Target::AArch64MacOS},
		{"aarch64-apple-macos11.0.0", Target::AArch64MacOS},
		{"aarch64-apple-darwin", Target::AArch64MacOS},
		{"aarch64-apple-darwin20", Target::AArch64MacOS},
		{"i686-linux-gnu", Target::I386Linux},
		{"i386-unknown-linux-gnu", Target::I386Linux},
		{"aarch64-unknown-linux-gnu", Target::AArch64Linux},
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
	// Existing counted inputs permit opaque vendor bytes and arbitrary
	// deployment suffixes. Neither case is a NUL-terminated input API.
	Target out = Target::Wasm32;
	if (!native::parse_target(std::string("x86_64-v\0x-linux", 16), out) || out != Target::Linux)
		return 90;
	if (!native::parse_target(std::string("x86_64-apple-macos\0x", 20), out) || out != Target::MacOS)
		return 91;
	if (!native::parse_target("x86_64--linux-", out) || out != Target::Linux)
		return 92;
	const std::string vendor(4096, 'v');
	if (!native::parse_target("x86_64-" + vendor + "-linux-gnu", out) || out != Target::Linux)
		return 93;
	const std::string malformed[] = {
		"",
		"x86_64-",
		"x86_64--",
		"x86_64-lin",
		"x86_64-linuxvendor-linux",
		"x86_64-fo linux-linux",
		"x86_64-vendor-linux/",
		"arm64-apple-macos11.",
		"aarch64-apple-macos11.0.1",
		"aarch64-apple-darwin19",
		std::string("linux\0", 6),
		std::string("x86_64-linux\0", 13),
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
			return static_cast<int>(60 + i);
	}
	return 42;
}
