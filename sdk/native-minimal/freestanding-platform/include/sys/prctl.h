// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_linux_io.hpp>
#define PR_SET_PDEATHSIG 1
// The selected child supervisor only sets its parent-death signal.
extern "C" inline int prctl(int op,int number) noexcept {
    if(op!=PR_SET_PDEATHSIG){errno=EINVAL;return -1;}
    return cx::native::linux_io::result(cx_linux_set_parent_signal(number));
}
