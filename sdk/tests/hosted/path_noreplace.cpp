// SPDX-License-Identifier: Apache-2.0
#include <filesystem>
#include <fstream>

int main()
{
	namespace fs = std::filesystem;
	const fs::path file = u8"wide \u03bb.safetensors";
	using io = std::ios;
	constexpr auto flags = io::binary | io::noreplace;
	{
		std::ofstream output(file, flags);
		if (!output.write("value", 5))
			return 1;
	}
	if (std::ofstream(file, flags) || std::fstream(file, io::in | io::out | io::trunc | flags))
		return 2;
	if (fs::file_size(file) != 5 || std::ifstream(file).get() != 'v')
		return 3;
	// "w+bx" needs all four mode characters plus the terminating null.
	std::fstream both(fs::path(u8"new \u03bb.tmp"), io::in | io::out | io::trunc | flags);
	if (!both.put('Z'))
		return 4;
	both.seekg(0);
	return both.get() == 'Z' ? 0 : 5;
}
