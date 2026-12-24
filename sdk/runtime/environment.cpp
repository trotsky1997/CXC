// SPDX-License-Identifier: Apache-2.0
#include <cx/environment.hpp>
#include <cx/freestanding.hpp>
#include <cx/utf8.hpp>

#if defined(_WIN64)
extern "C" {
__declspec(dllimport) unsigned long __stdcall GetEnvironmentVariableW(
    const unsigned short*, unsigned short*, unsigned long);
__declspec(dllimport) unsigned long __stdcall GetLastError();
__declspec(dllimport) void __stdcall SetLastError(unsigned long);
}
#else
namespace {
char** initial_environment = nullptr;
}
extern "C" void cx_environment_init(char** environment) noexcept
{
    initial_environment = environment;
}
#endif

namespace {
using usize = __SIZE_TYPE__;

bool valid_name(const char* name) noexcept
{
    if (!name || !*name)
        return false;
    for (const char* p = name; *p; ++p)
        if (*p == '=')
            return false;
    return true;
}

#if defined(_WIN64)
thread_local char* value_storage = nullptr;

unsigned short* wide_name(const char* name) noexcept
{
    const auto size = cx::rt::length(name);
    const auto measured = cx_utf8_to_utf16(name, size, nullptr, 0);
    if (measured.status == CX_UTF_INVALID_INPUT ||
        measured.required >= 0xffffffffu ||
        measured.required > usize(-1) / sizeof(unsigned short) - 1)
        return nullptr;
    auto* wide = static_cast<unsigned short*>(cxcrt_allocate(
        (measured.required + 1) * sizeof(unsigned short), alignof(unsigned short)));
    if (!wide)
        return nullptr;
    const auto result = cx_utf8_to_utf16(name, size, wide, measured.required);
    if (result.status != CX_UTF_OK) {
        cxcrt_deallocate(wide);
        return nullptr;
    }
    wide[measured.required] = 0;
    return wide;
}

char* own_utf8(const unsigned short* value, usize units) noexcept
{
    const auto measured = cx_utf16_to_utf8(value, units, nullptr, 0);
    if (measured.status == CX_UTF_INVALID_INPUT || measured.required == usize(-1))
        return nullptr;
    auto* text = static_cast<char*>(cxcrt_allocate(measured.required + 1, alignof(char)));
    if (!text)
        return nullptr;
    if (cx_utf16_to_utf8(value, units, text, measured.required).status != CX_UTF_OK) {
        cxcrt_deallocate(text);
        return nullptr;
    }
    text[measured.required] = 0;
    cxcrt_deallocate(value_storage);
    value_storage = text;
    return text;
}
#endif
}

extern "C" char* getenv(const char* name) noexcept
{
    if (!valid_name(name))
        return nullptr;
#if defined(_WIN64)
    auto* wide = wide_name(name);
    if (!wide)
        return nullptr;
    char* result = nullptr;
    for (unsigned attempt = 0; attempt != 3; ++attempt) {
        SetLastError(0);
        const auto required = GetEnvironmentVariableW(wide, nullptr, 0);
        if (required == 0) {
            if (GetLastError() == 0)
                result = own_utf8(nullptr, 0);
            break;
        }
        if (usize(required) > usize(-1) / sizeof(unsigned short))
            break;
        auto* value = static_cast<unsigned short*>(cxcrt_allocate(
            usize(required) * sizeof(unsigned short), alignof(unsigned short)));
        if (!value)
            break;
        SetLastError(0);
        const auto units = GetEnvironmentVariableW(wide, value, required);
        if (units < required && (units != 0 || GetLastError() == 0)) {
            result = own_utf8(value, units);
            cxcrt_deallocate(value);
            break;
        }
        cxcrt_deallocate(value);
        if (units == 0)
            break;
    }
    cxcrt_deallocate(wide);
    return result;
#else
    if (!initial_environment)
        return nullptr;
    const auto size = cx::rt::length(name);
    for (char** item = initial_environment; *item; ++item) {
        char* entry = *item;
        usize i = 0;
        while (i < size && entry[i] == name[i])
            ++i;
        if (i == size && entry[i] == '=')
            return entry + i + 1;
    }
    return nullptr;
#endif
}
