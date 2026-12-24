// SPDX-License-Identifier: Apache-2.0
// Native filesystem modification timestamp access/set without host CRT or FILE.
#define CX_FS_TIMESTAMP_NATIVE_ONLY 1
#include "include/cx/filesystem_timestamp.hpp"
#include "include/cx/errno.hpp"

using usize = __SIZE_TYPE__;
extern "C" void* cxcrt_allocate(usize, usize) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;

#if defined(_WIN64)
extern "C" {
__declspec(dllimport) void* __stdcall CreateFileW(const wchar_t*, unsigned long, unsigned long, void*, unsigned long, unsigned long, void*);
__declspec(dllimport) int __stdcall CloseHandle(void*);
__declspec(dllimport) unsigned long __stdcall GetLastError();
__declspec(dllimport) unsigned long __stdcall GetFullPathNameW(const wchar_t*, unsigned long, wchar_t*, wchar_t**);
__declspec(dllimport) int __stdcall SetFileTime(void*, const void*, const void*, const void*);
}
#elif defined(__linux__) && defined(__x86_64__)
// Direct Linux x86-64 syscall ABI for utimensat without libc headers.
#else
#error "native filesystem timestamp currently supports Linux64 and Windows64"
#endif

namespace {

int valid_path(const cx_fs_char* text, usize size) noexcept {
    if (!text) {
        return CX_EINVAL;
    }
    for (usize i = 0; i < size; ++i) {
        if (text[i] == 0) {
            return CX_EINVAL;
        }
    }
    return text[size] == 0 ? 0 : CX_EINVAL;
}

#if defined(_WIN64)

void* const invalid_handle = reinterpret_cast<void*>(~usize(0));

int os_error(unsigned long value) noexcept {
    switch (value) {
    case 2:
    case 3:
        return CX_ENOENT;
    case 4:
        return CX_EMFILE;
    case 5:
    case 32:
    case 33:
    case 1314:
        return CX_EACCES;
    case 6:
        return CX_EBADF;
    case 8:
    case 14:
        return CX_ENOMEM;
    case 17:
        return CX_EXDEV;
    case 19:
        return CX_EROFS;
    case 38:
    case 109:
        return CX_EPIPE;
    case 50:
    case 120:
        return CX_ENOSYS;
    case 80:
    case 183:
        return CX_EEXIST;
    case 87:
    case 123:
        return CX_EINVAL;
    case 112:
        return CX_ENOSPC;
    case 145:
        return CX_ENOTEMPTY;
    case 206:
        return CX_ENAMETOOLONG;
    case 267:
        return CX_ENOTDIR;
    case 1113:
        return CX_EILSEQ;
    case 1921:
        return CX_ELOOP;
    default:
        return CX_EIO;
    }
}

struct native_path {
    const wchar_t* value = nullptr;
    wchar_t* owned = nullptr;
    int error = 0;

    native_path(const wchar_t* text, usize size) noexcept {
        error = valid_path(text, size);
        if (error) {
            return;
        }
        if (size > 32766) {
            error = CX_ENAMETOOLONG;
            return;
        }
        value = text;
        if (size < 248 || (size >= 4 && text[0] == L'\\' && text[1] == L'\\' && (text[2] == L'?' || text[2] == L'.') && text[3] == L'\\')) {
            return;
        }
        const auto needed = GetFullPathNameW(text, 0, nullptr, nullptr);
        if (!needed) {
            error = os_error(GetLastError());
            return;
        }
        if (needed > 32759) {
            error = CX_ENAMETOOLONG;
            return;
        }
        auto* full = static_cast<wchar_t*>(cxcrt_allocate(usize(needed) * sizeof(wchar_t), alignof(wchar_t)));
        if (!full) {
            error = CX_ENOMEM;
            return;
        }
        const auto length = GetFullPathNameW(text, needed, full, nullptr);
        if (!length || length >= needed) {
            error = length ? CX_ENAMETOOLONG : os_error(GetLastError());
            cxcrt_deallocate(full);
            return;
        }
        const bool unc = length >= 2 && full[0] == L'\\' && full[1] == L'\\';
        const usize prefix = unc ? 8 : 4;
        const usize skip = unc ? 2 : 0;
        owned = static_cast<wchar_t*>(cxcrt_allocate((prefix + length - skip + 1) * sizeof(wchar_t), alignof(wchar_t)));
        if (!owned) {
            error = CX_ENOMEM;
            cxcrt_deallocate(full);
            return;
        }
        const wchar_t* marker = unc ? L"\\\\?\\UNC\\" : L"\\\\?\\";
        for (usize i = 0; i < prefix; ++i) {
            owned[i] = marker[i];
        }
        for (usize i = skip; i <= length; ++i) {
            owned[prefix + i - skip] = full[i] == L'/' ? L'\\' : full[i];
        }
        cxcrt_deallocate(full);
        value = owned;
    }

    ~native_path() {
        cxcrt_deallocate(owned);
    }
};

struct handle {
    void* value = invalid_handle;
    explicit handle(void* h) noexcept : value(h) {}
    ~handle() {
        if (value != invalid_handle) {
            CloseHandle(value);
        }
    }
    int close() noexcept {
        if (value == invalid_handle) {
            return 0;
        }
        void* h = value;
        value = invalid_handle;
        return CloseHandle(h) ? 0 : os_error(GetLastError());
    }
};

struct file_time {
    unsigned long low;
    unsigned long high;
};

int to_win_file_time(const cx_fs_timestamp& ts, file_time& out) noexcept {
    if (ts.nanoseconds >= 1000000000U) {
        return CX_EINVAL;
    }
    // Windows FILETIME stores 100-ns ticks since 1601-01-01T00:00:00Z.
    // NtSetInformationFile interprets 0 as "omit" and negative signed 64-bit
    // counts (> 0x7FFFFFFFFFFFFFFFULL) as relative timeouts, so valid absolute
    // timestamps occupy [1, 0x7FFFFFFFFFFFFFFFULL].
    constexpr long long epoch_seconds = 11644473600LL;
    constexpr unsigned long long ticks_per_second = 10000000ULL;
    constexpr unsigned long long max_nt_ticks = 0x7FFFFFFFFFFFFFFFULL;
    if (ts.seconds < -epoch_seconds) {
        return CX_EINVAL;
    }
    const unsigned long long secs_since_1601 = ts.seconds >= 0
        ? static_cast<unsigned long long>(ts.seconds) + static_cast<unsigned long long>(epoch_seconds)
        : static_cast<unsigned long long>(epoch_seconds) - static_cast<unsigned long long>(-ts.seconds);
    const unsigned long long subsec_ticks = static_cast<unsigned long long>(ts.nanoseconds / 100U);
    if (secs_since_1601 > (max_nt_ticks - subsec_ticks) / ticks_per_second) {
        return CX_EINVAL;
    }
    const unsigned long long ticks = secs_since_1601 * ticks_per_second + subsec_ticks;
    if (ticks == 0ULL) {
        return CX_EINVAL;
    }
    out.low = static_cast<unsigned long>(ticks & 0xFFFFFFFFULL);
    out.high = static_cast<unsigned long>(ticks >> 32);
    return 0;
}

int set_modified_platform(const wchar_t* path, usize length, bool follow, const cx_fs_timestamp& ts) noexcept {
    file_time ft{};
    const int conv_err = to_win_file_time(ts, ft);
    if (conv_err) {
        return conv_err;
    }
    native_path resolved(path, length);
    if (resolved.error) {
        return resolved.error;
    }
    constexpr unsigned long file_write_attributes = 0x00000100UL;
    constexpr unsigned long share_all = 0x00000007UL;
    constexpr unsigned long open_existing = 3UL;
    constexpr unsigned long backup_semantics = 0x02000000UL;
    constexpr unsigned long open_reparse_point = 0x00200000UL;
    const unsigned long flags = backup_semantics | (follow ? 0UL : open_reparse_point);

    handle h(CreateFileW(resolved.value, file_write_attributes, share_all, nullptr, open_existing, flags, nullptr));
    if (h.value == invalid_handle) {
        return os_error(GetLastError());
    }
    if (!SetFileTime(h.value, nullptr, nullptr, &ft)) {
        return os_error(GetLastError());
    }
    return h.close();
}

#else

struct kernel_timespec {
    long tv_sec;
    long tv_nsec;
};

int linux_errno(long value) noexcept {
    switch (value) {
    case 1:
    case 13:
        return CX_EACCES;
    case 2:
        return CX_ENOENT;
    case 5:
        return CX_EIO;
    case 9:
        return CX_EBADF;
    case 12:
        return CX_ENOMEM;
    case 14:
    case 22:
    case 75:
        return CX_EINVAL;
    case 20:
        return CX_ENOTDIR;
    case 28:
        return CX_ENOSPC;
    case 30:
        return CX_EROFS;
    case 36:
        return CX_ENAMETOOLONG;
    case 38:
        return CX_ENOSYS;
    case 40:
        return CX_ELOOP;
    default:
        return CX_EIO;
    }
}

long linux_utimensat(int dirfd, const char* path, const kernel_timespec times[2], int flags) noexcept {
    long ret = 0;
    register long r10 __asm__("r10") = static_cast<long>(flags);
    __asm__ volatile(
        "syscall"
        : "=a"(ret)
        : "a"(280L), "D"(static_cast<long>(dirfd)), "S"(path), "d"(times), "r"(r10)
        : "rcx", "r11", "memory"
    );
    return ret;
}

int set_modified_platform(const char* path, usize length, bool follow, const cx_fs_timestamp& ts) noexcept {
    const int path_err = valid_path(path, length);
    if (path_err) {
        return path_err;
    }
    if (ts.nanoseconds >= 1000000000U) {
        return CX_EINVAL;
    }
    constexpr long long min_sec = (-__LONG_MAX__ - 1L);
    constexpr long long max_sec = __LONG_MAX__;
    if (ts.seconds < min_sec || ts.seconds > max_sec) {
        return CX_EINVAL;
    }

    constexpr int at_fdcwd = -100;
    constexpr int at_symlink_nofollow = 0x100;
    constexpr long utime_omit = 0x3ffffffeL;
    const kernel_timespec times[2] = {
        {0L, utime_omit},
        {static_cast<long>(ts.seconds), static_cast<long>(ts.nanoseconds)}
    };
    const long rc = linux_utimensat(at_fdcwd, path, times, follow ? 0 : at_symlink_nofollow);
    if (rc < 0) {
        return linux_errno(-rc);
    }
    return 0;
}

#endif

} // namespace

extern "C" int cx_fs_modified_time(
    const cx_fs_char* path,
    usize length,
    bool follow_symlinks,
    cx_fs_timestamp* out) noexcept {
    if (!out) {
        return CX_EINVAL;
    }
    cx_fs_info info{};
    const int err = cx_fs_status(path, length, follow_symlinks, &info);
    if (err) {
        return err;
    }
    out->seconds = info.modified_seconds;
    out->nanoseconds = info.modified_nanoseconds;
    return 0;
}

extern "C" int cx_fs_set_modified_time(
    const cx_fs_char* path,
    usize length,
    bool follow_symlinks,
    const cx_fs_timestamp* value) noexcept {
    if (!value) {
        return CX_EINVAL;
    }
    return set_modified_platform(path, length, follow_symlinks, *value);
}
