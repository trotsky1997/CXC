// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/latch.hpp requires --runtime=freestanding"
#endif

#include <cstddef>
#include <exception>
#include "freestanding.hpp"

#ifndef __cpp_lib_latch
#define __cpp_lib_latch 201907L
#endif

namespace std
{
class latch
{
	// The counter itself is the OS wait address. No wait queue allocation or
	// waiter registration is needed because a latch never becomes closed again.
	unsigned remaining_;

public:
	static constexpr ptrdiff_t max() noexcept { return __INT_MAX__; }
	constexpr explicit latch(ptrdiff_t expected) : remaining_(static_cast<unsigned>(expected))
	{
		if (expected < 0 || expected > max())
			terminate();
	}
	latch(const latch&) = delete;
	latch& operator=(const latch&) = delete;

	void count_down(ptrdiff_t update = 1)
	{
		unsigned current = __atomic_load_n(&remaining_, __ATOMIC_RELAXED);
		for (;;)
		{
			if (update < 0 || update > static_cast<ptrdiff_t>(current))
				terminate();
			const auto next = current - static_cast<unsigned>(update);
			// Each arrival acquires previous arrivals and publishes their writes
			// along with its own. Only the transition to zero needs a wake.
			if (__atomic_compare_exchange_n(&remaining_, &current, next, false,
			                                __ATOMIC_ACQ_REL, __ATOMIC_RELAXED))
			{
				if (!next && current)
					cxcrt_wake32(&remaining_, true);
				return;
			}
		}
	}
	bool try_wait() const noexcept { return __atomic_load_n(&remaining_, __ATOMIC_ACQUIRE) == 0; }
	void wait() const
	{
		while (const auto current = __atomic_load_n(&remaining_, __ATOMIC_ACQUIRE))
			cxcrt_wait32(&remaining_, current);
	}
	void arrive_and_wait(ptrdiff_t update = 1)
	{
		count_down(update);
		wait();
	}
};
}
