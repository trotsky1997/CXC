// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_linux_system.hpp>
#include <sys/types.h>

// Linux x86-64 glibc request ABI used by the existing CX debugger.
enum __ptrace_request {
    PTRACE_TRACEME=0, PTRACE_PEEKTEXT=1, PTRACE_PEEKDATA=2, PTRACE_POKETEXT=4,
    PTRACE_CONT=7, PTRACE_SINGLESTEP=9, PTRACE_GETREGS=12, PTRACE_SETREGS=13,
    PTRACE_SETOPTIONS=0x4200, PTRACE_GETSIGINFO=0x4202
};
#define PTRACE_O_TRACEEXEC 0x10
#define PTRACE_O_EXITKILL 0x100000
#define PTRACE_EVENT_EXEC 4
extern "C" long cx_system_ptrace(__ptrace_request,...) noexcept asm("ptrace");
inline long ptrace(__ptrace_request request,pid_t pid,void* address,void* data) noexcept {
    // A successful glibc peek can return the all-ones word.
    *__errno_location()=0;
    const long result=cx_system_ptrace(request,pid,address,data);
    if(result==-1)errno=cx_errno_from_os(*__errno_location());
    return result;
}
