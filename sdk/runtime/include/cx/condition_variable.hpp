// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/condition_variable.hpp requires --runtime=freestanding"
#endif

#include <chrono>
#include <type_traits>
#include "condition_state.hpp"
#include "mutex.hpp"

namespace std
{
enum class cv_status { no_timeout, timeout };
}

namespace cx::detail
{
// Round the complete duration up to a nanosecond. Compare before scaling
// so a large integral count or period cannot wrap into an early timeout.
template<class Rep, class Period>
constexpr ticks deadline(ticks start, const std::chrono::duration<Rep, Period>& duration)
{
	const auto count = duration.count();
	if (!(count > 0) || start >= max_time)
		return start;
	const auto available = max_time - start;
	if constexpr (std::is_integral_v<Rep>)
	{
		constexpr __uint128_t scale = __uint128_t(Period::num) * 1000000000;
		constexpr __uint128_t divisor = Period::den;
		if (__uint128_t(count) > __uint128_t(available) * divisor / scale)
			return max_time;
		const auto ns = (__uint128_t(count) * scale + divisor - 1) / divisor;
		return start + ticks(ns);
	}
	else
	{
		const auto ns = static_cast<long double>(count) * Period::num * 1000000000.L / Period::den;
		if (ns >= static_cast<long double>(available))
			return max_time;
		const ticks whole = ticks(ns);
		return start + whole + (whole == 0 || static_cast<long double>(whole) < ns);
	}
}

template<class Rep, class Period>
wait_timer timer_for(const std::chrono::duration<Rep, Period>& duration)
{
	return {timed_wait32, deadline(monotonic_ns(), duration)};
}

template<class Lock>
void sleep_on(wait_queue& queue, Lock& lock, const void* owner, wait_timer timer = {})
{
	wait_node node;
	if (!enqueue(queue, node, owner))
		std::terminate();
	lock.unlock();
	park(node, timer);
	lock.lock();
}

template<class Lock>
std::cv_status timed_sleep(wait_queue& queue, Lock& lock, const void* owner, wait_timer timer)
{
	sleep_on(queue, lock, owner, timer);
	return monotonic_ns() >= timer.end ? std::cv_status::timeout : std::cv_status::no_timeout;
}

template<class Lock, class Predicate>
bool wait_predicate(wait_queue& queue, Lock& lock, const void* owner, wait_timer timer, Predicate& pred)
{
	// Reuse the same deadline even when notifications arrive repeatedly.
	while (!pred())
		if (timed_sleep(queue, lock, owner, timer) == std::cv_status::timeout)
			return pred();
	return true;
}
}

namespace std
{
class condition_variable
{
	cx::detail::wait_queue queue_;

	static mutex* owner(unique_lock<mutex>& lock)
	{
		if (!lock.owns_lock())
			terminate();
		return lock.mutex();
	}

public:
	condition_variable() noexcept = default;
	condition_variable(const condition_variable&) = delete;
	condition_variable& operator=(const condition_variable&) = delete;
	void notify_one() noexcept { cx::detail::notify(queue_, false); }
	void notify_all() noexcept { cx::detail::notify(queue_, true); }

	void wait(unique_lock<mutex>& lock)
	{
		cx::detail::sleep_on(queue_, lock, owner(lock));
	}
	template<class Predicate>
	void wait(unique_lock<mutex>& lock, Predicate pred)
	{
		const auto* held = owner(lock);
		while (!pred())
			cx::detail::sleep_on(queue_, lock, held);
	}

	template<class Rep, class Period>
	cv_status wait_for(unique_lock<mutex>& lock, const chrono::duration<Rep, Period>& duration)
	{
		return cx::detail::timed_sleep(queue_, lock, owner(lock), cx::detail::timer_for(duration));
	}
	template<class Rep, class Period, class Predicate>
	bool wait_for(unique_lock<mutex>& lock, const chrono::duration<Rep, Period>& duration, Predicate pred)
	{
		return cx::detail::wait_predicate(queue_, lock, owner(lock), cx::detail::timer_for(duration), pred);
	}
};

class condition_variable_any
{
	cx::detail::wait_queue queue_;

public:
	condition_variable_any() = default;
	condition_variable_any(const condition_variable_any&) = delete;
	condition_variable_any& operator=(const condition_variable_any&) = delete;
	void notify_one() noexcept { cx::detail::notify(queue_, false); }
	void notify_all() noexcept { cx::detail::notify(queue_, true); }

	template<class Lock>
	void wait(Lock& lock)
	{
		cx::detail::sleep_on(queue_, lock, nullptr);
	}
	template<class Lock, class Predicate>
	void wait(Lock& lock, Predicate pred)
	{
		while (!pred())
			wait(lock);
	}

	template<class Lock, class Rep, class Period>
	cv_status wait_for(Lock& lock, const chrono::duration<Rep, Period>& duration)
	{
		return cx::detail::timed_sleep(queue_, lock, nullptr, cx::detail::timer_for(duration));
	}
	template<class Lock, class Rep, class Period, class Predicate>
	bool wait_for(Lock& lock, const chrono::duration<Rep, Period>& duration, Predicate pred)
	{
		return cx::detail::wait_predicate(queue_, lock, nullptr, cx::detail::timer_for(duration), pred);
	}
};

inline void notify_all_at_thread_exit(condition_variable& cv, unique_lock<mutex> lock)
{
	if (!lock.owns_lock())
		terminate();
	cxcabi_after_tls(+[](void* condition, void* held) noexcept {
		static_cast<mutex*>(held)->unlock();
		static_cast<condition_variable*>(condition)->notify_all();
	}, &cv, lock.release());
}
}
