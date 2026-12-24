// SPDX-License-Identifier: Apache-2.0
#include "include/cx/random_c.hpp"

namespace
{
// A 31-bit linear congruential generator for ordinary compatibility use only.
// Atomic updates make each rand/srand operation race-free and linearizable.
unsigned int state = 1;
constexpr unsigned int state_mask = 0x7fffffffu;
}

extern "C" int rand(void)
{
	unsigned int observed = __atomic_load_n(&state, __ATOMIC_RELAXED);
	for (;;)
	{
		const unsigned int next = (1103515245u * observed + 12345u) & state_mask;
		if (__atomic_compare_exchange_n(&state, &observed, next, true,
		                                __ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return static_cast<int>(next);
	}
}

extern "C" void srand(unsigned int seed)
{
	__atomic_store_n(&state, seed & state_mask, __ATOMIC_RELAXED);
}
