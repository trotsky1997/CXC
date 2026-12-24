// SPDX-License-Identifier: Apache-2.0
#include "session.hpp"
#include <cx/interpreter_io.h>
int main() {
    // With the package's 256-object/stream budget, leaked member handles would
    // exhaust the run. Completed member construction must be unwound even
    // though PendingSession's constructor never completes.
    for (int i = 0; i < 300; ++i) {
        try { construct_pending_session(); return 1; }
        catch (const SessionError& error) { if (error.code != 42) return 2; }
    }
    if (incomplete_session_destructors() != 0) return 3;
    try {
        try { process_owned_record(); return 4; }
        catch (SessionError& error) { if (error.code != 42) return 5; throw; }
    } catch (const SessionFailure& complete) {
        if (complete.marker != 91 || complete.code != 42) return 6;
    }
    cx_write_string("owned session = 42\n");
    return 42;
}
