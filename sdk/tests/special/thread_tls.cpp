// SPDX-License-Identifier: Apache-2.0
#include <cx/freestanding.hpp>

extern thread_local unsigned token;
unsigned* check_template(unsigned);
void enter_during_teardown(unsigned*);
namespace
{
unsigned ready, go, once;
struct Global
{
	Global()
	{
		if (check_template(42) != &token || token != 42)
			cxcrt_exit(20);
	}
	~Global()
	{
		if (token != 99)
			cxcrt_exit(21);
	}
} global;
struct MainCleanup { ~MainCleanup() { token = 99; } };
thread_local MainCleanup on_exit;

struct Result
{
	void* handle;
	unsigned data;
	unsigned id;
	unsigned order;
	bool passed;
};
struct Cleanup
{
	Result* result;
	unsigned digit;
	~Cleanup()
	{
		auto& order = result->order;
		order = 10 * order + digit;
		if (digit == 2)
			enter_during_teardown(&order);
	}
};

void worker(void* ctx)
{
	auto& r = *static_cast<Result*>(ctx);
	thread_local Cleanup first{&r, 1};
	thread_local Cleanup second{&r, 2};
	static unsigned initial = __atomic_add_fetch(&once, 1u, __ATOMIC_RELAXED);
	r.id = cxcrt_thread_id();
	unsigned* p = check_template(r.data);
	__atomic_add_fetch(&ready, 1u, __ATOMIC_RELEASE);
	while (!__atomic_load_n(&go, __ATOMIC_ACQUIRE))
		cxcrt_wait32(&go, 0);
	r.passed = !cxcrt_join(r.handle) && p == &token && token == r.data && initial == 1;
}

void quick(void* ctx) { ++*static_cast<unsigned*>(ctx); }
}

int main()
{
	(void)&on_exit;
	if (cxcrt_join(nullptr) || cxcrt_launch(nullptr, nullptr, 0)
	    || cxcrt_launch(quick, nullptr, 4096) || cxcrt_launch(quick, nullptr, __SIZE_MAX__))
		return 1;
	const auto self = cxcrt_thread_id();
	for (unsigned pass = 0; pass < 4; ++pass)
	{
		constexpr unsigned count = 12;
		Result result[count]{};
		ready = go = 0;
		for (unsigned i = 0; i < count; ++i)
		{
			auto& r = result[i];
			r.data = 100 + pass * count + i;
			r.handle = cxcrt_launch(worker, &r, i % 2 ? 0 : 261957);
			if (!r.handle)
				return 2;
		}
		while (__atomic_load_n(&ready, __ATOMIC_ACQUIRE) != count)
			cxcrt_thread_yield();
		__atomic_store_n(&go, 1u, __ATOMIC_RELEASE);
		cxcrt_wake32(&go, true);
		for (unsigned i = 0; i < count; ++i)
		{
			auto& r = result[i];
			if (!cxcrt_join(r.handle) || !r.id || self == r.id)
				return 3;
			if (!r.passed || r.order != 231 || token != 42)
				return 4;
			for (unsigned j = 0; j < i; ++j)
				if (r.id == result[j].id)
					return 5;
		}
	}
	unsigned fast = 0;
	for (unsigned i = 0; i < 50; ++i)
		if (!cxcrt_join(cxcrt_launch(quick, &fast, 0)))
			return 6;
	return fast != 50 || once != 1;
}
