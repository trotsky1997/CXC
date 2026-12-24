// SPDX-License-Identifier: Apache-2.0
#include "include/cx/error_string_buffer.hpp"
#include "include/cx/error_text.hpp"
#include "include/cx/errno.hpp"

#if !__STDC_HOSTED__
#include "include/cx/stdio.hpp"
#endif

extern "C" int cx_strerror_r(int error_number, char* buffer, __SIZE_TYPE__ size) noexcept
{
    if (!buffer || size == 0)
        return CX_EINVAL;

    const char* const message = cx_strerror(error_number);
    // The supplied mapping returns the same static unknown_error array for
    // every unmapped number. -1 is outside its set of known values.
    const bool unknown = message == cx_strerror(-1);
    __SIZE_TYPE__ i = 0;
    while (i < size - 1 && message[i] != '\0')
    {
        buffer[i] = message[i];
        ++i;
    }
    buffer[i] = '\0';
    if (message[i] != '\0')
        return CX_ERANGE;
    return unknown ? CX_EINVAL : 0;
}

#if !__STDC_HOSTED__
namespace
{
void write_text(FILE* stream, const char* text) noexcept
{
    __SIZE_TYPE__ length = 0;
    while (text[length] != '\0')
        ++length;
    if (length != 0)
        (void)fwrite(text, 1, length, stream);
}
}

extern "C" void cx_perror(const char* prefix) noexcept
{
    const int error_number = *cx_errno_location();
    FILE* const stream = cx_stdio_stderr();
    if (!stream)
        return;
    if (prefix && *prefix)
    {
        write_text(stream, prefix);
        write_text(stream, ": ");
    }
    write_text(stream, cx_strerror(error_number));
    write_text(stream, "\n");
}

extern "C" void perror(const char* prefix) noexcept
{
    cx_perror(prefix);
}
#endif
