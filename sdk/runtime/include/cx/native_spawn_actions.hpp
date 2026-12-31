// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__ || !defined(__linux__) || !defined(__x86_64__)
#error "selected spawn actions require Native freestanding Linux x86-64"
#endif

namespace cx::native::spawn_detail {
enum class operation : int { duplicate, close_fd, open_fd, change_directory };
struct action {
    action* next;
    char* path;
    operation op;
    int fd;
    int argument;
    unsigned mode;
};
}
extern "C" long cx_linux_spawn(const char*,const char*,const cx::native::spawn_detail::action*,
                               char* const*,char* const*) noexcept;
