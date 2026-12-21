// SPDX-License-Identifier: Apache-2.0
// One LIFO per thread. Removing a record before calling the destructor
// also supports a new function-local thread_local constructed during teardown.
using usize = __SIZE_TYPE__;
extern "C" void* cxcrt_allocate(usize, usize) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;

namespace
{
struct Record
{
	void (*destroy)(void*);
	void* value;
	Record* next;
};
constinit thread_local Record* top;
}

extern "C" int __cxa_thread_atexit(void (*destroy)(void*), void* value, void*) noexcept
{
	// The static runtime has one image and does not unload DSOs.
	auto* r = static_cast<Record*>(cxcrt_allocate(sizeof(Record), alignof(Record)));
	if (!r || !destroy)
		__builtin_trap();
	Record record{destroy, value, top};
	__builtin_memcpy(r, &record, sizeof(record));
	top = r;
	return 0;
}

extern "C" void cxcabi_finish_tls() noexcept
{
	while (top)
	{
		auto r = *top;
		cxcrt_deallocate(top);
		top = r.next;
		r.destroy(r.value);
	}
}
