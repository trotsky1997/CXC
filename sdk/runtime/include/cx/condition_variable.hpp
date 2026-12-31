// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/condition_variable.hpp requires --runtime=freestanding"
#endif

#include <chrono>
#include <type_traits>
#include "condition_state.hpp"
#ifdef CX_NATIVE_SELECTED_CONDITION
#include <mutex>
#include <stop_token>
#else
#include "mutex.hpp"
#include "stop_token.hpp"
#endif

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

template<class Left, class Right>
constexpr bool same_integral_period = std::is_integral_v<typename Left::rep> &&
    std::is_integral_v<typename Right::rep> && sizeof(typename Left::rep) <= 8 &&
    sizeof(typename Right::rep) <= 8 &&
    std::ratio_equal_v<typename Left::period, typename Right::period>;

template<class Clock, class Duration>
bool deadline_reached(const std::chrono::time_point<Clock, Duration>& end,
                      const typename Clock::time_point& now)
{
	using Current = typename Clock::duration;
	if constexpr (same_integral_period<Duration, Current>)
		return __int128(end.time_since_epoch().count()) <= __int128(now.time_since_epoch().count());
	else
	{
		using Wide = std::chrono::duration<long double, std::nano>;
		return !(Wide(end.time_since_epoch()).count() > Wide(now.time_since_epoch()).count());
	}
}

template<class Clock, class Duration>
wait_timer timer_until(const std::chrono::time_point<Clock, Duration>& end,
                       const typename Clock::time_point& now)
{
	const auto start = monotonic_ns();
	using Current = typename Clock::duration;
	if constexpr (same_integral_period<Duration, Current>)
	{
		// Keep the positive difference wide until after scaling: the end and
		// the clock may use different signedness even with the same period.
		const auto difference = __int128(end.time_since_epoch().count()) -
		                        __int128(now.time_since_epoch().count());
		if (difference <= 0) return {timed_wait32, start};
		if (start >= max_time) return {timed_wait32, start};
		using Period = typename Duration::period;
		constexpr __uint128_t scale = __uint128_t(Period::num) * 1000000000;
		constexpr __uint128_t divisor = Period::den;
		const __uint128_t count = difference;
		if (count > __uint128_t(max_time - start) * divisor / scale)
			return {timed_wait32, max_time};
		const auto ns = (count * scale + divisor - 1) / divisor;
		return {timed_wait32, start + ticks(ns)};
	}
	else
	{
		using Wide = std::chrono::duration<long double, std::nano>;
		const auto difference = Wide(end.time_since_epoch()).count() - Wide(now.time_since_epoch()).count();
		return {timed_wait32, deadline(start, Wide(difference))};
	}
}

template<class Lock>
void sleep_on(wait_queue& queue, Lock& lock, const void* owner, wait_timer timer = {})
{
	wait_node node;
	if (!enqueue(queue, node, owner))
		::cx::detail::stop::fail_stop();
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

template<class Lock, class Clock, class Duration>
std::cv_status sleep_until(wait_queue& queue, Lock& lock, const void* owner,
                           const std::chrono::time_point<Clock, Duration>& end)
{
	const auto timer = timer_until(end, Clock::now());
	// Even an already expired wait releases and reacquires the caller's lock.
	sleep_on(queue, lock, owner, timer);
	return deadline_reached(end, Clock::now()) ? std::cv_status::timeout : std::cv_status::no_timeout;
}

template<class Lock, class Clock, class Duration, class Predicate>
bool wait_until_predicate(wait_queue& queue, Lock& lock, const void* owner,
                           const std::chrono::time_point<Clock, Duration>& end, Predicate& pred)
{
	while (!pred())
		if (sleep_until(queue, lock, owner, end) == std::cv_status::timeout)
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
			::cx::detail::stop::fail_stop();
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
	template<class Clock, class Duration>
	cv_status wait_until(unique_lock<mutex>& lock, const chrono::time_point<Clock, Duration>& end)
	{
		return cx::detail::sleep_until(queue_, lock, owner(lock), end);
	}
	template<class Clock, class Duration, class Predicate>
	bool wait_until(unique_lock<mutex>& lock, const chrono::time_point<Clock, Duration>& end, Predicate pred)
	{
		return cx::detail::wait_until_predicate(queue_, lock, owner(lock), end, pred);
	}
};

class condition_variable_any
{
    cx::detail::wait_queue queue_;
    template<class Lock>
    void stop_sleep(Lock& lock,const stop_token& token,cx::detail::wait_timer timer={}){
        cx::detail::wait_node pending;
        if(!cx::detail::enqueue(queue_,pending,&queue_))::cx::detail::stop::fail_stop();
        // Cover a stop request whose callback ran before this node was queued.
        if(token.stop_requested())notify_all();
        lock.unlock();cx::detail::park(pending,timer);
#if defined(__cpp_exceptions)
        try{lock.lock();}catch(...){::cx::detail::stop::fail_stop();}
#else
        lock.lock();
#endif
    }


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
	template<class Lock, class Clock, class Duration>
	cv_status wait_until(Lock& lock, const chrono::time_point<Clock, Duration>& end)
	{
		return cx::detail::sleep_until(queue_, lock, nullptr, end);
	}
	template<class Lock, class Clock, class Duration, class Predicate>
	bool wait_until(Lock& lock, const chrono::time_point<Clock, Duration>& end, Predicate pred)
	{
		return cx::detail::wait_until_predicate(queue_, lock, nullptr, end, pred);
	}
    template<class Lock,class Predicate>
    bool wait(Lock& lock,stop_token token,Predicate pred){
        stop_callback wake(token,[this]()noexcept{notify_all();});
        while(!token.stop_requested()){
            if(pred())return true;
            stop_sleep(lock,token);
        }
        return pred();
    }
    template<class Lock,class Rep,class Period,class Predicate>
    bool wait_for(Lock& lock,stop_token token,chrono::duration<Rep,Period> duration,Predicate pred){
        const auto timer=cx::detail::timer_for(duration);
        stop_callback wake(token,[this]()noexcept{notify_all();});
        while(!token.stop_requested()){
            if(pred())return true;
            if(cx::detail::monotonic_ns()>=timer.end)return pred();
            stop_sleep(lock,token,timer);
        }
        return pred();
    }
    template<class Lock,class Clock,class Duration,class Predicate>
    bool wait_until(Lock& lock,stop_token token,chrono::time_point<Clock,Duration> end,Predicate pred){
        stop_callback wake(token,[this]()noexcept{notify_all();});
        while(!token.stop_requested()){
            if(pred())return true;
            const auto now=Clock::now();
            if(cx::detail::deadline_reached(end,now))return pred();
            stop_sleep(lock,token,cx::detail::timer_until(end,now));
        }
        return pred();
    }
};

#ifndef CX_NATIVE_SELECTED_CONDITION
inline void notify_all_at_thread_exit(condition_variable& cv, unique_lock<mutex> lock)
{
	if (!lock.owns_lock())
		terminate();
	cxcabi_after_tls(+[](void* condition, void* held) noexcept {
		static_cast<mutex*>(held)->unlock();
		static_cast<condition_variable*>(condition)->notify_all();
	}, &cv, lock.release());
}
#endif
}
