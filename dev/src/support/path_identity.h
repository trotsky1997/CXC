#pragma once

#include <cstdint>
#include <string>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif !__STDC_HOSTED__
#include <cx/filesystem_path_native.hpp>
#else
#include <sys/stat.h>
#endif

// Identity is stable across aliases, hard links and symlinks. On Windows
// stat() returns zero in st_ino and would coalesce unrelated headers.
namespace path_identity {
typedef std::pair<uint64_t, uint64_t> Key;

// Identity requires both fields to match. The selected utility header
// also supplies same-type equality and lexicographic ordering for sets.
inline bool equal(const Key& left, const Key& right)
{
	return left.first == right.first && left.second == right.second;
}

inline bool read(const std::string& path, Key& key, bool directory = false)
{
#ifdef _WIN32
	HANDLE file = CreateFileA(path.c_str(), FILE_READ_ATTRIBUTES,
		FILE_SHARE_DELETE | FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
		directory ? FILE_FLAG_BACKUP_SEMANTICS : 0, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return false;
	BY_HANDLE_FILE_INFORMATION info{};
	const bool known = GetFileInformationByHandle(file, &info) != 0;
	CloseHandle(file);
	if (!known || ((info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) != directory)
		return false;
	key.first = info.dwVolumeSerialNumber;
	key.second = (static_cast<uint64_t>(info.nFileIndexHigh) << 32) | info.nFileIndexLow;
#elif !__STDC_HOSTED__
	// Follow aliases as stat does, but pass the full counted name to the SDK.
	cx_fs_info info{};
	if (cx_fs_status(path.c_str(), path.size(), true, &info) != 0 ||
		info.type != (directory ? CX_FS_DIRECTORY : CX_FS_REGULAR))
		return false;
	key.first = static_cast<uint64_t>(info.device);
	key.second = static_cast<uint64_t>(info.inode);
#else
	struct stat status;
	if (::stat(path.c_str(), &status) != 0 || !(directory ? S_ISDIR(status.st_mode) : S_ISREG(status.st_mode)))
		return false;
	key.first = static_cast<uint64_t>(status.st_dev);
	key.second = static_cast<uint64_t>(status.st_ino);
#endif
	return true;
}
} // namespace path_identity
