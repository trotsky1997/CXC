// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "stdio_text.hpp"

namespace cxstdio {
enum class line_status {
    complete, // Newline was read and included in the buffer.
    prefix,   // Buffer filled before newline; call again to continue.
    eof,      // written may contain a final unterminated line.
    io_error
};
struct line_result {
    __SIZE_TYPE__ written; // Excludes the trailing NUL; embedded NUL is data.
    line_status status;
};
// capacity includes a NUL slot. Capacity one returns prefix without reading.
// Invalid arguments set CX_EINVAL/CX_EBADF; positive-capacity output is NUL
// terminated, including on EOF and IO failure.
line_result read_line(FILE* file, char* buffer, __SIZE_TYPE__ capacity) noexcept;
struct write_result { __SIZE_TYPE__ written; line_status status; };
// Writes exactly size bytes, without appending newline or NUL. The byte count
// remains useful when an IO error follows a successfully written prefix.
write_result write_span(FILE* file, const char* data, __SIZE_TYPE__ size) noexcept;
}

// POSIX-compatible byte-line extensions for cxlib's own FILE. The caller owns
// *line and releases it with free(). A null *line starts allocation regardless
// of *capacity. On error any accepted prefix remains NUL terminated; the buffer
// remains caller-owned. EOF before any byte returns -1 without changing errno.
// Return counts include the delimiter, but exclude the trailing NUL.
extern "C" __PTRDIFF_TYPE__ getdelim(char** line, __SIZE_TYPE__* capacity,
                                    int delimiter, FILE* file);
extern "C" __PTRDIFF_TYPE__ getline(char** line, __SIZE_TYPE__* capacity, FILE* file);
