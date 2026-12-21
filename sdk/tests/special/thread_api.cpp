// SPDX-License-Identifier: Apache-2.0
#ifdef AS_MODULE
import std;
#else
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#endif

namespace
{
std::once_flag init;
std::mutex guard;
unsigned setup, total;
std::atomic<unsigned> finished{}, proceed{};
struct Counter
{
	void add(unsigned increment, std::thread::id& id, std::unique_ptr<int> box)
	{
		id = std::this_thread::get_id();
		std::call_once(init, [] { ++setup; });
		for (int i = 0; i != *box; ++i)
		{
			std::lock_guard lock(guard);
			total += increment;
		}
	}
};

struct Finisher
{
	~Finisher() { finished.fetch_add(1, std::memory_order_release); }
};
}

int main()
{
	Counter counter;
	std::thread pool[8];
	std::thread::id observed[8], expected[8];
	for (unsigned i = 0; i < 8; ++i)
	{
		std::thread t(&Counter::add, &counter, i + 1, std::ref(observed[i]), std::make_unique<int>(2000));
		expected[i] = t.get_id();
		if (expected[i] == std::this_thread::get_id() || expected[i] == std::thread::id())
			return 1;
		pool[i] = std::move(t);
		if (t.joinable() || !pool[i].joinable())
			return 2;
	}
	for (unsigned i = 0; i < 8; ++i)
	{
		pool[i].join();
		if (expected[i] != observed[i] || pool[i].joinable())
			return 3;
	}
	if (setup != 1 || total != 36 * 2000)
		return 4;
	{
		std::unique_lock l(guard, std::defer_lock);
		if (!l.try_lock() || !l.owns_lock())
			return 5;
		auto b = std::move(l);
		if (l || b.mutex() != &guard)
			return 6;
	}
	for (unsigned i = 0; i < 80; ++i)
	{
		std::thread t([i] {
			thread_local Finisher cleanup;
			(void)&cleanup;
			while (i % 2 && proceed.load(std::memory_order_acquire) <= i)
				std::this_thread::yield();
		});
		if (!(i % 2))
			while (finished.load(std::memory_order_acquire) <= i)
				std::this_thread::yield();
		t.detach();
		if (t.joinable())
			return 7;
		proceed.store(i + 1, std::memory_order_release);
		while (finished.load(std::memory_order_acquire) <= i)
			std::this_thread::yield();
	}
	return finished != 80;
}
