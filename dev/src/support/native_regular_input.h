// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdio>
#include <string>
#include <cx/native_platform_linux.hpp>

namespace cxc::support {

// Own exactly one nonblocking input. Query the opened object before
// adopting the descriptor so a pathname change cannot redirect the read.
class NativeRegularInput
{
public:
	explicit NativeRegularInput(const std::string& path, bool enabled = true)
	{
		if (!enabled)
			return;
		int fd = cx::native::open_read_input(path.c_str(), path.size() + 1);
		if (fd < 0)
			return;
		invalid_file_ = cx::native::regular_input_info(fd, info_) != 0;
		if (!invalid_file_)
			file_ = ::fdopen(fd, "rb");
		if (!file_)
			(void)cx::native::close_capture(fd);
	}

	~NativeRegularInput() { if (file_) std::fclose(file_); }
	NativeRegularInput(const NativeRegularInput&) = delete;
	NativeRegularInput& operator=(const NativeRegularInput&) = delete;

	std::FILE* file() const noexcept { return file_; }
	bool invalid_file() const noexcept { return invalid_file_; }
	const cx::native::RegularInputInfo& info() const noexcept { return info_; }

private:
	std::FILE* file_ = nullptr;
	bool invalid_file_ = false;
	cx::native::RegularInputInfo info_{};
};

} // namespace cxc::support
