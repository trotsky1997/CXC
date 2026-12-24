// SPDX-License-Identifier: Apache-2.0
#include "session.hpp"
#include <cx/interpreter_stream.hpp>
namespace {
const unsigned char record[3] = {10, 20, 12};
int incomplete = 0;
struct PendingSession {
    cx::interpret::memory_stream stream;
    PendingSession() : stream(record, 3) { throw SessionFailure(42); }
    ~PendingSession() { ++incomplete; }
};
}
void construct_pending_session() { PendingSession pending; }
int incomplete_session_destructors() { return incomplete; }
void process_owned_record() {
    cx::interpret::memory_stream original(record, 3);
    cx::interpret::memory_stream stream(static_cast<cx::interpret::memory_stream&&>(original));
    if (original.is_open()) throw SessionFailure(-1);
    unsigned char data[3] = {};
    if (stream.read(data, 3) != 3) throw SessionFailure(-2);
    throw SessionFailure(data[0] + data[1] + data[2]);
}
