// SPDX-License-Identifier: Apache-2.0
#include <cstring>

// All ranges belong to local arrays. Return the failing source line.
#define CX_CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)

int main()
{
	{
		const unsigned char src[] = {0x11, 0xff, 0x22, 0xff};
		unsigned char dst[] = {0xa5, 0xa5, 0xa5, 0xa5, 0xa5, 0xa5};
		void* result = ::memccpy(dst + 1, src, -1, sizeof(src));
		CX_CHECK(result == dst + 3);
		CX_CHECK(dst[0] == 0xa5 && dst[1] == 0x11 && dst[2] == 0xff);
		CX_CHECK(dst[3] == 0xa5 && dst[4] == 0xa5 && dst[5] == 0xa5);
	}
	{
		const unsigned char src[] = {0x10, 0x20, 0x30};
		unsigned char dst[] = {0xa5, 0xa5, 0xa5, 0xa5, 0xa5};
		CX_CHECK(::memccpy(dst + 1, src, 0x30, 2) == nullptr);
		CX_CHECK(dst[0] == 0xa5 && dst[1] == 0x10 && dst[2] == 0x20);
		CX_CHECK(dst[3] == 0xa5 && dst[4] == 0xa5);
		CX_CHECK(::memccpy(dst + 1, src, 0x130, 3) == dst + 4);
		CX_CHECK(dst[0] == 0xa5 && dst[3] == 0x30 && dst[4] == 0xa5);
	}
	{
		const unsigned char src[] = {0, 7};
		unsigned char dst[] = {0xa5, 0xa5};
		CX_CHECK(::memccpy(dst, src, 0, 2) == dst + 1);
		CX_CHECK(dst[0] == 0 && dst[1] == 0xa5);
		CX_CHECK(::memccpy(dst, src, 0, 0) == nullptr);
		CX_CHECK(dst[0] == 0 && dst[1] == 0xa5);
	}
	{
		unsigned char dst[] = {0xa5, 1, 2, 3, 0xa5};
		CX_CHECK(::memset_explicit(dst + 1, 0x1ff, 3) == dst + 1);
		CX_CHECK(dst[0] == 0xa5 && dst[1] == 0xff && dst[2] == 0xff);
		CX_CHECK(dst[3] == 0xff && dst[4] == 0xa5);
		CX_CHECK(::memset_explicit(dst + 2, 0, 0) == dst + 2);
		CX_CHECK(dst[1] == 0xff && dst[2] == 0xff && dst[3] == 0xff);
		CX_CHECK(::memset_explicit(dst + 2, 0, 1) == dst + 2);
		CX_CHECK(dst[1] == 0xff && dst[2] == 0 && dst[3] == 0xff);
	}
	return 0;
}

#undef CX_CHECK
