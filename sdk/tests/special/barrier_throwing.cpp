// SPDX-License-Identifier: Apache-2.0
#include <barrier>

struct MayThrow
{
	void operator()() {}
};

std::barrier<MayThrow> invalid(1);
