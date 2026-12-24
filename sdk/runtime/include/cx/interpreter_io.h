// SPDX-License-Identifier: Apache-2.0
#ifndef CX_INTERPRETER_IO_H
#define CX_INTERPRETER_IO_H
#include <stddef.h>
#include <stdint.h>

// Explicit imports implemented by the CXC interpreter. They do not open host
// files and are not native SDK FILE replacements. Byte input uses the selected
// bounded callback; memory streams own byte copies inside one execution.
#ifdef __cplusplus
extern "C" {
#endif
size_t cx_read_bytes(void* destination, size_t count);
char* cx_read_line(char* destination, size_t size);
size_t cx_write_bytes(const void* source, size_t count);
size_t cx_write_string(const char* source);
uint64_t cx_memory_stream_open(const void* source, uint64_t length, int mode);
uint64_t cx_memory_stream_read(uint64_t handle, void* destination, uint64_t count);
uint64_t cx_memory_stream_write(uint64_t handle, const void* source, uint64_t count);
uint64_t cx_memory_stream_seek(uint64_t handle, int64_t offset, int origin);
uint64_t cx_memory_stream_tell(uint64_t handle);
int cx_memory_stream_close(uint64_t handle);
#ifdef __cplusplus
}
#endif
#endif
