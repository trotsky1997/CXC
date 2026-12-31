// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>

#if !defined(__linux__) || !defined(__x86_64__) || __STDC_HOSTED__
#error "cx/native_platform_linux.hpp requires the explicit Native Linux x64 freestanding scope"
#endif

namespace cx::native {
// The caller provides a real readable extent, including exactly the final
// NUL for path operations. It owns the complete directory mutation policy.
// No ambient PATH search, shell, arbitrary syscall or standard POSIX facade.
static constexpr std::size_t capture_path_max_extent=4096;
static constexpr std::size_t executable_path_max_bytes=8192;

// Actual readlink of this process's executable; positive result is counted
// bytes, not NUL-terminated. Caller handles full-capacity/truncation.
long read_executable_path(char* destination,std::size_t capacity) noexcept;
// 1 regular and executable for real IDs; 0 nonregular; negative kernel errno
// for stat/access errors. Follows symlinks as the actual driver did.
int is_executable(const char* path,std::size_t extent) noexcept;
// Open an existing input for read only, following symlinks. O_NONBLOCK
// prevents waiting for a writer on a FIFO before checking its kind. The
// caller owns the CLOEXEC fd >=3 and closes it or gives it to fdopen.
int open_read_input(const char* path,std::size_t extent) noexcept;
// Query the opened file (not a second lookup of the pathname). Reject
// nonregular or negative-size files. On failure leave output unchanged.
struct RegularInputInfo { unsigned long device,inode,size; };
int regular_input_info(int descriptor,RegularInputInfo& output) noexcept;
// Set the compiler's fixed executable mode (0755), following symlinks.
int set_executable_mode(const char* path,std::size_t extent) noexcept;
// Actual exclusive 0600 read/write capture; success an owned CLOEXEC fd >=3.
// On duplication failure close the original; caller owns path cleanup.
int open_capture(const char* path,std::size_t extent) noexcept;
// Consume a valid owned descriptor; -1 already closed. Never retry close.
int close_capture(int& descriptor) noexcept;
// Actual unlink/rmdir semantics on caller-owned capture paths, no recursive
// deletion. Return 0 on success, negative errno on failure.
int remove_capture_file(const char* path,std::size_t extent) noexcept;
int remove_capture_directory(const char* path,std::size_t extent) noexcept;
// Compiler output transaction only: inspect the named leaf without
// following a symlink (1 regular/missing, 0 other, negative errno).
int output_destination_allowed(const char* path,std::size_t extent) noexcept;
// Publish the exact caller-owned .cxc-output-XXXXXX/payload in a
// sibling directory of target. Real single renameat after nofollow
// leaf validation; 0 success, negative errno. Caller guarantees a
// non-racing owned context; no durability/hostile-parent guarantee.
int publish_staged_output(const char* staged,std::size_t staged_extent,
                          const char* target,std::size_t target_extent) noexcept;
// Retain a regular destination inode in a new sibling staging payload.
// Both paths include their terminating NUL. The same private staging
// contract as publish_staged_output applies. No existing leaf is replaced.
int retain_output_backup(const char* target,std::size_t target_extent,
                         const char* staged,std::size_t staged_extent) noexcept;
// Actual query-only Linux initial process stack soft resource limit.
// Return 0 and publish bytes on success (all bits one means infinity),
// negative errno and leave caller output unchanged on failure. No setter.
int read_stack_soft_limit(unsigned long long& bytes) noexcept;
// Actual Linux CLOCK_MONOTONIC in normalized u64 nanoseconds, opaque epoch.
// False on OS/representation failure; caller output untouched. No setter.
bool read_monotonic_ns(unsigned long long& nanoseconds) noexcept;
// Actual Linux CLOCK_REALTIME in normalized u64 nanoseconds since the
// Unix epoch. A negative, unavailable or overflowing time leaves output alone.
bool read_realtime_ns(unsigned long long& nanoseconds) noexcept;
// Actual signed Unix seconds from Linux CLOCK_REALTIME. Validates the
// normalized fractional field; false leaves the caller output unchanged.
bool read_realtime_seconds(long long& seconds) noexcept;
// Actual Linux RUSAGE_SELF process peak resident size in KiB (high water).
// False on OS/representation failure; leaves caller output unchanged.
bool read_peak_rss_kib(unsigned long long& kib) noexcept;
}
