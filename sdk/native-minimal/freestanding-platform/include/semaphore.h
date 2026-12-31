// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_linux_system.hpp>
#include <fcntl.h>

// Opaque glibc x86-64 semaphore. The same library owns all named
// semaphore handles and the shared backing storage behind them.
union sem_t { char __size[32]; long __align; };
static_assert(sizeof(sem_t)==32 && alignof(sem_t)==8);
#define SEM_FAILED ((sem_t*)0)
#define SEM_VALUE_MAX 2147483647
extern "C" {
sem_t* cx_system_sem_open(const char*,int,...) noexcept asm("sem_open");
int cx_system_sem_close(sem_t*) noexcept asm("sem_close");
int cx_system_sem_unlink(const char*) noexcept asm("sem_unlink");
int cx_system_sem_wait(sem_t*) asm("sem_wait");
int cx_system_sem_trywait(sem_t*) noexcept asm("sem_trywait");
int cx_system_sem_timedwait(sem_t*,const timespec*) asm("sem_timedwait");
int cx_system_sem_post(sem_t*) noexcept asm("sem_post");
}
inline sem_t* sem_open(const char* name,int flags,...) noexcept {
    sem_t* sem=nullptr;
    if(flags & O_CREAT) {
        __builtin_va_list args;
        __builtin_va_start(args,flags);
        const mode_t mode=__builtin_va_arg(args,mode_t);
        const unsigned initial=__builtin_va_arg(args,unsigned);
        __builtin_va_end(args);
        sem=cx_system_sem_open(name,flags,mode,initial);
    } else sem=cx_system_sem_open(name,flags);
    if(sem==SEM_FAILED)cx::native::linux_system::failed();
    return sem;
}
inline int sem_close(sem_t* sem) noexcept {
    return cx::native::linux_system::result(cx_system_sem_close(sem));
}
inline int sem_unlink(const char* name) noexcept {
    return cx::native::linux_system::result(cx_system_sem_unlink(name));
}
inline int sem_wait(sem_t* sem) {
    return cx::native::linux_system::result(cx_system_sem_wait(sem));
}
inline int sem_trywait(sem_t* sem) noexcept {
    return cx::native::linux_system::result(cx_system_sem_trywait(sem));
}
inline int sem_timedwait(sem_t* sem,const timespec* until) {
    return cx::native::linux_system::result(cx_system_sem_timedwait(sem,until));
}
inline int sem_post(sem_t* sem) noexcept {
    return cx::native::linux_system::result(cx_system_sem_post(sem));
}
