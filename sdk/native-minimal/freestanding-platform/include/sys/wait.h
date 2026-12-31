// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <signal.h>
#define WNOHANG 1
#define WUNTRACED 2
#define WCONTINUED 8
#define WIFEXITED(s) (((s)&127)==0)
#define WEXITSTATUS(s) (((s)>>8)&255)
#define WTERMSIG(s) ((s)&127)
#define WIFSTOPPED(s) (((s)&255)==127)
#define WSTOPSIG(s) WEXITSTATUS(s)
#define WIFCONTINUED(s) ((s)==65535)
#define WCOREDUMP(s) ((s)&128)
namespace cx::native::linux_io {
constexpr bool signaled(int status) noexcept {
    return (status&127)!=0 && (status&127)!=127;
}
}
#define WIFSIGNALED(s) (::cx::native::linux_io::signaled(s))
extern "C" inline pid_t waitpid(pid_t pid,int* status,int options) noexcept {
    return cx::native::linux_io::result(cx_linux_waitpid(pid,status,options));
}
