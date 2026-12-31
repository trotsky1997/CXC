// SPDX-License-Identifier: Apache-2.0
#include "kernel.hpp"
#if !defined(__linux__) || !defined(__x86_64__)
#error "Native abort requires Linux x86-64"
#endif

namespace {
// Linux rt_sigaction takes a kernel sigset of one word on x86-64.
// A default disposition uses no handler, flags, restorer or signal mask.
struct DefaultAction { unsigned long handler, flags, restorer, mask; };
static_assert(sizeof(DefaultAction)==32 && __builtin_offsetof(DefaultAction,mask)==24);

void raise_abort() noexcept {
    constexpr int number=6; // SIGABRT
    unsigned long mask=1UL<<(number-1);
    (void)kernel(14,1,reinterpret_cast<long>(&mask),0,sizeof(mask)); // rt_sigprocmask(SIG_UNBLOCK)
    const auto pid=kernel(39), tid=kernel(186);
    if (pid>0 && tid>0) (void)kernel(234,pid,tid,number); // tgkill
}
}

extern "C" [[noreturn]] void abort() noexcept {
    raise_abort();
    // A handler may return or ignore the first signal. Restore the default
    // disposition and target the calling thread again, including after fork.
    DefaultAction action{};
    (void)kernel(13,6,reinterpret_cast<long>(&action),0,sizeof(action.mask)); // rt_sigaction
    raise_abort();
    // Signal delivery may be unavailable under a restricted kernel policy.
    // Terminate the process without running any normal exit callbacks.
    (void)kernel(231,134); // exit_group
    __builtin_trap();
}
