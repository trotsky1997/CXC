// SPDX-License-Identifier: Apache-2.0
// Joinable workers in a standalone executable. There is exactly one owner
// of the returned handle. Only a successful join releases its storage.
using usize = __SIZE_TYPE__;
using Entry = void (*)(void*);
extern "C" void* cxcrt_allocate(usize, usize) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;
#ifdef _WIN64
extern "C" void cxcabi_finish_tls() noexcept;
#else
extern "C" void __cppgm_finish_thread() noexcept;
#endif

#ifdef _WIN64
extern "C"
{
using WinEntry = unsigned long (__stdcall*)(void*);
__declspec(dllimport) void* __stdcall CreateThread(void*, usize, WinEntry, void*, unsigned long, unsigned long*);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void*, unsigned long);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId();
__declspec(dllimport) int __stdcall QueryPerformanceCounter(long long*);
__declspec(dllimport) int __stdcall QueryPerformanceFrequency(long long*);
__declspec(dllimport) int __stdcall CloseHandle(void*);
__declspec(dllimport) int __stdcall SwitchToThread();
__declspec(dllimport) unsigned long __stdcall GetActiveProcessorCount(unsigned short);
}
#elif defined(__linux__) && defined(__x86_64__)
#include "kernel.hpp"
#include "include/cx/native_worker_lease_abi.hpp"
#include "include/cx/native_placement_new.hpp"
extern "C" void* cxcrt_make_tls() noexcept;
extern "C" void cxcrt_free_tls(void*) noexcept;
extern "C" void cxcrt_stack_bounds(void*, usize, usize) noexcept;
#else
#error No native thread implementation for this target
#endif

namespace
{
struct Worker
{
	Entry entry;
	void* argument;
	unsigned published;
	unsigned lifetime;
	unsigned long id;
#ifdef _WIN64
	void* handle;
#else
	cx::native::thread_abi::WorkerLease lease;
	void* tls;
	void* stack;
	usize length;
	int tid;
#endif
};

enum : unsigned { running, finished, detached };


void run(Worker* worker) noexcept
{
	while (!__atomic_load_n(&worker->published, __ATOMIC_ACQUIRE))
		__builtin_ia32_pause();
	worker->entry(worker->argument);
#ifdef _WIN64
	cxcabi_finish_tls();
	if (__atomic_exchange_n(&worker->lifetime, finished, __ATOMIC_ACQ_REL) == detached)
		cxcrt_deallocate(worker);
#endif
}

#ifdef _WIN64
unsigned long __stdcall start(void* ptr) noexcept
{
	run(static_cast<Worker*>(ptr));
	return 0;
}
#else
// clone(2) changes RSP in the child. No compiler-generated stack frame can
// span this syscall. Save one pointer in the child's aligned stack and enter
// a fresh SysV frame. CLONE_PARENT_SETTID and CHILD_CLEARTID use the same
// word, so a fast exit cannot be lost to a later store by the parent.
extern "C" long cxcrt_clone(void*, Worker*, int*, void*) noexcept;
extern "C" [[gnu::used]] void cxcrt_thread_entry(Worker* w) noexcept { run(w); }
// The entry frame has already returned and generated per-thread finish
// has drained TLS destructors. Publish completion before thread-only exit.
extern "C" [[gnu::used]] void cxcrt_thread_complete(Worker* w) noexcept {
    __atomic_store_n(&w->lifetime,finished,__ATOMIC_RELEASE);
}

asm(".text\n"
    ".globl cxcrt_clone\n"
    ".hidden cxcrt_clone\n"
    ".type cxcrt_clone,@function\n"
    "cxcrt_clone:\n"
    "mov %rcx,%r8\n"
    "mov %rdx,%r10\n"
    "mov %rsi,-16(%rdi)\n"
    "lea -16(%rdi),%rsi\n"
    // VM, FS, FILES, SIGHAND, THREAD, SYSVSEM, SETTLS, PARENT_SETTID, CHILD_CLEARTID
    "mov $0x3d0f00,%edi\n"
    "mov $56,%eax\n"
    "syscall\n"
    "test %rax,%rax\n"
    "jnz 1f\n"
    "xor %ebp,%ebp\n"
    "mov (%rsp),%rdi\n"
    "call cxcrt_thread_entry\n"
    "call __cppgm_finish_thread\n"
    "mov (%rsp),%rdi\n"
    "call cxcrt_thread_complete\n"
    "mov $60,%eax\n" // exit the worker, never exit_group
    "xor %edi,%edi\n"
    "syscall\n"
    "ud2\n"
    "1: ret\n"
    ".size cxcrt_clone,.-cxcrt_clone\n");

bool start(Worker* w, usize stack_size) noexcept
{
	constexpr usize page = 4096;
	if (!stack_size)
		stack_size = 2 * 1024 * 1024;
	if (stack_size < 64 * 1024 || stack_size > __PTRDIFF_MAX__ - 2 * page)
		return false;
	w->length = ((stack_size + page - 1) & ~(page - 1)) + page;
	const long base = kernel(9, 0, long(w->length), 3, 0x20022, -1); // MAP_STACK, anonymous
	if (base < 0)
		return false;
	w->stack = reinterpret_cast<void*>(base);
	if (kernel(10, base, page, 0)) // mprotect a guard page below the stack
		return false;
	w->tls = cxcrt_make_tls();
	if (!w->tls)
		return false;
	cxcrt_stack_bounds(w->tls, usize(base) + page, usize(base) + w->length);
	const auto id = cxcrt_clone(static_cast<char*>(w->stack) + w->length, w, &w->tid, w->tls);
	if (id <= 0)
		return false;
	w->id = static_cast<unsigned long>(id);
	return true;
}

void reclaim(Worker* w) noexcept
{
	cxcrt_free_tls(w->tls);
	if (w->stack && kernel(11, reinterpret_cast<long>(w->stack), long(w->length)))
		__builtin_trap();
}
#endif
}

extern "C" unsigned cxcrt_thread_id() noexcept
{
#ifdef _WIN64
	return GetCurrentThreadId();
#else
	return static_cast<unsigned>(kernel(186)); // gettid
#endif
}

extern "C" void cxcrt_thread_yield() noexcept
{
#ifdef _WIN64
	SwitchToThread();
#else
	kernel(24); // sched_yield
#endif
}

extern "C" void* cxcrt_launch(Entry fn, void* arg, usize stack_size) noexcept
{
	if (!fn || (stack_size && stack_size < 64 * 1024) || stack_size > __PTRDIFF_MAX__)
		return nullptr;
	void* storage = cxcrt_allocate(sizeof(Worker), alignof(Worker));
	if (!storage)
		return nullptr;
#ifdef _WIN64
	auto* w = static_cast<Worker*>(storage);
	Worker state{};
	state.entry = fn;
	state.argument = arg;
	__builtin_memcpy(w, &state, sizeof(state));
#else
	auto* w = ::new(storage) Worker{};
	w->entry = fn;
	w->argument = arg;
	// The lease address belongs to this stable Worker record; reserve
	// before any child stack, TLS, publication or clone allocation.
	// A refused reservation is not a live token and must not release.
	w->lease.state = 0;
	if (!__cppgm_worker_reserve(&w->lease))
	{
		w->~Worker();
		cxcrt_deallocate(w);
		return nullptr;
	}
#endif
	__atomic_store_n(&w->published, 1u, __ATOMIC_RELEASE);
#ifdef _WIN64
	// STACK_SIZE_PARAM_IS_A_RESERVATION. Windows supplies the guard page.
	w->handle = CreateThread(nullptr, stack_size, start, w, stack_size ? 0x10000UL : 0, &w->id);
	if (w->handle)
		return w;
#else
	if (start(w, stack_size))
		return w;
	reclaim(w);
	__cppgm_worker_release(&w->lease);
	w->~Worker();
#endif
	cxcrt_deallocate(w);
	return nullptr;
}

#ifdef _WIN64

namespace
{
unsigned long long worker_monotonic_ns() noexcept
{
#ifdef _WIN64
    long long count,frequency;
    if (!QueryPerformanceFrequency(&frequency) || frequency<=0 ||
        !QueryPerformanceCounter(&count) || count<0)
        __builtin_trap();
    const auto value=__uint128_t(count)*1000000000/__uint128_t(frequency);
#else
    struct Timestamp { long seconds,nanos; } time{};
    if (kernel(228,1,reinterpret_cast<long>(&time)) || time.seconds<0)
        __builtin_trap();
    const auto value=__uint128_t(time.seconds)*1000000000+
                     static_cast<unsigned long long>(time.nanos);
#endif
    constexpr unsigned long long maximum=0x7fffffffffffffffULL;
    return value>maximum?maximum:static_cast<unsigned long long>(value);
}
}

// Observe full native thread completion without consuming the unique handle.
// 1 = complete, 0 = deadline elapsed, -1 = invalid handle or OS wait error.
extern "C" int cxcrt_worker_wait_until(void* handle,unsigned long long end) noexcept
{
    auto* worker=static_cast<Worker*>(handle);
    if (!worker)return -1;
    for (;;)
    {
#ifdef _WIN64
        const auto poll=WaitForSingleObject(worker->handle,0);
        if (poll==0)return 1;
        if (poll!=258)return -1; // WAIT_TIMEOUT
#else
        const int tid=__atomic_load_n(&worker->tid,__ATOMIC_ACQUIRE);
        if (!tid)return 1;
#endif
        const auto now=worker_monotonic_ns();
        if (now>=end)return 0;
#ifdef _WIN64
        const auto millis=1+(end-now-1)/1000000;
        const auto slice=static_cast<unsigned long>(millis<0xffffffffULL?millis:0xfffffffeULL);
        const auto status=WaitForSingleObject(worker->handle,slice);
        if (status==0)return 1;
        if (status!=258)return -1;
#else
        struct Timestamp { long seconds,nanos; } time{long(end/1000000000),long(end%1000000000)};
        // CHILD_CLEARTID uses shared futex wakeups; PRIVATE would miss exit.
        const long status=kernel(202,reinterpret_cast<long>(&worker->tid),9,tid,
                                 reinterpret_cast<long>(&time),0,-1);
        if (status && status!=-4 && status!=-11 && status!=-110)return -1;
#endif
    }
}

#endif

extern "C" bool cxcrt_join(void* handle) noexcept
{
	auto* w = static_cast<Worker*>(handle);
	if (!w)
		return false;
#ifdef _WIN64
	if ((GetCurrentThreadId() == w->id && WaitForSingleObject(w->handle, 0) != 0)
	    || WaitForSingleObject(w->handle, 0xffffffffUL) != 0)
		return false;
	if (!CloseHandle(w->handle))
		return false;
#else
	const auto self = static_cast<int>(cxcrt_thread_id());
	while (const int tid = __atomic_load_n(&w->tid, __ATOMIC_ACQUIRE))
	{
		if (tid == self)
			return false;
		// Kernel CHILD_CLEARTID wakeups are shared futex wakeups. Waiting
		// for the completion flag alone could reclaim a still-live stack.
		long rc = kernel(202, reinterpret_cast<long>(&w->tid), 0, tid);
		if (rc < 0 && rc != -4 && rc != -11) // EINTR, EAGAIN
			return false;
	}
#endif
	if (__atomic_load_n(&w->lifetime, __ATOMIC_ACQUIRE) != finished)
		__builtin_trap();
#ifndef _WIN64
	// The owning joiner alone consumes the live lease, only after
	// child-clear-tid, completion, and actual stack/TLS reclamation.
	reclaim(w);
	__cppgm_worker_release(&w->lease);
	w->~Worker();
#endif
	cxcrt_deallocate(w);
	return true;
}

#ifdef _WIN64
extern "C" unsigned cxcrt_worker_id(const void* handle) noexcept
{
	return handle ? static_cast<unsigned>(static_cast<const Worker*>(handle)->id) : 0;
}

#endif
#ifdef _WIN64
extern "C" bool cxcrt_detach(void* handle) noexcept
{
	auto* w = static_cast<Worker*>(handle);
	if (!w)
		return false;
#ifdef _WIN64
	if (!CloseHandle(w->handle))
		return false;
#endif
	unsigned expected = running;
	if (__atomic_compare_exchange_n(&w->lifetime, &expected, detached, false,
	                                __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
		return true;
	// The worker finished first. No code on that thread will read w again.
#ifdef _WIN64
	cxcrt_deallocate(w);
	return true;
#else
	return cxcrt_join(w); // wait out clear_child_tid before releasing the stack
#endif
}
#endif

extern "C" unsigned cxcrt_hardware_concurrency() noexcept
{
#ifdef _WIN64
	return GetActiveProcessorCount(0xffff);
#else
	unsigned char mask[1024];
	const long bytes = kernel(204, 0, sizeof(mask), reinterpret_cast<long>(mask)); // sched_getaffinity
	if (bytes <= 0 || static_cast<usize>(bytes) > sizeof(mask)) return 0;
	unsigned count = 0;
	for (long i = 0; i < bytes; ++i)
		count += __builtin_popcount(mask[i]);
	return count;
#endif
}
