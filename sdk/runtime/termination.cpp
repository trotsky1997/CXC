// SPDX-License-Identifier: Apache-2.0
using usize = __SIZE_TYPE__;
extern "C" void* cxcrt_allocate(usize, usize) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;
extern "C" void cxcrt_finish() noexcept;
extern "C" [[noreturn]] void cxcrt_exit(int) noexcept;

extern "C" [[noreturn]] void abort() noexcept { __builtin_trap(); }
extern "C" [[noreturn]] void _Exit(int status) noexcept { cxcrt_exit(status); }
extern "C" [[noreturn]] void exit(int status) noexcept
{
	cxcrt_finish();
	cxcrt_exit(status);
}

namespace
{
struct Quick
{
	void (*fn)();
	Quick* next;
};
Quick* list;
}

extern "C" int at_quick_exit(void (*fn)()) noexcept
{
	if (!fn)
		return -1;
	auto* node = static_cast<Quick*>(cxcrt_allocate(sizeof(Quick), alignof(Quick)));
	if (!node)
		return -1;
	Quick state{fn, __atomic_load_n(&list, __ATOMIC_RELAXED)};
	do
	{
		__builtin_memcpy(node, &state, sizeof(state));
	} while (!__atomic_compare_exchange_n(&list, &state.next, node, false, __ATOMIC_RELEASE, __ATOMIC_RELAXED));
	return 0;
}

extern "C" [[noreturn]] void quick_exit(int status) noexcept
{
	Quick* head;
	while ((head = __atomic_load_n(&list, __ATOMIC_ACQUIRE)))
	{
		if (__atomic_compare_exchange_n(&list, &head, head->next, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
		{
			auto fn = head->fn;
			cxcrt_deallocate(head);
			fn();
		}
	}
	cxcrt_exit(status);
}
