// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_linux_io.hpp>
using nfds_t = unsigned long;
struct pollfd { int fd; short events; short revents; };
static_assert(sizeof(pollfd)==8 && __builtin_offsetof(pollfd,revents)==6);
#define POLLIN 0x001
#define POLLPRI 0x002
#define POLLOUT 0x004
#define POLLERR 0x008
#define POLLHUP 0x010
#define POLLNVAL 0x020
extern "C" long cx_linux_poll(pollfd*,nfds_t,int) noexcept;
extern "C" inline int poll(pollfd* entries,nfds_t count,int timeout) noexcept {
    return cx::native::linux_io::result(cx_linux_poll(entries,count,timeout));
}
