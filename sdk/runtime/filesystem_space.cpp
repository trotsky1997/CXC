#define CX_FS_SPACE_NATIVE_ONLY 1
// SPDX-License-Identifier: Apache-2.0
#include "include/cx/filesystem_space.hpp"
#include "include/cx/errno.hpp"

using usize = __SIZE_TYPE__;
using ull = unsigned long long;

#if defined(_WIN64)
extern "C" {
__declspec(dllimport) int __stdcall GetDiskFreeSpaceExW(const wchar_t*, void*, void*, void*);
__declspec(dllimport) unsigned long __stdcall GetLastError();
__declspec(dllimport) unsigned long __stdcall GetFullPathNameW(const wchar_t*, unsigned long, wchar_t*, wchar_t**);
void* cxcrt_allocate(usize, usize) noexcept;
void cxcrt_deallocate(void*) noexcept;
}
#elif defined(__linux__) && defined(__x86_64__)
#include "kernel.hpp"
#else
#error "filesystem space requires Linux x86-64 or Windows 64-bit"
#endif

namespace {
int valid_path(const cx_fs_char* p, usize size) noexcept {
    if (!p) return CX_EINVAL;
    for (usize i = 0; i < size; ++i) if (!p[i]) return CX_EINVAL;
    return p[size] ? CX_EINVAL : 0;
}

#if defined(_WIN64)
int os_error(unsigned long value) noexcept {
    switch (value) {
    case 2: case 3: case 15: case 21: return CX_ENOENT;
    case 5: case 32: case 33: return CX_EACCES;
    case 6: return CX_EBADF;
    case 8: case 14: return CX_ENOMEM;
    case 50: case 120: return CX_ENOSYS;
    case 87: case 123: return CX_EINVAL;
    case 206: return CX_ENAMETOOLONG;
    case 267: return CX_ENOTDIR;
    default: return CX_EIO;
    }
}

// Match the filesystem runtime's extended path handling for long paths.
struct native_path {
    const wchar_t* value = nullptr;
    wchar_t* owned = nullptr;
    int error = 0;
    native_path(const wchar_t* text, usize size) noexcept {
        error = valid_path(text, size);
        if (error) return;
        if (size > 32766) { error = CX_ENAMETOOLONG; return; }
        value = text;
        if (size < 248 || (size >= 4 && text[0] == L'\\' && text[1] == L'\\' &&
            (text[2] == L'?' || text[2] == L'.') && text[3] == L'\\')) return;
        const auto needed = GetFullPathNameW(text, 0, nullptr, nullptr);
        if (!needed) { error = os_error(GetLastError()); return; }
        if (needed > 32759) { error = CX_ENAMETOOLONG; return; }
        auto* full = static_cast<wchar_t*>(cxcrt_allocate(usize(needed) * sizeof(wchar_t), alignof(wchar_t)));
        if (!full) { error = CX_ENOMEM; return; }
        const auto length = GetFullPathNameW(text, needed, full, nullptr);
        if (!length || length >= needed) {
            error = length ? CX_ENAMETOOLONG : os_error(GetLastError());
            cxcrt_deallocate(full); return;
        }
        const bool unc = length >= 2 && full[0] == L'\\' && full[1] == L'\\';
        const usize prefix = unc ? 8 : 4, skip = unc ? 2 : 0;
        owned = static_cast<wchar_t*>(cxcrt_allocate((prefix + length - skip + 1) * sizeof(wchar_t), alignof(wchar_t)));
        if (!owned) { error = CX_ENOMEM; cxcrt_deallocate(full); return; }
        const wchar_t* marker = unc ? L"\\\\?\\UNC\\" : L"\\\\?\\";
        for (usize i = 0; i < prefix; ++i) owned[i] = marker[i];
        for (usize i = skip; i <= length; ++i) owned[prefix + i - skip] = full[i] == L'/' ? L'\\' : full[i];
        cxcrt_deallocate(full);
        value = owned;
    }
    ~native_path() { cxcrt_deallocate(owned); }
    native_path(const native_path&) = delete;
    native_path& operator=(const native_path&) = delete;
};
#else
// Linux x86-64 statfs syscall ABI (syscall 137).
struct kernel_statfs {
    long type, block_size;
    unsigned long blocks, blocks_free, blocks_available, files, files_free;
    int fsid[2];
    long name_length, fragment_size, flags, spare[4];
};

bool bytes(ull count, ull unit, ull& result) noexcept {
    if (unit && count > ~ull(0) / unit) return false;
    result = count * unit;
    return true;
}
#endif
}

extern "C" int cx_fs_space(const cx_fs_char* text, usize size, cx_fs_space_info* out) noexcept {
    if (!out) return CX_EINVAL;
    *out = {};
    if (auto error = valid_path(text, size)) return error;
#if defined(_WIN64)
    native_path path(text, size);
    if (path.error) return path.error;
    // ULARGE_INTEGER is an eight-byte value; use its storage directly.
    union alignas(8) large_integer { struct { unsigned long low, high; } parts; ull value; };
    large_integer available{}, capacity{}, free{};
    cx_fs_info status{};
    if(auto error=cx_fs_status(text,size,true,&status))return error;
    bool queried=false;unsigned long query_error=0;
    if(status.type==CX_FS_DIRECTORY)queried=GetDiskFreeSpaceExW(path.value,&available,&capacity,&free)!=0;
    else {
        wchar_t* absolute=nullptr;usize absolute_size=0;
        if(auto error=cx_fs_absolute(text,size,&absolute,&absolute_size))return error;
        usize slash=absolute_size;
        while(slash && absolute[slash-1]!=L'/' && absolute[slash-1]!=L'\\')--slash;
        if(!slash){cx_fs_free(absolute);return CX_EINVAL;}
        absolute[slash]=0;
        native_path parent(absolute,slash);
        if(parent.error){cx_fs_free(absolute);return parent.error;}
        queried=GetDiskFreeSpaceExW(parent.value,&available,&capacity,&free)!=0;
        if(!queried)query_error=GetLastError();
        cx_fs_free(absolute);
    }
    if(!queried)return os_error(query_error?query_error:GetLastError());
    // Read the object representation rather than accessing an inactive union member.
    auto read = [](const large_integer& x) noexcept {
        ull value = 0;
        const auto* src = reinterpret_cast<const unsigned char*>(&x);
        auto* dst = reinterpret_cast<unsigned char*>(&value);
        for (usize i = 0; i < sizeof(value); ++i) dst[i] = src[i];
        return value;
    };
    *out = {read(capacity), read(free), read(available)};
#else
    kernel_statfs info{};
    long result;
    do { result = kernel(137, reinterpret_cast<long>(text), reinterpret_cast<long>(&info)); }
    while (result == -CX_EINTR);
    if (result < 0) return cx_errno_from_os(-result);
    const long unit = info.fragment_size ? info.fragment_size : info.block_size;
    if (unit <= 0) return CX_EINVAL;
    cx_fs_space_info converted{};
    if (!bytes(info.blocks, static_cast<ull>(unit), converted.capacity) ||
        !bytes(info.blocks_free, static_cast<ull>(unit), converted.free) ||
        !bytes(info.blocks_available, static_cast<ull>(unit), converted.available)) return CX_EOVERFLOW;
    *out = converted;
#endif
    return 0;
}
