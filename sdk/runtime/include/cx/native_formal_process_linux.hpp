// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#if !defined(__linux__) || !defined(__x86_64__) || __STDC_HOSTED__
#error "cx/native_formal_process_linux.hpp requires explicit Native Linux x64 scope"
#endif
namespace cx::native {

enum class FormalCompilerCapture : unsigned char { version, sdk, compiler };
enum class FormalCompilerLaunchStage : unsigned char { validation, executable, capture, launch_channel, fork, wait, redirect, exec, signaled, finished };

// Owns one freshly created, pinned formal output directory. No raw fd
// exposure or general process/directory operations. The path is copied
// into bounded owned storage so it can be rechecked before and after wait.
class FormalCompilerOutputDirectory {
    int descriptor_=-1;
    unsigned long device_=0,inode_=0;
    char path_[4096];
    friend int create_formal_compiler_output(const char*,std::size_t,FormalCompilerOutputDirectory&) noexcept;
    friend int run_formal_compiler(const char* const*,const std::size_t*,std::size_t,
                                  FormalCompilerOutputDirectory&,FormalCompilerCapture,
                                  int&,FormalCompilerLaunchStage&) noexcept;
public:
    FormalCompilerOutputDirectory() noexcept=default;
    FormalCompilerOutputDirectory(const FormalCompilerOutputDirectory&)=delete;
    FormalCompilerOutputDirectory& operator=(const FormalCompilerOutputDirectory&)=delete;
    ~FormalCompilerOutputDirectory() noexcept;
};

// Counted absolute normalized path, extent includes NUL. Create exactly
// one new mode0700 directory; existing paths refuse, never reuse/remove.
// Negative errno leaves the handle invalid. A created directory is never
// silently removed on later failure.
int create_formal_compiler_output(const char* absolute_path,std::size_t extent,
                                  FormalCompilerOutputDirectory&) noexcept;

// Actual selected explicit absolute .../bin/cxc only (ET_EXEC or separately\n// checked Linux x64 maintenance PIE). Caller owns readable
// counted argv+extents, argv[count]==nullptr, and already validates the
// selected SDK/compiler and formal command grammar. No parent environment,
// PATH, shell, hosted fallback, user-selected capture names or arbitrary
// process manipulation. Only fixed version/sdk/compiler capture files.
// Return0 means the owned child was waited and exit_status is normalized;
// normal exit127 is distinct from negative exec errno via small CLOEXEC
// launch channel. Signals report signaled, normal exit reports finished.
// Negative errno preserves exit_status and reports phase; EOF/125 is
// ambiguous and refused. No successful proof on any failed probe.
int run_formal_compiler(const char* const* argv,const std::size_t* extents,std::size_t count,
                        FormalCompilerOutputDirectory&,FormalCompilerCapture,
                        int& exit_status,FormalCompilerLaunchStage&) noexcept;
}
