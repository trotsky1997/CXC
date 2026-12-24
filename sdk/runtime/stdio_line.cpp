// SPDX-License-Identifier: Apache-2.0
#include "cx/stdio_line.hpp"
#include "cx/errno.hpp"
extern "C" void* realloc(void*, __SIZE_TYPE__) noexcept;
namespace cxstdio {
line_result read_line(FILE* file, char* buffer, __SIZE_TYPE__ capacity) noexcept {
    if (!buffer || !capacity) {
        *cx_errno_location() = CX_EINVAL;
        return {0, line_status::io_error};
    }
    buffer[0] = '\0';
    if (!file) {
        *cx_errno_location() = CX_EBADF;
        return {0, line_status::io_error};
    }
    if (capacity == 1) return {0, line_status::prefix};
    __SIZE_TYPE__ written = 0;
    while (written < capacity - 1) {
        const int byte = fgetc(file);
        if (byte == EOF) {
            buffer[written] = '\0';
            return {written, ferror(file) ? line_status::io_error : line_status::eof};
        }
        buffer[written++] = static_cast<char>(static_cast<unsigned char>(byte));
        if (byte == '\n') { buffer[written] = '\0'; return {written, line_status::complete}; }
    }
    buffer[written] = '\0';
    return {written, line_status::prefix};
}
write_result write_span(FILE* file, const char* data, __SIZE_TYPE__ size) noexcept {
    if (!file || (!data && size)) {
        *cx_errno_location() = !file ? CX_EBADF : CX_EINVAL;
        return {0, line_status::io_error};
    }
    if (!size) return {0, line_status::complete};
    const auto written = fwrite(data, 1, size, file);
    return {written, written == size ? line_status::complete : line_status::io_error};
}
}
namespace {
using usize = __SIZE_TYPE__;
using count_type = __PTRDIFF_TYPE__;
constexpr usize count_max = static_cast<usize>(__PTRDIFF_MAX__);
bool reserve(char** line, usize* capacity, usize required) noexcept {
    if (*line && *capacity >= required) return true;
    usize size = *line ? *capacity : 0;
    if (size < 128) size = 128;
    while (size < required) {
        if (size > count_max / 2) { size = required; break; }
        size *= 2;
    }
    void* replacement = realloc(*line, size);
    if (!replacement) { *cx_errno_location() = CX_ENOMEM; return false; }
    *line = static_cast<char*>(replacement);
    *capacity = size;
    return true;
}
}
extern "C" count_type getdelim(char** line, usize* capacity, int delimiter, FILE* file) {
    if (!line || !capacity || !file) {
        *cx_errno_location() = !file ? CX_EBADF : CX_EINVAL;
        return -1;
    }
    usize used = 0;
    // Reserve room before consuming bytes so allocation failure cannot silently
    // discard the next byte from the caller's stream.
    if (!reserve(line, capacity, 2)) return -1;
    (*line)[0] = '\0';
    const unsigned char stop = static_cast<unsigned char>(delimiter);
    for (;;) {
        if (used >= count_max) { *cx_errno_location() = CX_EOVERFLOW; return -1; }
        if (!reserve(line, capacity, used + 2)) return -1;
        const int byte = fgetc(file);
        if (byte == EOF) return ferror(file) || !used ? -1 : static_cast<count_type>(used);
        (*line)[used++] = static_cast<char>(static_cast<unsigned char>(byte));
        (*line)[used] = '\0';
        if (static_cast<unsigned char>(byte) == stop) return static_cast<count_type>(used);
    }
}
extern "C" count_type getline(char** line, usize* capacity, FILE* file) {
    return getdelim(line, capacity, '\n', file);
}
