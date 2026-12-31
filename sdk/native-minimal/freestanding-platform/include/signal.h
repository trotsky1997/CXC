// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_linux_io.hpp>
using sig_atomic_t = int;
#define SIG_DFL ((::cx::native::linux_io::handler_type)0)
#define SIG_IGN ((::cx::native::linux_io::handler_type)1)
#define SIG_ERR ((::cx::native::linux_io::handler_type)-1L)
#define SIGHUP 1
#define SIGINT 2
#define SIGQUIT 3
#define SIGILL 4
#define SIGTRAP 5
#define SIGABRT 6
#define SIGBUS 7
#define SIGFPE 8
#define SIGKILL 9
#define SIGUSR1 10
#define SIGSEGV 11
#define SIGUSR2 12
#define SIGPIPE 13
#define SIGALRM 14
#define SIGTERM 15
#define SIGCHLD 17
#define SIGCONT 18
#define SIGSTOP 19
extern "C" {
inline int kill(pid_t pid,int number) noexcept {
    return cx::native::linux_io::result(cx_linux_kill(pid,number));
}
inline int raise(int number) noexcept {
    return cx::native::linux_io::result(cx_linux_tgkill(cx_linux_getpid(),cx_linux_gettid(),number));
}
inline cx::native::linux_io::handler_type signal(int number,cx::native::linux_io::handler_type next) noexcept {
    cx::native::linux_io::handler_type old=SIG_ERR;
    if(cx::native::linux_io::result(cx_linux_signal(number,next,&old))<0)return SIG_ERR;
    return old;
}
}
#if defined(__CX_NATIVE_SYSTEM_ABI__)
// Only the common Linux siginfo prefix is exposed.
struct siginfo_t {
    int si_signo,si_errno,si_code;
    alignas(8) unsigned char __payload[112];
};
static_assert(sizeof(siginfo_t)==128 && alignof(siginfo_t)==8);
extern "C" char* strsignal(int) noexcept;
#define SI_KERNEL 0x80
#define TRAP_BRKPT 1
#define TRAP_TRACE 2
#endif
