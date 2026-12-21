// SPDX-License-Identifier: Apache-2.0
#include <cx/freestanding.hpp>

namespace
{
[[gnu::noipa]] int leaf(void* from_parent, void* from_root)
{
	void* frames[13]{};
	auto count = cxcunwind_capture(frames, 12, 0);
	if (count < 4 || count > 12 || frames[12] || !frames[0])
		return 1;
	if (frames[1] != __builtin_return_address(0) || frames[2] != from_parent || frames[3] != from_root)
		return 2;
	void* skip[4]{};
	if (cxcunwind_capture(skip, 2, 1) != 2 || skip[0] != frames[1] || skip[1] != frames[2] || skip[2])
		return 3;
	if (cxcunwind_capture(frames, 0, 0) || cxcunwind_capture(nullptr, 12, 0) ||
	    cxcunwind_capture(frames, 1, __SIZE_MAX__))
		return 4;
	return 0;
}

[[gnu::noipa]] int inner(void* from_root)
{
	volatile int preserve[64]{};
	auto rc = leaf(__builtin_return_address(0), from_root);
	return rc + preserve[0];
}
[[gnu::noipa]] int outer()
{
	volatile int preserve = 1;
	return inner(__builtin_return_address(0)) * preserve;
}
[[gnu::noipa]] void entry(void* arg)
{
	*static_cast<int*>(arg) = outer();
}
}

int main()
{
	int a = -1, b = -1;
	entry(&a);
	if (a)
		return a;
	void* thread = cxcrt_launch(entry, &b, 0);
	if (!thread || !cxcrt_join(thread))
		return 5;
	return b ? b + 10 : 0;
}
