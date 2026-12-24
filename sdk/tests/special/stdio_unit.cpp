// SPDX-License-Identifier: Apache-2.0
#include <cstdio>
#include <cx/errno.hpp>

int failure(int line)
{
    (void)std::fprintf(stderr, "stdio unit failed at line %d\n", line);
    return 1;
}
#define EXPECT(condition) do { if (!(condition)) return failure(__LINE__); } while (false)

bool equal(const char* left, const char* right)
{
    while (*left && *left == *right) { ++left; ++right; }
    return *left == *right;
}

int main(int argc, char** argv)
{
    EXPECT(argc == 2);
    EXPECT(stdin && stdout && stderr);
    EXPECT(stdin == cx_stdio_stdin() && stdout == cx_stdio_stdout() && stderr == cx_stdio_stderr());
    EXPECT(cx_stdio_init());
    std::FILE* file = std::fopen(argv[1], "wb");
    EXPECT(file);
    EXPECT(std::fwrite("abcde", 1, 5, file) == 5);
    EXPECT(std::ftell(file) == 5);
    EXPECT(std::fflush(file) == 0);
    EXPECT(std::fclose(file) == 0);

    file = std::fopen(argv[1], "rb");
    EXPECT(file);
    char bytes[7] = {'?', '?', '?', '?', '?', '!', '!'};
    // One complete 3-byte element and two bytes of the incomplete next one.
    EXPECT(std::fread(bytes, 3, 2, file) == 1);
    EXPECT(bytes[0] == 'a' && bytes[1] == 'b' && bytes[2] == 'c' && bytes[3] == 'd' && bytes[4] == 'e');
    EXPECT(bytes[5] == '!' && bytes[6] == '!');
    EXPECT(std::feof(file) != 0 && std::ferror(file) == 0 && std::ftell(file) == 5);
    EXPECT(std::fread(bytes, 1, 1, file) == 0);
    EXPECT(std::fread(bytes, 0, 2, file) == 0);
    std::clearerr(file);
    EXPECT(std::feof(file) == 0);
    EXPECT(std::fseek(file, 0, SEEK_SET) == 0);
    EXPECT(std::fgetc(file) == 'a');
    EXPECT(std::fwrite("x", 1, 1, file) == 0 && std::ferror(file) != 0);
    EXPECT(*cx_errno_location() == CX_EBADF);
    std::clearerr(file);
    EXPECT(std::ferror(file) == 0);
    EXPECT(std::fclose(file) == 0);

    file = std::fopen(argv[1], "r+b");
    EXPECT(file);
    EXPECT(std::fseek(file, 1, SEEK_SET) == 0);
    EXPECT(std::fputc('Z', file) == 'Z');
    EXPECT(std::fseek(file, 0, SEEK_SET) == 0);
    char changed[6] = {};
    EXPECT(std::fread(changed, 1, 5, file) == 5 && equal(changed, "aZcde"));
    EXPECT(std::fclose(file) == 0);

    file = std::fopen(argv[1], "a+b");
    EXPECT(file && std::fgetc(file) == 'a');
    EXPECT(std::fseek(file, 0, SEEK_SET) == 0);
    EXPECT(std::fwrite("Q", 1, 1, file) == 1);
    EXPECT(std::fflush(file) == 0 && std::fseek(file, 0, SEEK_SET) == 0);
    char appended[9] = {};
    EXPECT(std::fread(appended, 1, 6, file) == 6 && equal(appended, "aZcdeQ"));
    EXPECT(std::fseek(file, 0, SEEK_SET) == 0 && std::fputc('R', file) == 'R');
    EXPECT(std::fclose(file) == 0);
    file = std::fopen(argv[1], "ab");
    EXPECT(file && std::fseek(file, 0, SEEK_SET) == 0);
    EXPECT(std::fputc('S', file) == 'S' && std::fclose(file) == 0);
    file = std::fopen(argv[1], "rb");
    EXPECT(file);
    EXPECT(std::fread(appended, 1, 8, file) == 8 && equal(appended, "aZcdeQRS"));
    EXPECT(cx_fseek64(file, 1LL << 33, SEEK_SET) == 0 && cx_ftell64(file) == (1LL << 33));
    if (sizeof(long) == 4)
    {
        EXPECT(std::ftell(file) == -1 && *cx_errno_location() == CX_EOVERFLOW);
        EXPECT(std::ferror(file) != 0);
    }
    std::rewind(file);
    EXPECT(std::ftell(file) == 0 && !std::feof(file) && !std::ferror(file));
    EXPECT(std::fclose(file) == 0);

    char name[4096];
    const int name_length = std::snprintf(name, sizeof(name), "%s.exclusive", argv[1]);
    EXPECT(name_length > 0 && name_length < static_cast<int>(sizeof(name)));
    file = std::fopen(name, "wbx");
    EXPECT(file && std::fclose(file) == 0);
    EXPECT(std::fopen(name, "wx") == nullptr && *cx_errno_location() == CX_EEXIST);
    EXPECT(std::fopen(name, "r++") == nullptr && *cx_errno_location() == CX_EINVAL);
    // Sequential reopen/close also exercises ownership without using a closed FILE.
    for (int i = 0; i < 64; ++i)
    {
        file = std::fopen(name, "rb");
        EXPECT(file && std::fclose(file) == 0);
    }

    file = std::fopen(argv[1], "wb");
    EXPECT(file && std::fputs("alpha\nbeta", file) >= 0 && std::fclose(file) == 0);
    file = std::fopen(argv[1], "rb");
    EXPECT(file);
    char line[5] = {};
    EXPECT(std::fgets(line, sizeof(line), file) == line && equal(line, "alph"));
    EXPECT(std::fgets(line, sizeof(line), file) == line && equal(line, "a\n"));
    EXPECT(std::fgets(line, sizeof(line), file) == line && equal(line, "beta"));
    EXPECT(std::fgets(line, sizeof(line), file) == nullptr && std::feof(file));
    std::rewind(file);
    line[0] = '?';
    EXPECT(std::fgets(line, 1, file) == line && !line[0] && std::ftell(file) == 0);
    EXPECT(std::getc(file) == 'a' && std::fclose(file) == 0);
    EXPECT(std::fflush(nullptr) == 0);
    EXPECT(std::printf("stdio ready %d\n", 7) == 14);
    return 0;
}
