#pragma once

#include <string>
#if __STDC_HOSTED__
#include <sys/stat.h>
#else
#include <cx/native_platform_linux.hpp>
#endif

namespace native {
#if __cplusplus > 202600L
const int kExecutableMode = 0o755;
#else
const int kExecutableMode = 0755;
#endif

inline int set_executable_mode(const std::string& path)
{
#if __STDC_HOSTED__
	return ::chmod(path.c_str(), kExecutableMode);
#else
	static_assert(kExecutableMode == 0755);
	return cx::native::set_executable_mode(path.c_str(), path.size() + 1);
#endif
}
} // namespace native
