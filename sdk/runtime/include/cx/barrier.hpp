// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/barrier.hpp requires --runtime=freestanding"
#endif

#include <atomic>
#include <cstddef>
#include <type_traits>
#include <utility>
#include "condition_variable.hpp"

#ifndef __cpp_lib_barrier
#define __cpp_lib_barrier 202302L
#endif

namespace cx::detail
{
struct empty_completion
{
	constexpr void operator()() const noexcept {}
};
}

namespace std
{
template<class CompletionFunction = cx::detail::empty_completion>
class barrier
{
	static_assert(is_nothrow_invocable_v<CompletionFunction&>,
	              "a barrier completion must be callable without throwing");
	using generation = unsigned long long;
	[[no_unique_address]] CompletionFunction completion_;
	ptrdiff_t expected_, remaining_;
	mutable mutex gate_;
	mutable condition_variable changed_;
	atomic<generation> phase_{0};

	// The last arrival runs the completion even if no caller waits. Serialize
	// arrival and drop together so a drop affects both counts in the same phase.
	generation advance(ptrdiff_t update, bool drop)
	{
		lock_guard lock(gate_);
		if (update <= 0 || update > remaining_)
			terminate();
		const auto current = phase_.load(memory_order_relaxed);
		if (drop)
			--expected_;
		remaining_ -= update;
		if (!remaining_)
		{
			completion_();
			remaining_ = expected_;
			phase_.store(current + 1, memory_order_release);
			changed_.notify_all();
		}
		return current;
	}

public:
	class arrival_token
	{
		friend class barrier;
		const barrier* owner_;
		generation phase_;
		arrival_token(const barrier* owner, generation phase) noexcept : owner_(owner), phase_(phase) {}

	public:
		arrival_token(arrival_token&& other) noexcept
		    : owner_(std::exchange(other.owner_, nullptr)), phase_(other.phase_) {}
		arrival_token& operator=(arrival_token&& other) noexcept
		{
			owner_ = std::exchange(other.owner_, nullptr);
			phase_ = other.phase_;
			return *this;
		}
	};

	static constexpr ptrdiff_t max() noexcept { return __PTRDIFF_MAX__; }
	constexpr explicit barrier(ptrdiff_t expected, CompletionFunction f = CompletionFunction())
	    : completion_(std::move(f)), expected_(expected), remaining_(expected)
	{
		if (expected < 0)
			terminate();
	}
	barrier(const barrier&) = delete;
	barrier& operator=(const barrier&) = delete;

	arrival_token arrive(ptrdiff_t update = 1)
	{
		return arrival_token(this, advance(update, false));
	}
	void wait(arrival_token&& arrival) const
	{
		if (std::exchange(arrival.owner_, nullptr) != this)
			terminate();
		const auto target = arrival.phase_;
		// A token from the preceding phase needs no lock. This also permits
		// using it during the next phase's completion. A waiter already
		// blocked may fall several phases behind when others keep arriving.
		auto finished = [&] { return phase_.load(memory_order_acquire) != target; };
		if (!finished())
		{
			unique_lock lock(gate_);
			changed_.wait(lock, finished);
		}
	}
	void arrive_and_wait() { wait(arrive()); }
	void arrive_and_drop() { advance(1, true); }
};
}
