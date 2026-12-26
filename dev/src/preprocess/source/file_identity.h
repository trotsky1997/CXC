#pragma once

#include <cstddef>

// A file's host identity: device and inode numbers from `stat`, as the
// course scaffold's GetPreprocessorFileId reports them. Distinct path
// spellings of one file share it.
struct FileIdentity
{
	unsigned long long device;
	unsigned long long inode;

	bool operator==(const FileIdentity& other) const { return device == other.device && inode == other.inode; }
};

struct FileIdentityHash
{
	std::size_t operator()(const FileIdentity& identity) const
	{
		return static_cast<std::size_t>(identity.inode * 0x9E3779B97F4A7C15ull ^ identity.device);
	}
};

