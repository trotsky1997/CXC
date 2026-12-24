// SPDX-License-Identifier: Apache-2.0
#include "include/cx/stdio_text.hpp"
extern "C" int cx_stdio_write_text(FILE*, const char*, bool) noexcept;
extern "C" char* cx_stdio_read_line(FILE*, char*, int) noexcept;
extern "C" int fgetc(FILE* file)
{
    unsigned char value;
    return fread(&value, 1, 1, file) == 1 ? static_cast<int>(value) : EOF;
}
extern "C" int getc(FILE* file) { return fgetc(file); }
extern "C" int getchar() { return fgetc(stdin); }
extern "C" int fputc(int character, FILE* file)
{
    const unsigned char value = static_cast<unsigned char>(character);
    return fwrite(&value, 1, 1, file) == 1 ? static_cast<int>(value) : EOF;
}
extern "C" int putc(int character, FILE* file) { return fputc(character, file); }
extern "C" int putchar(int character) { return fputc(character, stdout); }
extern "C" char* fgets(char* text, int capacity, FILE* file)
{
    return cx_stdio_read_line(file, text, capacity);
}
extern "C" int fputs(const char* text, FILE* file) { return cx_stdio_write_text(file, text, false); }
extern "C" int puts(const char* text) { return cx_stdio_write_text(stdout, text, true); }
