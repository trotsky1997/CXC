// SPDX-License-Identifier: Apache-2.0
#include "include/cx/stdio_format.hpp"
using usize = __SIZE_TYPE__;
extern "C" void* cxcrt_allocate(usize, usize) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;
extern "C" int* cx_errno_location() noexcept;
extern "C" void cx_stdio_set_error(FILE*, int) noexcept;

extern "C" int vfprintf(FILE* file, const char* format, __builtin_va_list args)
{
    if (!file) { cx_stdio_set_error(nullptr, 9); return EOF; }
    const int required = vsnprintf(nullptr, 0, format, args);
    if (required < 0)
    {
        cx_stdio_set_error(file, *cx_errno_location());
        return EOF;
    }
    if (static_cast<usize>(required) > cx_stdio_format_limit)
    {
        cx_stdio_set_error(file, 75);
        return EOF;
    }
    char small[256];
    char* storage = static_cast<usize>(required) < sizeof(small) ? small
        : static_cast<char*>(cxcrt_allocate(static_cast<usize>(required) + 1, 1));
    if (!storage) { cx_stdio_set_error(file, 12); return EOF; }
    const int produced = vsnprintf(storage, static_cast<usize>(required) + 1, format, args);
    int result = EOF;
    if (produced == required)
    {
        const usize sent = fwrite(storage, 1, static_cast<usize>(required), file);
        if (sent == static_cast<usize>(required)) result = required;
    }
    else cx_stdio_set_error(file, produced < 0 ? *cx_errno_location() : 22);
    if (storage != small) cxcrt_deallocate(storage);
    return result;
}
extern "C" int fprintf(FILE* file, const char* format, ...)
{
    __builtin_va_list args;
    __builtin_va_start(args, format);
    const int result = vfprintf(file, format, args);
    __builtin_va_end(args);
    return result;
}
extern "C" int vprintf(const char* format, __builtin_va_list args)
{
    return vfprintf(stdout, format, args);
}
extern "C" int printf(const char* format, ...)
{
    __builtin_va_list args;
    __builtin_va_start(args, format);
    const int result = vfprintf(stdout, format, args);
    __builtin_va_end(args);
    return result;
}
