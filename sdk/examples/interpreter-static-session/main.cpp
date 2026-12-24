// SPDX-License-Identifier: Apache-2.0
#include <cx/interpreter_stream.hpp>
const unsigned char bytes[3] = {10, 20, 12};
struct Session {
    cx::interpret::memory_stream stream;
    Session() : stream(bytes, 3) { cx_write_string("static session initialized\n"); }
    ~Session() {
        if (stream.close()) cx_write_string("static session closed\n");
    }
};
Session& session() { static Session instance; return instance; }
int main() {
    Session& first = session();
    Session& second = session();
    if (&first != &second) return 1;
    unsigned char output[3] = {};
    if (first.stream.read(output, 3) != 3) return 2;
    if (output[0] + output[1] + output[2] != 42) return 3;
    cx_write_string("main sees 42\n");
    return 42;
}
