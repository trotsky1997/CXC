// SPDX-License-Identifier: Apache-2.0
#ifdef CX_HOSTED_REFERENCE
#include <cstdio>
#endif
#ifdef AS_MODULE
import std;
#else
#include <condition_variable>
#include <atomic>
#include <memory>
#include <mutex>
#include <thread>
#include <type_traits>
#include <utility>
#endif

namespace
{
static_assert(!std::is_copy_constructible_v<std::condition_variable>);
static_assert(!std::is_move_constructible_v<std::condition_variable_any>);
static_assert(noexcept(std::declval<std::condition_variable&>().notify_all()));
static_assert(noexcept(std::declval<std::condition_variable_any&>().notify_one()));

// Both empty notifications precede the first wait. Each turn requires a
// fresh handoff and each predicate must run with the mutex held.
template<class Condition>
bool handoff()
{
	Condition turn;
	std::mutex guard;
	constexpr int rounds = 2000;
	int value = 0;
	bool ok = true;
	turn.notify_one();
	turn.notify_all();
	auto run = [&](int first) {
		for (int i = first; i < 2 * rounds; i += 2)
		{
			std::unique_lock lock(guard);
			turn.wait(lock, [&] {
				if (!lock.owns_lock())
					ok = false;
				return value == i;
			});
			if (lock.mutex() != &guard || !lock.owns_lock())
				ok = false;
			++value;
			lock.unlock();
			turn.notify_one();
		}
	};
	std::thread worker(run, 1);
	run(0);
	worker.join();
	return ok && value == 2 * rounds;
}

// With the mutex held by the controller, both consumers are enrolled
// before the first item appears. A predicate protects against empty wakes.
bool broadcast()
{
	std::condition_variable work, changed;
	std::mutex guard;
	int ready = 0, done = 0, items = 0;
	auto consumer = [&] {
		std::unique_lock lock(guard);
		++ready;
		changed.notify_one();
		work.wait(lock, [&] { return items != 0; });
		--items;
		++done;
		changed.notify_one();
	};
	std::thread a(consumer), b(consumer), c(consumer);
	{
		std::unique_lock lock(guard);
		changed.wait(lock, [&] { return ready == 3; });
		work.notify_all();
		items = 1;
		work.notify_one();
		changed.wait(lock, [&] { return done == 1; });
		items = 2;
		work.notify_all();
	}
	a.join();
	b.join();
	c.join();
	return items == 0 && done == 3;
}

#ifndef CX_HOSTED_REFERENCE
// Deterministic notify in the gap between unlocking and parking. Only the
// standalone implementation promises to run user code outside its queue lock.
struct Early
{
	std::condition_variable_any& cv;
	bool held = true;
	int count = 0;
	void unlock()
	{
		held = false;
		++count;
		cv.notify_one();
	}
	void lock() { held = true; }
};

bool unlock_notification()
{
	std::condition_variable_any cv;
	Early lock{cv};
	cv.wait(lock, [] { return true; });
	if (!lock.held || lock.count)
		return false;
	for (int i = 0; i < 200; ++i)
		cv.wait(lock);
	return lock.held && lock.count == 200;
}
#endif

// Once notified, the waiting thread only needs its original external
// mutex. Destroying the condition variable must not free a live wait node.
template<class Condition>
bool lifetime()
{
	std::mutex guard;
	std::condition_variable enrolled;
	auto cv = std::make_unique<Condition>();
	bool ready = false, resumed = false;
	std::thread worker([&] {
		std::unique_lock lock(guard);
		ready = true;
		enrolled.notify_one();
		cv->wait(lock);
		resumed = lock.owns_lock();
	});
	{
		std::unique_lock lock(guard);
		enrolled.wait(lock, [&] { return ready; });
		cv->notify_all();
		cv.reset();
	}
	worker.join();
	return resumed;
}

struct ExitStep
{
	std::atomic<int>& order;
	int digit;
	~ExitStep()
	{
		order = 10 * order + digit;
		if (digit == 2)
		{
			thread_local ExitStep nested{order, 3};
			(void)&nested;
		}
	}
};

bool after_tls()
{
	std::mutex first, second;
	std::condition_variable changed, extra;
	std::atomic<int> order{0};
	std::atomic<bool> transferred{false};
	std::unique_lock main_lock(first);
	std::thread worker([&] {
		std::unique_lock a(first), b(second);
		thread_local ExitStep early{order, 1};
		(void)&early;
		std::notify_all_at_thread_exit(changed, std::move(a));
		std::notify_all_at_thread_exit(extra, std::move(b));
		transferred = !a.owns_lock() && !b.owns_lock();
		thread_local ExitStep late{order, 2};
		(void)&late;
	});
	// Record both moments. Some hosted targets process thread callbacks
	// in a different order. Never wait for an assumed number of callbacks.
	changed.wait(main_lock, [&] { return transferred.load(); });
	const int resumed = order.load();
	bool ok = main_lock.owns_lock();
	main_lock.unlock();
	worker.join();
	std::unique_lock released(second, std::try_to_lock);
	if (!ok || !released.owns_lock())
		return false;
#ifdef CX_HOSTED_REFERENCE
	std::printf("%d %d\n", resumed, order.load());
	return true;
#else
	return resumed == 231 && order.load() == 231;
#endif
}
}

int main()
{
	if (!handoff<std::condition_variable>() || !handoff<std::condition_variable_any>())
		return 1;
	if (!broadcast() || !lifetime<std::condition_variable>() || !lifetime<std::condition_variable_any>())
		return 2;
#ifndef CX_HOSTED_REFERENCE
	if (!unlock_notification())
		return 3;
#endif
	if (!after_tls())
		return 4;
	return 0;
}
