// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/stdio.hpp is the standalone stream API; use <cstdio> in a hosted program"
#endif

// This FILE belongs to cxlibc. It is deliberately opaque and does not use
// the host CRT's FILE layout, descriptor table or buffering state.
typedef struct cx_FILE FILE;

#ifndef EOF
#define EOF (-1)
#endif
#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif

extern "C" bool cx_stdio_init() noexcept;
extern "C" FILE* cx_stdio_stdin() noexcept;
extern "C" FILE* cx_stdio_stdout() noexcept;
extern "C" FILE* cx_stdio_stderr() noexcept;
#ifndef stdin
#define stdin (cx_stdio_stdin())
#define stdout (cx_stdio_stdout())
#define stderr (cx_stdio_stderr())
#endif

extern "C" FILE* fopen(const char*, const char*);
extern "C" int fclose(FILE*);
#if defined(__linux__) && defined(__x86_64__)
// POSIX descriptor stream bridge. fdopen consumes the caller's descriptor
// only on success; it never duplicates or truncates it. fileno borrows the
// actual descriptor (the stream retains sole close ownership).
extern "C" FILE* fdopen(int, const char*);
extern "C" int fileno(FILE*);
extern "C" int rename(const char*, const char*) noexcept;
namespace std { using ::rename; }
#endif
extern "C" __SIZE_TYPE__ fread(void*, __SIZE_TYPE__, __SIZE_TYPE__, FILE*);
extern "C" __SIZE_TYPE__ fwrite(const void*, __SIZE_TYPE__, __SIZE_TYPE__, FILE*);
extern "C" int ungetc(int, FILE*);
extern "C" int fflush(FILE*);
extern "C" int fseek(FILE*, long, int);
extern "C" long ftell(FILE*);
extern "C" void rewind(FILE*);
extern "C" int feof(FILE*);
extern "C" int ferror(FILE*);
extern "C" void clearerr(FILE*);
extern "C" void perror(const char*) noexcept;

// Explicit 64-bit positions are useful on LLP64 targets where C long is 32-bit.
extern "C" int cx_fseek64(FILE*, long long, int);
extern "C" long long cx_ftell64(FILE*);
#if defined(__linux__) && defined(__x86_64__) && __SIZEOF_LONG__ == 8
// The selected Linux ABI defines off_t as long. Keep the stream inside
// this runtime since a system FILE has a different representation.
extern "C" inline int fseeko(FILE* file, long offset, int origin) {
    return cx_fseek64(file, offset, origin);
}
extern "C" inline long ftello(FILE* file) {
    return static_cast<long>(cx_ftell64(file));
}
#endif

namespace std
{
using ::FILE;
using ::fopen, ::fclose, ::fread, ::fwrite, ::ungetc, ::fflush;
using ::fseek, ::ftell, ::rewind, ::feof, ::ferror, ::clearerr;
using ::perror;
}
