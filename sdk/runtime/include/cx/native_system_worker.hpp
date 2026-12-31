// SPDX-License-Identifier: Apache-2.0
#pragma once
#if !defined(__CX_NATIVE_SYSTEM_ABI__) || !defined(__linux__) || !defined(__x86_64__) || __STDC_HOSTED__
#error "system workers require the selected Linux x86-64 shared ABI"
#endif

#include <cx/native_worker_lease_abi.hpp>
#include <new>
#include <pthread.h>
#include <sched.h>
#include <unistd.h>

extern "C" void __cppgm_finish_thread() noexcept;

namespace cx::native::system_worker {
struct Worker {
    thread_abi::WorkerLease lease{};
    pthread_t handle{};
    void (*entry)(void*);
    void* argument;
};

// The potentially throwing callback has a separate noexcept boundary.
// It must unwind or return before the runtime checks that the worker has
// no remaining exception frames. The entry itself only calls noexcept code.
inline void invoke(Worker* worker) noexcept {
    worker->entry(worker->argument);
}
inline void* enter(void* storage) noexcept {
    invoke(static_cast<Worker*>(storage));
    // Drain the CXC thread-local destruction list while the loader's
    // TLS block is still live. pthread_join waits for libc's teardown too.
    __cppgm_finish_thread();
    return nullptr;
}

inline void release(Worker* worker) noexcept {
    __cppgm_worker_release(&worker->lease);
    worker->~Worker();
    cxcrt_deallocate(worker);
}
}

// Use a separate start path: a raw clone cannot construct the dynamic
// loader's TCB and a native static TLS block must never replace its FS.
extern "C" inline void* cxcrt_launch(void (*entry)(void*),void* argument,__SIZE_TYPE__ stack_size) noexcept {
    using namespace cx::native::system_worker;
    if (!entry || (stack_size && stack_size<65536) || stack_size>__PTRDIFF_MAX__)
        return nullptr;
    void* storage=cxcrt_allocate(sizeof(Worker),alignof(Worker));
    if (!storage) return nullptr;
    auto* worker=::new(storage) Worker{};
    worker->entry=entry;
    worker->argument=argument;
    if (!__cppgm_worker_reserve(&worker->lease)) {
        worker->~Worker();
        cxcrt_deallocate(worker);
        return nullptr;
    }
    pthread_attr_t attributes;
    if (stack_size) {
        if (pthread_attr_init(&attributes)) {
            release(worker);
            return nullptr;
        }
        if (pthread_attr_setstacksize(&attributes,stack_size)) {
            pthread_attr_destroy(&attributes);
            release(worker);
            return nullptr;
        }
    }
    const int result=pthread_create(&worker->handle,stack_size?&attributes:nullptr,enter,worker);
    if (stack_size) pthread_attr_destroy(&attributes);
    if (!result) return worker;
    release(worker);
    return nullptr;
}

extern "C" inline bool cxcrt_join(void* handle) noexcept {
    using namespace cx::native::system_worker;
    auto* worker=static_cast<Worker*>(handle);
    if (!worker || pthread_equal(pthread_self(),worker->handle) || pthread_join(worker->handle,nullptr))
        return false;
    release(worker);
    return true;
}

extern "C" inline unsigned cxcrt_thread_id() noexcept {
    return static_cast<unsigned>(gettid());
}
extern "C" inline void cxcrt_thread_yield() noexcept {
    sched_yield();
}
extern "C" inline unsigned cxcrt_hardware_concurrency() noexcept {
    const long n=sysconf(_SC_NPROCESSORS_ONLN);
    return n>0 && static_cast<unsigned long>(n)<=~0u?static_cast<unsigned>(n):0;
}
