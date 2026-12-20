#pragma once

#include <sys/stat.h>

namespace native {
#if __cplusplus > 202600L
const int kExecutableMode = 0o755;
#else
const int kExecutableMode = 0755;
#endif
} // namespace native
