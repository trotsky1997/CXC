// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__ || !defined(__linux__) || !defined(__x86_64__)
#error "selected pthread ABI declarations require freestanding Linux x86-64"
#endif
// Scalar Linux x86-64 ABI types used by OpenSSL's public declarations.
typedef unsigned long pthread_t;
typedef unsigned pthread_key_t;
typedef int pthread_once_t;
#define PTHREAD_ONCE_INIT 0

#if defined(__CX_NATIVE_SYSTEM_ABI__)
#include <sys/types.h>
struct timespec;
// glibc x86-64 opaque, caller-owned objects. All operations and lifetime
// transitions belong to the explicitly linked system library.
union pthread_attr_t { char __size[56]; long __align; };
union pthread_mutex_t { char __size[40]; long __align; };
union pthread_cond_t { char __size[48]; long long __align; };
union pthread_condattr_t { char __size[4]; int __align; };
union pthread_mutexattr_t { char __size[4]; int __align; };
static_assert(sizeof(pthread_attr_t)==56 && alignof(pthread_attr_t)==8);
static_assert(sizeof(pthread_mutex_t)==40 && alignof(pthread_mutex_t)==8);
static_assert(sizeof(pthread_cond_t)==48 && alignof(pthread_cond_t)==8);

#define PTHREAD_MUTEX_ERRORCHECK 2
#define PTHREAD_MUTEX_ROBUST 1
#define PTHREAD_PROCESS_SHARED 1
extern "C" {
int pthread_create(pthread_t*,const pthread_attr_t*,void*(*)(void*),void*) noexcept;
int pthread_join(pthread_t,void**);
pthread_t pthread_self() noexcept;
int pthread_equal(pthread_t,pthread_t) noexcept;
int pthread_attr_init(pthread_attr_t*) noexcept;
int pthread_attr_destroy(pthread_attr_t*) noexcept;
int pthread_attr_setstacksize(pthread_attr_t*,size_t) noexcept;
int pthread_mutex_init(pthread_mutex_t*,const pthread_mutexattr_t*) noexcept;
int pthread_mutex_destroy(pthread_mutex_t*) noexcept;
int pthread_mutex_lock(pthread_mutex_t*) noexcept;
int pthread_mutex_trylock(pthread_mutex_t*) noexcept;
int pthread_mutex_unlock(pthread_mutex_t*) noexcept;
int pthread_mutex_consistent(pthread_mutex_t*) noexcept;
int pthread_mutexattr_init(pthread_mutexattr_t*) noexcept;
int pthread_mutexattr_destroy(pthread_mutexattr_t*) noexcept;
int pthread_mutexattr_setpshared(pthread_mutexattr_t*,int) noexcept;
int pthread_mutexattr_setrobust(pthread_mutexattr_t*,int) noexcept;
int pthread_mutexattr_settype(pthread_mutexattr_t*,int) noexcept;
int pthread_cond_init(pthread_cond_t*,const pthread_condattr_t*) noexcept;
int pthread_cond_destroy(pthread_cond_t*) noexcept;
int pthread_cond_signal(pthread_cond_t*) noexcept;
int pthread_cond_broadcast(pthread_cond_t*) noexcept;
int pthread_cond_timedwait(pthread_cond_t*,pthread_mutex_t*,const timespec*);
int pthread_condattr_init(pthread_condattr_t*) noexcept;
int pthread_condattr_destroy(pthread_condattr_t*) noexcept;
int pthread_condattr_setpshared(pthread_condattr_t*,int) noexcept;
int pthread_condattr_setclock(pthread_condattr_t*,int) noexcept;
}
#endif
