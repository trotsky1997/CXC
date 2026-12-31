// SPDX-License-Identifier: Apache-2.0
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

static bool verify(const fs::path& input, const char* expected, int error)
{
	std::error_code ec(22, std::system_category());
	const fs::path value = fs::weakly_canonical(input, ec);
	if (ec.value() != error || value.native() != expected)
		return false;
	try
	{
		const fs::path throwing = fs::weakly_canonical(input);
		return !error && throwing.native() == expected;
	}
	catch (const fs::filesystem_error& failure)
	{
		return error && failure.code() == ec && failure.path1().native() == input.native() &&
			failure.path2().empty();
	}
}

int main(int argc, char** argv)
{
	if (argc <= 1 || (argc - 1) % 3 != 0)
		return 1;
	for (int i = 1; i < argc; i += 3)
	{
		int error = 0;
		const char* text = argv[i + 2];
		while (*text)
			error = error * 10 + *text++ - '0';
		if (!verify(argv[i], argv[i + 1], error))
			return 50 + (i - 1) / 3;
	}
#if !__STDC_HOSTED__
	// The selected counted-path contract refuses embedded NUL, even when
	// the portion preceding it names an existing file.
	if (!verify(fs::path(std::string("tree/file\0suffix", 16)), "", 22))
		return 2;
#endif
	return 42;
}
