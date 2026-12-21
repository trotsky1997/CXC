// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/condition_variable.hpp requires --runtime=freestanding"
#endif

#include "condition_state.hpp"
#include "mutex.hpp"

namespace cx::detail
{
template<class Lock>
void sleep_on(wait_queue& queue, Lock& lock, const void* owner)
{
	wait_node node;
	if (!enqueue(queue, node, owner))
		std::terminate();
	lock.unlock();
	park(node);
	lock.lock();
}
}

namespace std
{
class condition_variable
{
	cx::detail::wait_queue queue_;

public:
	condition_variable() noexcept = default;
	condition_variable(const condition_variable&) = delete;
	condition_variable& operator=(const condition_variable&) = delete;
	void notify_one() noexcept { cx::detail::notify(queue_, false); }
	void notify_all() noexcept { cx::detail::notify(queue_, true); }

	void wait(unique_lock<mutex>& lock)
	{
		if (!lock.owns_lock())
			terminate();
		cx::detail::sleep_on(queue_, lock, lock.mutex());
	}
	template<class Predicate>
	void wait(unique_lock<mutex>& lock, Predicate pred)
	{
		while (!pred())
			wait(lock);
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
