// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#if !defined(__linux__) || !defined(__x86_64__) || __STDC_HOSTED__
#error "cx/native_process_linux.hpp requires explicit Native Linux x64 scope"
#endif
namespace cx::native {
enum class ComponentLaunchStage : unsigned char { validation, executable, fork, wait, finished };
// Explicit CXC-owned sibling executable only (argv[0]); no shell, PATH,
// process search or arbitrary child manipulation. The caller owns readable
// argv[0..count] and extents[0..count-1], each exact NUL-terminated extent,
// and the real startup environment pointer array [0..environment_count].
// Environment values are never read, copied or logged by this provider.
// Success returns0 and sets exit_status (child exec failure maps to127).
// Error returns a negative errno and reports phase, leaving exit_status unchanged.
int run_interpreter_component(const char* const* argv,const std::size_t* extents,std::size_t count,
                              const char* const* environment,std::size_t environment_count,
                              int& exit_status,ComponentLaunchStage& phase) noexcept;
}
