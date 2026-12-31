#pragma once
// Stable live owner record. Zero-initialize once before reserve; never
// copy/reset a live or retired token. Child never releases this lease.
namespace cx::native::thread_abi {
struct alignas(8) WorkerLease { unsigned long long state; };
static_assert(sizeof(WorkerLease)==8 && alignof(WorkerLease)==8);
}
extern "C" int __cppgm_worker_reserve(cx::native::thread_abi::WorkerLease*) noexcept;
extern "C" void __cppgm_worker_release(cx::native::thread_abi::WorkerLease*) noexcept;
