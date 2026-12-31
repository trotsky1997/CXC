// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#if __STDC_HOSTED__
#include "support/path_identity.h"
#else
#include <cx/filesystem_path_native.hpp>
#endif

namespace cxc::support {
#if !__STDC_HOSTED__
// The selected filesystem exposes canonical for an existing prefix only.
// Resolve links BEFORE reducing "..", including when the output is new.
inline bool resolve_compile_path(const std::string& name, std::filesystem::path& result)
{
	std::error_code error;
	const auto absolute = std::filesystem::absolute(name, error);
	if (error || name.empty())
		return false;
	auto prefix = absolute;
	while (!std::filesystem::exists(prefix, error))
	{
		if (error || !prefix.has_relative_path())
			return false;
		prefix = prefix.parent_path();
	}
	auto resolved = std::filesystem::canonical(prefix, error);
	if (error)
		return false;
	const auto& bytes = absolute.native();
	auto start = prefix.native().size();
	while (start < bytes.size() && bytes[start] == '/')
		++start;
	if (start < bytes.size())
		resolved /= std::filesystem::path(std::string_view(bytes.data() + start, bytes.size() - start));
	result = resolved.lexically_normal();
	return true;
}
#endif

inline bool compile_paths_alias(const std::string& first, const std::string& second)
{
	if (first == second)
		return true;
#if __STDC_HOSTED__
	path_identity::Key a, b;
	if (path_identity::read(first, a) && path_identity::read(second, b) && a == b)
		return true;
	// weakly_canonical can leave "new.o" relative and make "./new.o"
	// absolute. Compare both names in the same frame first.
	std::error_code a_error, b_error;
	auto a_absolute = std::filesystem::absolute(first, a_error);
	auto b_absolute = std::filesystem::absolute(second, b_error);
	if (a_error || b_error)
		return false;
	auto a_path = std::filesystem::weakly_canonical(a_absolute, a_error);
	auto b_path = std::filesystem::weakly_canonical(b_absolute, b_error);
	return !a_error && !b_error && a_path == b_path;
#else
	cx_fs_info a{}, b{};
	if (cx_fs_status(first.c_str(), first.size(), true, &a) == 0 && a.type == CX_FS_REGULAR &&
		cx_fs_status(second.c_str(), second.size(), true, &b) == 0 && b.type == CX_FS_REGULAR && a.device == b.device &&
		a.inode == b.inode)
		return true;
	std::filesystem::path a_path, b_path;
	return resolve_compile_path(first, a_path) && resolve_compile_path(second, b_path) && a_path == b_path;
#endif
}
}
