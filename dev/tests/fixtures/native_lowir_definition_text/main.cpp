// SPDX-License-Identifier: Apache-2.0
#include "lowir/definition_text.h"
#include <cx/filesystem_path_native.hpp>

namespace {
using lowir::detail::DefinitionText;

bool copy(DefinitionText& stream, const char* path)
{
	std::FILE* file = std::fopen(path, "wb");
	if (!file)
		return false;
	const bool copied = stream.copy_to(file);
	return std::fclose(file) == 0 && copied;
}

// The running process must have a regular, already unlinked spill file.
// The fixture opens no other descriptors during this observation.
bool anonymous_file(uint64_t expected)
{
	for (unsigned fd = 3; fd < 128; ++fd)
	{
		const std::string path = "/proc/self/fd/" + std::to_string(fd);
		cx_fs_info status{};
		if (cx_fs_status(path.c_str(), path.size(), true, &status) == 0 && status.type == CX_FS_REGULAR &&
			status.links == 0 && status.size == expected && (status.permissions & 077) == 0)
			return true;
	}
	return false;
}

bool append_part(DefinitionText& stream, unsigned index, uint64_t& total)
{
	const auto path = "part" + std::to_string(index) + ".ir";
	std::FILE* part = std::fopen(path.c_str(), "rb");
	if (!part)
		return false;
	stream.append([&](std::string& out) {
		char chunk[8192];
		while (const auto count = std::fread(chunk, 1, sizeof chunk, part))
		{
			out.append(chunk, count);
			total += count;
		}
	});
	const bool complete = std::feof(part) && !std::ferror(part);
	return std::fclose(part) == 0 && complete;
}

int blocked()
{
	DefinitionText stream;
	stream.append([](std::string& out) { out.append(1 << 20, 'x'); });
	if (stream.empty() || copy(stream, "failed-spill.ir"))
		return 10;
	stream.append([](std::string& out) { out += "must not recover"; });
	return !copy(stream, "retry-spill.ir") ? 42 : 11;
}
}

int main(int argc, char** argv)
{
	if (argc == 2 && std::string(argv[1]) == "--blocked-spill")
		return blocked();
	uint64_t spilled = 0;
	{
		DefinitionText stream;
		if (!stream.empty() || !append_part(stream, 0, spilled) || stream.empty() ||
			!copy(stream, "native-small.ir"))
			return 1;
		if (!append_part(stream, 1, spilled) || !anonymous_file(spilled))
			return 2;
		if (!append_part(stream, 2, spilled) || !anonymous_file(spilled))
			return 3;
		uint64_t tail = 0;
		if (!append_part(stream, 3, tail) || !tail || !anonymous_file(spilled))
			return 4;
		if (!copy(stream, "native-ordered.ir"))
			return 5;
		stream.reorder({ 3, 2, 0, 1 });
		if (!copy(stream, "native-reordered.ir"))
			return 6;
		std::FILE* read_only = std::fopen("part0.ir", "rb");
		if (!read_only || stream.copy_to(read_only) || std::fclose(read_only))
			return 7;
		stream.reorder({ 4 });
		if (copy(stream, "bad-index.ir"))
			return 8;
	}
	return anonymous_file(spilled) ? 9 : 42;
}
