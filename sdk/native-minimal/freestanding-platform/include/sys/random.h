// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_linux_io.hpp>
#define GRND_NONBLOCK 1
#define GRND_RANDOM 2
extern "C" inline ssize_t getrandom(void* buffer,size_t count,unsigned flags) noexcept {
    return cx::native::linux_io::result(cx_linux_getrandom(buffer,count,flags));
}
