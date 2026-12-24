// SPDX-License-Identifier: Apache-2.0
#include <cstdio>
#include <cx/errno.hpp>
#include <cx/stdio_format.hpp>

int failure(int line)
{
    (void)std::fprintf(stderr, "stream format unit failed at line %d\n", line);
    return 1;
}
#define EXPECT(condition) do { if (!(condition)) return failure(__LINE__); } while (false)
int write_va(std::FILE* file, const char* format, ...)
{
    __builtin_va_list args;
    __builtin_va_start(args, format);
    const int result = std::vfprintf(file, format, args);
    __builtin_va_end(args);
    return result;
}
int print_va(const char* format, ...)
{
    __builtin_va_list args;
    __builtin_va_start(args, format);
    const int result = std::vprintf(format, args);
    __builtin_va_end(args);
    return result;
}
int main(int argc, char** argv)
{
    EXPECT(argc == 2);
    std::FILE* file = std::fopen(argv[1], "w+b");
    EXPECT(file);
    EXPECT(write_va(file, "%s:%04d", "entry", 7) == 10);
    EXPECT(std::fprintf(file, "%600d", 9) == 600);
    EXPECT(std::ftell(file) == 610);
    EXPECT(std::fseek(file, 10, SEEK_SET) == 0 && std::fgetc(file) == ' ');
    EXPECT(std::fseek(file, 609, SEEK_SET) == 0 && std::fgetc(file) == '9');
    EXPECT(std::fseek(file, 0, SEEK_END) == 0);
    const long before = std::ftell(file);
    EXPECT(std::fprintf(file, "%f", 1.5) == EOF && std::ferror(file));
    EXPECT(*cx_errno_location() == CX_EINVAL);
    std::clearerr(file);
    EXPECT(std::ftell(file) == before);
    EXPECT(std::fprintf(file, "%*s", int(cx_stdio_format_limit) + 1, "") == EOF);
    EXPECT(std::ferror(file) && *cx_errno_location() == CX_EOVERFLOW);
    std::clearerr(file);
    EXPECT(std::ftell(file) == before);
    EXPECT(std::fclose(file) == 0);
    file = std::fopen(argv[1], "rb");
    EXPECT(file);
    EXPECT(std::fprintf(file, "%d", 7) == EOF && std::ferror(file));
    EXPECT(*cx_errno_location() == CX_EBADF && std::fclose(file) == 0);
    EXPECT(print_va("stream ready %d\n", 9) == 15);
    return 0;
}
