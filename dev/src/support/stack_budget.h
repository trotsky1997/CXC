#pragma once

// A recursion budget measured in stack bytes: half the stack limit (the
// rest is left for callers and the runtime), at most 256 MiB, 4 MiB when
// the limit is unknown. Recursive phases record their base address and
// reject input nested beyond the budget instead of overflowing the stack.

#include "support/stack_distance.h"

#if !defined(__wasi__) && !defined(_WIN32)
#if __STDC_HOSTED__
#include <sys/resource.h>
#elif defined(__linux__) && defined(__x86_64__)
#include <cx/native_platform_linux.hpp>
#else
#error "Native stack-limit query is selected only for Linux x64"
#endif
#endif

// One actual byte-budget rule, shared by hosted and Native queries.
// Unknown is explicitly the existing 4 MiB fallback, never guessed
// kernel success. A known zero remains zero; infinity/cap are bounded.
inline constexpr std::uintptr_t stack_budget_from_soft_limit(unsigned long long bytes,bool known) noexcept
{
	const std::uintptr_t kFallback = 4u << 20;
	const std::uintptr_t kCap = 256u << 20;
	if(!known)return kFallback;
	if(bytes==static_cast<unsigned long long>(-1)||bytes/2>kCap)return kCap;
	return static_cast<std::uintptr_t>(bytes/2);
}

inline std::uintptr_t stack_budget_bytes()
{
#if defined(_WIN32)
	// The PE driver reserves a 16 MiB stack at link time.
	return 8u << 20;
#elif defined(__wasi__)
	// The experimental WASI build reserves an 8 MiB linear-memory stack.
	// Engine call-stack limits are qualified separately by the runner.
	return 4u << 20;
#else
#if __STDC_HOSTED__
	struct rlimit limit;
	if(getrlimit(RLIMIT_STACK,&limit)!=0)return stack_budget_from_soft_limit(0,false);
	const auto soft=limit.rlim_cur==RLIM_INFINITY?static_cast<unsigned long long>(-1):
		static_cast<unsigned long long>(limit.rlim_cur);
	return stack_budget_from_soft_limit(soft,true);
#else
	unsigned long long soft=0;
	const bool known=cx::native::read_stack_soft_limit(soft)==0;
	return stack_budget_from_soft_limit(soft,known);
#endif
#endif
}

