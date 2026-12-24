// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/interpreter_io.h>

namespace cx::interpret {
enum class stream_mode : int { read_only = 0, read_write = 1 };
enum class seek_origin : int { begin = 0, current = 1, end = 2 };

// Owns one explicit interpreter memory-stream handle. The stream owns a byte
// copy, not the caller's input buffer. These imports are implemented by the
// LowIR interpreter, not a native host FILE/OS-handle adapter.
class memory_stream {
    uint64_t handle_ = 0;
public:
    memory_stream() noexcept = default;
    memory_stream(const void* data, uint64_t bytes, stream_mode mode = stream_mode::read_only)
        : handle_(cx_memory_stream_open(data, bytes, static_cast<int>(mode))) {}
    memory_stream(const memory_stream&) = delete;
    memory_stream& operator=(const memory_stream&) = delete;
    memory_stream(memory_stream&& other) noexcept : handle_(other.release()) {}
    memory_stream& operator=(memory_stream&& other) noexcept {
        if (this != &other) { close(); handle_ = other.release(); }
        return *this;
    }
    ~memory_stream() { close(); }

    bool is_open() const noexcept { return handle_ != 0; }
    explicit operator bool() const noexcept { return is_open(); }
    // Borrowing the value does not transfer ownership. The borrower must not
    // close it while this object owns it; release() is the ownership transfer.
    uint64_t native_handle() const noexcept { return handle_; }
    uint64_t release() noexcept {
        const uint64_t value = handle_; handle_ = 0; return value;
    }
    bool close() noexcept {
        if (!handle_) return true;
        const uint64_t value = release();
        return cx_memory_stream_close(value) == 0;
    }
    void swap(memory_stream& other) noexcept {
        const uint64_t value = handle_; handle_ = other.handle_; other.handle_ = value;
    }
    uint64_t read(void* destination, uint64_t bytes) {
        return cx_memory_stream_read(handle_, destination, bytes);
    }
    uint64_t write(const void* source, uint64_t bytes) {
        return cx_memory_stream_write(handle_, source, bytes);
    }
    uint64_t seek(int64_t offset, seek_origin origin = seek_origin::begin) {
        return cx_memory_stream_seek(handle_, offset, static_cast<int>(origin));
    }
    uint64_t tell() const { return cx_memory_stream_tell(handle_); }
};
inline void swap(memory_stream& first, memory_stream& second) noexcept { first.swap(second); }
}
