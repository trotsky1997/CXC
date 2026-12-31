#include "target/target.h"

namespace target {

// Only a literal or a spelling from the target model supplies the key.
// Read the input as counted bytes. A NUL in a vendor is part of its name.
static bool matches(const char* bytes, std::size_t size, std::size_t start,
                    const char* key, bool exact) noexcept
{
	if (start > size)
		return false;
	std::size_t i = 0;
	while (key[i] != '\0')
	{
		if (i == size - start || bytes[start + i] != key[i])
			return false;
		++i;
	}
	return !exact || i == size - start;
}

bool parse(const std::string& text, Target& result)
{
	const char* bytes = text.data();
	const std::size_t size = text.size();

	// Apple Silicon accepts a finite set of complete deployment targets.
	std::size_t prefix = 0;
	if (matches(bytes, size, 0, "arm64-apple-", false))
		prefix = sizeof("arm64-apple-") - 1;
	else if (matches(bytes, size, 0, "aarch64-apple-", false))
		prefix = sizeof("aarch64-apple-") - 1;
	if (prefix != 0)
	{
		if (!matches(bytes, size, prefix, "macos", true) && !matches(bytes, size, prefix, "macos11", true) &&
			!matches(bytes, size, prefix, "macos11.0", true) && !matches(bytes, size, prefix, "macos11.0.0", true) &&
			!matches(bytes, size, prefix, "darwin", true) && !matches(bytes, size, prefix, "darwin20", true))
			return false;
		result = Target::AArch64MacOS;
		return true;
	}
	if (matches(bytes, size, 0, spelling(Target::AArch64Linux), true) ||
		matches(bytes, size, 0, "aarch64-unknown-linux-gnu", true))
	{
		result = Target::AArch64Linux;
		return true;
	}
	if (matches(bytes, size, 0, spelling(Target::I386Linux), true) ||
		matches(bytes, size, 0, "i686-linux-gnu", true) || matches(bytes, size, 0, "i386-unknown-linux-gnu", true))
	{
		result = Target::I386Linux;
		return true;
	}
	if (matches(bytes, size, 0, spelling(Target::Wasm32), true))
	{
		result = Target::Wasm32;
		return true;
	}
	if (matches(bytes, size, 0, spelling(Target::Wasm64), true))
	{
		result = Target::Wasm64;
		return true;
	}
	if (matches(bytes, size, 0, spelling(Target::Wasi), true))
	{
		result = Target::Wasi;
		return true;
	}
	if (matches(bytes, size, 0, spelling(Target::Emscripten), true))
	{
		result = Target::Emscripten;
		return true;
	}
	if (matches(bytes, size, 0, "macos", true) || matches(bytes, size, 0, "darwin", true) ||
		matches(bytes, size, 0, "osx", true) || matches(bytes, size, 0, "x86_64-apple-darwin", false) ||
		matches(bytes, size, 0, "x86_64-apple-macos", false))
	{
		result = Target::MacOS;
		return true;
	}
	if (!matches(bytes, size, 0, "linux", true))
	{
		if (!matches(bytes, size, 0, "x86_64-", false))
			return false;
		// The first "linux" must begin the kernel component. Stop early
		// if that text occurs inside the one permitted vendor component.
		const std::size_t start = sizeof("x86_64-") - 1;
		std::size_t at = start;
		while (at < size && bytes[at] != '-')
		{
			if (matches(bytes, size, at, "linux", false))
			{
				if (at != start)
					return false;
				break;
			}
			++at;
		}
		if (at < size && bytes[at] == '-')
			++at;
		if (!matches(bytes, size, at, "linux", true) && !matches(bytes, size, at, "linux-", false))
			return false;
	}
	result = Target::Linux;
	return true;
}

} // namespace target
