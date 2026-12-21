// SPDX-License-Identifier: Apache-2.0
#ifdef AS_MODULE
import std;
#else
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <limits>
#include <mutex>
#include <ratio>
#include <thread>
#endif

namespace
{
using namespace std::chrono_literals;
using std::cv_status;
static_assert(std::chrono::duration_cast<std::chrono::microseconds>(2ms).count() == 2000);
static_assert(1h == 60min && 1min == 60s && 1us == 1000ns);
static_assert(1s + 2ms > 1001ms && 5ms / 2 == 2ms);
static_assert(std::chrono::ceil<std::chrono::microseconds>(1001ns) == 2us);

#ifndef AS_MODULE
using namespace cx::detail;
using Fine = std::chrono::duration<unsigned long long, std::pico>;
using Real = std::chrono::duration<double, std::nano>;
using Wide = std::chrono::duration<unsigned long long, std::ratio<9223372036854775807LL>>;
static_assert(deadline(9, 0ms) == 9 && deadline(9, -1s) == 9);
static_assert(deadline(9, Fine(1)) == 10 && deadline(9, Fine(1001)) == 11);
static_assert(deadline(9, Real(1.25)) == 11 && deadline(9, Real(2)) == 11);
static_assert(deadline(9, Real(std::numeric_limits<double>::infinity())) == max_time);
static_assert(deadline(9, Real(std::numeric_limits<double>::quiet_NaN())) == 9);
static_assert(deadline(max_time - 2, 3ns) == max_time);
static_assert(deadline(7, Wide::max()) == max_time);
static_assert(deadline(7, std::chrono::hours::max()) == max_time);
static_assert(deadline(7, Fine::max()) == 18446744073709559ULL);

// Drive an early OS return, a timeout in the middle of the queue and a
// timeout losing to a notification after the queue itself is destroyed.
unsigned returns = 0;
bool early(const unsigned*, unsigned, ticks) noexcept { return ++returns < 4; }

wait_queue* live;
bool late(const unsigned*, unsigned, ticks) noexcept
{
	notify(*live, true);
	delete live;
	live = nullptr;
	return false;
}

bool race_cases()
{
	wait_node first, middle, last;
	wait_queue queue;
	if (!enqueue(queue, first, nullptr) || !enqueue(queue, middle, nullptr) ||
	    !enqueue(queue, last, nullptr))
		return false;
	park(middle, {early, 123});
	if (returns != 4 || middle.owner || first.next != &last || last.previous != &first)
		return false;
	notify(queue, false);
	park(first, {});
	if (queue.first != &last || queue.last != &last || last.previous)
		return false;
	notify(queue, false);
	park(last, {});
	wait_node closing;
	live = new wait_queue;
	if (!enqueue(*live, closing, nullptr))
		return false;
	park(closing, {late, 123});
	return !live && !closing.owner;
}
#endif

template<class Condition>
bool timing()
{
	Condition cv;
	std::mutex guard;
	std::unique_lock lock(guard);
	if (cv.wait_for(lock, 0ms) != cv_status::timeout || !lock.owns_lock())
		return false;
	if (cv.wait_for(lock, -1s) != cv_status::timeout || !lock.owns_lock())
		return false;
#ifndef AS_MODULE
	const auto before = monotonic_ns();
#endif
	if (cv.wait_for(lock, 2ms) != cv_status::timeout || !lock.owns_lock())
		return false;
#ifndef AS_MODULE
	if (monotonic_ns() - before < 2000000)
		return false;
#endif
	// The notifier cannot acquire the guard until the waiter is enrolled.
	// A stale timed-out waiter would consume the only notification.
	bool sent = false;
	std::thread worker([&] {
		std::lock_guard held(guard);
		sent = true;
		cv.notify_one();
	});
	const auto result = cv.wait_for(lock, std::chrono::hours::max());
	const bool ok = result == cv_status::no_timeout && sent && lock.owns_lock() && lock.mutex() == &guard;
	lock.unlock();
	worker.join();
	return ok;
}

// A BasicLockable with a deterministic notification in unlock(). This
// also checks the final predicate after a timeout and after relocking.
struct Controlled
{
	std::condition_variable_any& cv;
	unsigned count = 0;
	bool held = true;
	void lock() { held = true; }
	void unlock()
	{
		held = false;
		++count;
		cv.notify_one();
	}
};

bool predicates()
{
	std::condition_variable_any cv;
	Controlled lock{cv};
	if (!cv.wait_for(lock, -1s, [] { return true; }) || lock.count)
		return false;
	if (!cv.wait_for(lock, 0ms, [&] { return lock.held && lock.count == 1; }))
		return false;
	// Recomputing the deadline after every wake would never finish here.
	bool locked = true;
	bool result = cv.wait_for(lock, 1ms, [&] {
		locked = locked && lock.held;
		return false;
	});
	return !result && locked && lock.held && lock.count > 1;
}

template<class Condition>
bool contention()
{
	Condition cv;
	std::mutex guard;
	std::atomic<bool> done = false;
	std::thread notifier([&] {
		while (!done.load())
		{
			cv.notify_all();
			std::this_thread::yield();
		}
	});
	bool ok = true;
	for (int i = 0; i < 200; ++i)
	{
		std::unique_lock held(guard);
		cv.wait_for(held, 50us);
		if (!held.owns_lock() || held.mutex() != &guard)
			ok = false;
	}
	done.store(true);
	notifier.join();
	return ok;
}
}

int main()
{
#ifndef AS_MODULE
	if (!race_cases())
		return 1;
#endif
	if (!timing<std::condition_variable>() || !timing<std::condition_variable_any>())
		return 2;
	if (!predicates())
		return 3;
	if (!contention<std::condition_variable>() || !contention<std::condition_variable_any>())
		return 4;
	return 0;
}
