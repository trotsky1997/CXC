#pragma once

#include "native/select/function_selector.h"

namespace native {

// Visits the instructions of reachable blocks in layout order.
template<typename F>
void FunctionSelector::for_each_inst(F f)
{
	const uint32_t* order = block_insts_.data();
	const uint32_t n = static_cast<uint32_t>(blocks_.size());
	for (uint32_t b = 0; b < n; ++b)
	{
		const BlockInfo& block = blocks_[b];
		if (!block.reachable)
			continue;
		const uint32_t end = block.first + block.count;
		for (uint32_t k = block.first; k < end; ++k)
			f(order[k], b);
	}
}

} // namespace native
