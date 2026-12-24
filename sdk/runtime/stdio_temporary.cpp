// SPDX-License-Identifier: Apache-2.0
#include "include/cx/stdio_temporary.hpp"

using usize = __SIZE_TYPE__;
using uintptr = __UINTPTR_TYPE__;
extern "C" void* cxcrt_allocate(usize, usize) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;
extern "C" int* cx_errno_location() noexcept;
extern "C" void cx_fs_free(void*) noexcept;

#if defined(_WIN64)
using native_char = wchar_t;
extern "C" {
__declspec(dllimport) long __stdcall BCryptGenRandom(void*, unsigned char*, unsigned long, unsigned long);
__declspec(dllimport) void* __stdcall CreateFileW(const wchar_t*, unsigned long, unsigned long, void*, unsigned long, unsigned long, void*);
__declspec(dllimport) int __stdcall CloseHandle(void*);
__declspec(dllimport) unsigned long __stdcall GetLastError();
}
#elif defined(__linux__) && defined(__x86_64__)
using native_char = char;
#include "kernel.hpp"
#else
#error No standalone temporary stream implementation for this target
#endif

extern "C" int cx_fs_temp_path(native_char**, usize*) noexcept;


namespace
{
constexpr uintptr invalid_handle = ~uintptr(0);
void set_error(int error) noexcept { *cx_errno_location() = error; }

#ifdef _WIN64
int native_error(unsigned long code) noexcept
{
    switch (code)
    {
    case 2: case 3: return 2;
    case 4: return 24;
    case 5: case 32: case 33: return 13;
    case 6: return 9;
    case 8: case 14: return 12;
    case 80: case 183: return 17;
    case 87: return 22;
    case 112: return 28;
    case 206: return 36;
    default: return 5;
    }
}
void close_native(uintptr handle) noexcept { (void)CloseHandle(reinterpret_cast<void*>(handle)); }
bool random_bytes(unsigned char* data, usize size) noexcept
{
    // BCRYPT_USE_SYSTEM_PREFERRED_RNG, with no algorithm handle.
    if (BCryptGenRandom(nullptr, data, static_cast<unsigned long>(size), 2) >= 0) return true;
    set_error(5);
    return false;
}
#else
void close_native(uintptr handle) noexcept { (void)kernel(3, static_cast<long>(handle)); }
bool random_bytes(unsigned char* data, usize size) noexcept
{
    usize done = 0;
    while (done < size)
    {
        const long n = kernel(318, reinterpret_cast<long>(data + done), static_cast<long>(size - done), 0);
        if (n == -4) continue;
        if (n <= 0) { set_error(n < 0 ? static_cast<int>(-n) : 5); return false; }
        done += static_cast<usize>(n);
    }
    return true;
}
long open_at(const char* path, long flags, long mode) noexcept
{
    long fd;
    do { fd = kernel(257, -100, reinterpret_cast<long>(path), flags, mode); } while (fd == -4);
    return fd;
}
#endif

struct temp_path
{
    native_char* value = nullptr;
    usize size = 0;
    ~temp_path() { cx_fs_free(value); }
};

// Exclusive creation protects existing files even when the directory contains
// attacker-controlled entries. Randomness makes collisions impractical.
native_char* make_name(const temp_path& dir) noexcept
{
    unsigned char random[16];
    if (!random_bytes(random, sizeof(random))) return nullptr;
    const bool separator = dir.size && dir.value[dir.size - 1] != '/' && dir.value[dir.size - 1] != '\\';
    constexpr usize extra = 3 + 32 + 1;
    if (dir.size > (usize(-1) / sizeof(native_char)) - extra - 1)
    { set_error(36); return nullptr; }
    auto* name = static_cast<native_char*>(cxcrt_allocate((dir.size + usize(separator) + extra) * sizeof(native_char), alignof(native_char)));
    if (!name) { set_error(12); return nullptr; }
    usize pos = 0;
    for (; pos < dir.size; ++pos) name[pos] = dir.value[pos];
    if (separator) name[pos++] = '/';
    name[pos++] = 'c'; name[pos++] = 'x'; name[pos++] = '-';
    constexpr char hex[] = "0123456789abcdef";
    for (unsigned char byte : random)
    {
        name[pos++] = hex[byte >> 4];
        name[pos++] = hex[byte & 15];
    }
    name[pos] = 0;
    return name;
}
}

extern "C" FILE* tmpfile() noexcept
{
    temp_path dir;
    const int path_error = cx_fs_temp_path(&dir.value, &dir.size);
    if (path_error) { set_error(path_error); return nullptr; }
    if (!dir.value || !dir.size) { set_error(22); return nullptr; }
    uintptr handle = invalid_handle;
#ifdef _WIN64
    for (unsigned attempt = 0; attempt < 128; ++attempt)
    {
        native_char* name = make_name(dir);
        if (!name) return nullptr;
        // GENERIC_READ | GENERIC_WRITE | DELETE, CREATE_NEW,
        // FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE.
        void* native = CreateFileW(name, 0xc0010000UL, 0, nullptr, 1, 0x04000100UL, nullptr);
        const unsigned long error = GetLastError();
        cxcrt_deallocate(name);
        if (reinterpret_cast<uintptr>(native) != invalid_handle)
        { handle = reinterpret_cast<uintptr>(native); break; }
        if (error != 80 && error != 183) { set_error(native_error(error)); return nullptr; }
    }
#else
    // O_TMPFILE creates an unnamed inode directly on supporting filesystems.
    long fd = open_at(dir.value, 0x410000 | 0x80000 | 2, 0600);
    if (fd >= 0) handle = static_cast<uintptr>(fd);
    else
    {
        // Filesystems without O_TMPFILE: create exclusively, then unlink while
        // retaining the descriptor. Never return a stream if unlink fails.
        for (unsigned attempt = 0; attempt < 128; ++attempt)
        {
            native_char* name = make_name(dir);
            if (!name) return nullptr;
            fd = open_at(name, 2 | 64 | 128 | 0x80000, 0600);
            if (fd < 0)
            {
                cxcrt_deallocate(name);
                if (fd == -17) continue;
                set_error(static_cast<int>(-fd)); return nullptr;
            }
            long removed;
            do { removed = kernel(263, -100, reinterpret_cast<long>(name), 0); } while (removed == -4);
            cxcrt_deallocate(name);
            if (removed < 0)
            {
                (void)kernel(3, fd);
                set_error(static_cast<int>(-removed)); return nullptr;
            }
            handle = static_cast<uintptr>(fd);
            break;
        }
    }
#endif
    if (handle == invalid_handle) { set_error(17); return nullptr; }
    FILE* file = cx_stdio_adopt_native(handle, cx_stdio_native_read | cx_stdio_native_write);
    if (!file) close_native(handle);
    return file;
}
