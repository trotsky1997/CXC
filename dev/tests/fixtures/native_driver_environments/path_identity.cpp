// SPDX-License-Identifier: Apache-2.0
#include "support/path_identity.h"

namespace {
using path_identity::Key;
using path_identity::equal;
using path_identity::read;

bool refused(const std::string& name, bool directory)
{
	Key key;
	key.first = 19;
	key.second = 23;
	return !read(name, key, directory) && key.first == 19 && key.second == 23;
}
}

int main(int argc, char** argv)
{
	Key file, hard, link, other, directory, alias;
	if (!read("file", file) || !read("hard", hard) || !read("link", link) || !read("other", other))
		return 1;
	if (file.first != hard.first || file.second != hard.second || !equal(file, link) || equal(file, other))
		return 2;
	if (!read("system", directory, true) || !read("alias", alias, true) || !equal(directory, alias))
		return 3;
	if (!refused("file", true) || !refused("link", true) || !refused("system", false) || !refused("alias", false))
		return 4;
	if (!refused("absent", false) || !refused("absent", true) || !refused("dangling", false) ||
		!refused("fifo", false) || !refused("fifo", true))
		return 5;
#if !__STDC_HOSTED__
	if (!refused(std::string("file\0suffix", 11), false))
		return 6;
#endif
	Key changed = file;
	++changed.first;
	if (equal(changed, file))
		return 7;
	changed = file;
	++changed.second;
	if (equal(changed, file))
		return 8;
	if (argc != 1 && (argc != 5 || std::to_string(file.first) != argv[1] || std::to_string(file.second) != argv[2] ||
		std::to_string(directory.first) != argv[3] || std::to_string(directory.second) != argv[4]))
		return 9;
	return 42;
}
