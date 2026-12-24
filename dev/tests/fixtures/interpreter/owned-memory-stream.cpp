#include <cx/interpreter_stream.hpp>
int main() {
    const unsigned char bytes[3] = {10, 20, 12};
    unsigned char output[3] = {};
    cx::interpret::memory_stream first(bytes, 3);
    cx::interpret::memory_stream second(static_cast<cx::interpret::memory_stream&&>(first));
    if (first.is_open() || !second.is_open()) return 1;
    if (second.read(output, 3) != 3 || output[0] + output[1] + output[2] != 42) return 2;
    if (second.tell() != 3 || second.seek(0) != 0) return 3;
    cx::interpret::memory_stream third(bytes, 3, cx::interpret::stream_mode::read_write);
    third = static_cast<cx::interpret::memory_stream&&>(second);
    if (second.is_open() || !third.is_open()) return 4;
    const auto raw = third.release();
    if (third.is_open() || cx_memory_stream_close(raw) != 0) return 5;
    return first.close() && second.close() && third.close() ? 42 : 6;
}
// A future source test chooses this entry to observe the real close, rather
// than relying on a counter in a second implementation of the C imports.
extern "C" int stale_after_scope() {
    const unsigned char byte = 42;
    uint64_t handle = 0;
    { cx::interpret::memory_stream stream(&byte, 1); handle = stream.native_handle(); }
    return static_cast<int>(cx_memory_stream_tell(handle));
}
