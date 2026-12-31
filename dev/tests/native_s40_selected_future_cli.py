#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
from native_s40_selected_cases import run_cases


if __name__ == "__main__":
    run_cases("selected_future", {
        "async": ("future", "thread"),
        "promise": ("future",),
        "states": ("future",),
        "packaged": ("future", "stop_token"),
        "exception": ("future", "thread"),
        "retry": ("future",),
        "once": ("mutex", "cx/mutex.hpp"),
        "stop": ("stop_token", "cx/stop_token.hpp", "cx/jthread.hpp"),
        "wait": ("condition_variable", "cx/condition_variable.hpp"),
        "sleep": ("thread",),
        "semaphore": ("semaphore", "cx/semaphore.hpp"),
    }, component="worker", workers=("async", "once", "stop", "wait", "semaphore", "exception"),
              refusals=(("copy", "use of a deleted function"),))
