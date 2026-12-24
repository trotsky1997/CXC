// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "stdio.hpp"
extern "C" int fgetc(FILE*);
extern "C" int getc(FILE*);
extern "C" int getchar();
extern "C" int fputc(int, FILE*);
extern "C" int putc(int, FILE*);
extern "C" int putchar(int);
extern "C" char* fgets(char*, int, FILE*);
extern "C" int fputs(const char*, FILE*);
extern "C" int puts(const char*);
namespace std
{
using ::fgetc, ::getc, ::getchar, ::fputc, ::putc, ::putchar;
using ::fgets, ::fputs, ::puts;
}
