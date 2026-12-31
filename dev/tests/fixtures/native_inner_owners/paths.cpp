// SPDX-License-Identifier: Apache-2.0
#include "support/compile_facts_path.h"

int main()
{
	using cxc::support::compile_paths_alias;
	if (!compile_paths_alias("missing", "missing"))
		return 1;
	if (!compile_paths_alias("out", "./out"))
		return 2;
	if (!compile_paths_alias("real/leaf", "hard-link"))
		return 3;
	if (!compile_paths_alias("real/leaf", "file-link"))
		return 4;
	if (!compile_paths_alias("dir-link/out", "real/child/out"))
		return 5;
	if (!compile_paths_alias("real/out", "dir-link/../out"))
		return 6;
	if (!compile_paths_alias("real/out", "real/missing/.././out"))
		return 7;
	if (compile_paths_alias("real/leaf", "real/other"))
		return 8;
	if (compile_paths_alias("out", "dir-link/../out"))
		return 9;
	if (compile_paths_alias("dir-link/out", "real/out"))
		return 10;
	if (compile_paths_alias("loop/out", "other/out"))
		return 11;
	if (compile_paths_alias("real/leaf", "real/missing"))
		return 12;
	std::error_code ec;
	const auto absolute = std::filesystem::absolute("real/new", ec);
	if (ec || !compile_paths_alias(absolute.native(), "dir-link/../new"))
		return 13;
	if (!compile_paths_alias("real/missing/out", "./real//missing///out"))
		return 14;
	if (compile_paths_alias("real/missing/out", "real/missing/out.bak"))
		return 15;
	if (!compile_paths_alias("dir-link/missing/../out", "real/child/out"))
		return 16;
	const auto leaf = std::filesystem::absolute("real/leaf", ec).native();
	const auto fresh = std::filesystem::absolute("real/.build-new", ec).native();
	const auto reduced = std::filesystem::absolute("real/missing/../leaf", ec).native();
	if (ec || compile_paths_alias(fresh, leaf) || compile_paths_alias(leaf, fresh))
		return 17;
	if (!compile_paths_alias(leaf, reduced) || !compile_paths_alias(reduced, leaf))
		return 18;
	if (!compile_paths_alias(leaf, std::filesystem::absolute("hard-link", ec).native()))
		return 19;
	return 42;
}
