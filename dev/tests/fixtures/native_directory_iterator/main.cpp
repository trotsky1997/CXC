// SPDX-License-Identifier: Apache-2.0
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

namespace {
unsigned open_count()
{
	unsigned count = 0;
	for (const auto& item : fs::directory_iterator("/proc/self/fd"))
		if (!item.path().empty())
			++count;
	return count;
}

bool rejected(const fs::path& path, std::errc reason)
{
	std::error_code ec;
	const fs::directory_iterator iterator(path, ec);
	if (iterator != fs::directory_iterator() || ec != reason)
		return false;
	try
	{
		const fs::directory_iterator unexpected(path);
	}
	catch (const fs::filesystem_error& failure)
	{
		return failure.code() == reason && failure.path1() == path;
	}
	return false;
}

bool controls()
{
	const fs::directory_iterator end;
	std::error_code ec;
	fs::directory_iterator missing("absent", ec);
	if (!ec || missing != end)
		return false;
	fs::directory_iterator empty("empty", ec);
	if (ec || empty != end || !fs::is_empty("empty") || fs::is_empty("tree"))
		return false;
	if (!rejected("absent", std::errc::no_such_file_or_directory) ||
		!rejected("tree/file", std::errc::not_a_directory))
		return false;
#if !__STDC_HOSTED__
	if (!rejected(fs::path(std::string("tree\0bad", 8)), std::errc::invalid_argument))
		return false;
#endif
	unsigned seen = 0;
	for (const auto& item : fs::directory_iterator("alias"))
	{
		if (item.path().parent_path() != fs::path("alias"))
			return false;
		const auto name = item.path().filename().native();
		if (name == "file" && item.is_regular_file() && item.file_size() == 4 && item.hard_link_count() == 2)
			seen |= 1;
		else if (name == "hard" && !item.is_symlink() && item.hard_link_count() == 2)
			seen |= 2;
		else if (name == "link" && item.is_symlink() && item.is_regular_file())
			seen |= 4;
		else if (name == "dangling" && item.is_symlink() && !item.exists())
			seen |= 8;
		else if (name == "sub" && item.is_directory())
			seen |= 16;
		else if (name == std::string(255, 'q'))
			seen |= 32;
		else if (name == "raw-\xff")
			seen |= 64;
		else
			return false;
	}
	return seen == 127;
}

bool ownership()
{
	const auto before = open_count();
	for (unsigned i = 0; i < 32; ++i)
	{
		fs::directory_iterator first("tree");
		auto copy = first;
		if (open_count() != before + 1 || copy != first)
			return false;
		const fs::path saved = copy->path();
		const auto previous = copy++;
		if (previous->path() != saved || copy->path() == saved || copy != first)
			return false;
		first = fs::directory_iterator();
		if (open_count() != before + 1)
			return false;
		if (i % 2)
		{
			std::error_code ec;
			while (copy != fs::directory_iterator())
			{
				copy.increment(ec);
				if (ec)
					return false;
			}
			if (open_count() != before)
				return false;
		}
	}
	return open_count() == before;
}

bool complete()
{
	unsigned char seen[65536] = {};
	unsigned count = 0;
	for (const auto& item : fs::directory_iterator("many"))
	{
		const auto name = item.path().filename().native();
		if (name.size() != 5)
			return false;
		unsigned value = 0;
		for (char c : name)
		{
			if (c < '0' || c > '9')
				return false;
			value = value * 10 + (c - '0');
		}
		if (value >= 65536 || seen[value])
			return false;
		seen[value] = 1;
		++count;
	}
	return count == 65536;
}
}

int main()
{
	if (!controls())
		return 1;
	if (!ownership())
		return 2;
	if (!complete())
		return 3;
	return 42;
}
