// SPDX-License-Identifier: Apache-2.0
#include <cx/alloc_array.hpp>
#include <cx/errno.hpp>

using usize = __SIZE_TYPE__;

extern "C" void free(void* ptr) noexcept;
extern "C" void* realloc(void* ptr, usize size) noexcept;
extern "C" usize cxcrt_allocation_size(const void* ptr) noexcept;

namespace
{

int test_checked_array_bytes() noexcept
{
	usize total = 0;
	if (!cx::checked_array_bytes(16, sizeof(int), total) || total != 16 * sizeof(int))
		return 1;

	total = 123;
	if (!cx::checked_array_bytes(0, ~usize(0), total) || total != 0)
		return 2;

	total = 123;
	if (!cx::checked_array_bytes(~usize(0), 0, total) || total != 0)
		return 3;

	if (cx::checked_array_bytes((~usize(0) / sizeof(int)) + 1, sizeof(int), total))
		return 4;

	if (cx::checked_array_bytes(~usize(0), 2, total))
		return 5;

	const usize half_bits = sizeof(usize) * 4;
	const usize half_scale = usize(1) << half_bits;
	if (cx::checked_array_bytes(half_scale, half_scale, total))
		return 6;

	if (cx::checked_array_bytes(half_scale + 1, half_scale, total))
		return 7;

	return 0;
}

int test_normal_growth_and_shrink() noexcept
{
	int* err = cx_errno_location();
	if (!err)
		return 10;

	*err = 0;
	int* arr = cx::alloc_array<int>(4);
	if (!arr)
		return 11;
	if (*err != 0 || cxcrt_allocation_size(arr) != 4 * sizeof(int))
	{
		free(arr);
		return 12;
	}

	arr[0] = 10;
	arr[1] = 20;
	arr[2] = 30;
	arr[3] = 40;

	int* grown = static_cast<int*>(reallocarray(arr, 8, sizeof(int)));
	if (!grown)
	{
		free(arr);
		return 13;
	}
	if (*err != 0 || cxcrt_allocation_size(grown) != 8 * sizeof(int))
	{
		free(grown);
		return 14;
	}
	if (grown[0] != 10 || grown[1] != 20 || grown[2] != 30 || grown[3] != 40)
	{
		free(grown);
		return 15;
	}

	grown[4] = 50;
	grown[5] = 60;
	grown[6] = 70;
	grown[7] = 80;

	int* same = cx::realloc_array<int>(grown, 8);
	if (same != grown || *err != 0)
	{
		free(same ? same : grown);
		return 16;
	}
	if (same[0] != 10 || same[7] != 80)
	{
		free(same);
		return 17;
	}

	int* shrunk = cx::realloc_array<int>(same, 3);
	if (!shrunk)
	{
		free(same);
		return 18;
	}
	if (*err != 0 || cxcrt_allocation_size(shrunk) != 3 * sizeof(int))
	{
		free(shrunk);
		return 19;
	}
	if (shrunk[0] != 10 || shrunk[1] != 20 || shrunk[2] != 30)
	{
		free(shrunk);
		return 20;
	}
	free(shrunk);

	*err = 0;
	int* zeroed = cx::calloc_array<int>(5);
	if (!zeroed)
		return 21;
	if (*err != 0 || cxcrt_allocation_size(zeroed) != 5 * sizeof(int))
	{
		cx::free_array(zeroed);
		return 22;
	}
	for (usize i = 0; i < 5; ++i)
	{
		if (zeroed[i] != 0)
		{
			cx::free_array(zeroed);
			return 23;
		}
	}
	cx::free_array(zeroed);

	return 0;
}

int test_overflow_and_failure_preserve_pointer() noexcept
{
	int* err = cx_errno_location();
	if (!err)
		return 30;

	const usize overflow_count = (~usize(0) / sizeof(int)) + 1;

	*err = 0;
	if (reallocarray(nullptr, overflow_count, sizeof(int)) != nullptr || *err != CX_ENOMEM)
		return 31;

	*err = 0;
	if (cx::alloc_array<int>(overflow_count) != nullptr || *err != CX_ENOMEM)
		return 32;

	*err = 0;
	if (cx::calloc_array<int>(overflow_count) != nullptr || *err != CX_ENOMEM)
		return 33;

	int* p = cx::alloc_array<int>(3);
	if (!p)
		return 34;
	p[0] = 11;
	p[1] = 22;
	p[2] = 33;

	*err = 0;
	if (reallocarray(p, overflow_count, sizeof(int)) != nullptr || *err != CX_ENOMEM)
	{
		free(p);
		return 35;
	}
	if (cxcrt_allocation_size(p) != 3 * sizeof(int) || p[0] != 11 || p[1] != 22 || p[2] != 33)
	{
		free(p);
		return 36;
	}

	const usize half_bits = sizeof(usize) * 4;
	const usize half_scale = usize(1) << half_bits;
	*err = 0;
	if (reallocarray(p, half_scale + 1, half_scale) != nullptr || *err != CX_ENOMEM)
	{
		free(p);
		return 37;
	}
	if (cxcrt_allocation_size(p) != 3 * sizeof(int) || p[0] != 11 || p[1] != 22 || p[2] != 33)
	{
		free(p);
		return 38;
	}

	*err = 0;
	if (cx::realloc_array<int>(p, overflow_count) != nullptr || *err != CX_ENOMEM)
	{
		free(p);
		return 39;
	}
	if (cxcrt_allocation_size(p) != 3 * sizeof(int) || p[0] != 11 || p[1] != 22 || p[2] != 33)
	{
		free(p);
		return 40;
	}

	// Non-overflow allocation size exceeding allocatable memory must fail cleanly and preserve p.
	const usize huge_count = ((~usize(0)) - (sizeof(int) - 1)) / sizeof(int);
	*err = 0;
	if (cx::realloc_array<int>(p, huge_count) != nullptr || *err != CX_ENOMEM)
	{
		free(p);
		return 41;
	}
	if (cxcrt_allocation_size(p) != 3 * sizeof(int) || p[0] != 11 || p[1] != 22 || p[2] != 33)
	{
		free(p);
		return 42;
	}

	free(p);
	return 0;
}

int test_zero_semantics_from_realloc() noexcept
{
	int* err = cx_errno_location();
	if (!err)
		return 50;

	int* p1 = cx::alloc_array<int>(4);
	if (!p1)
		return 51;
	*err = 0;
	if (reallocarray(p1, 0, sizeof(int)) != nullptr || *err != 0)
		return 52;

	int* p2 = cx::alloc_array<int>(4);
	if (!p2)
		return 53;
	*err = 0;
	if (reallocarray(p2, 4, 0) != nullptr || *err != 0)
		return 54;

	int* p3 = cx::alloc_array<int>(2);
	if (!p3)
		return 55;
	*err = 0;
	if (reallocarray(p3, 0, 0) != nullptr || *err != 0)
		return 56;

	int* p4 = cx::alloc_array<int>(2);
	if (!p4)
		return 57;
	*err = 0;
	if (cx::realloc_array<int>(p4, 0) != nullptr || *err != 0)
		return 58;

	*err = 0;
	void* ref_zero = realloc(nullptr, 0);
	const int ref_errno = *err;

	*err = 0;
	void* ra_zero_cnt = reallocarray(nullptr, 0, sizeof(int));
	if ((ra_zero_cnt == nullptr) != (ref_zero == nullptr) || *err != ref_errno)
	{
		if (ref_zero)
			free(ref_zero);
		if (ra_zero_cnt)
			free(ra_zero_cnt);
		return 59;
	}

	*err = 0;
	void* ra_zero_sz = reallocarray(nullptr, 4, 0);
	if ((ra_zero_sz == nullptr) != (ref_zero == nullptr) || *err != ref_errno)
	{
		if (ref_zero)
			free(ref_zero);
		if (ra_zero_cnt)
			free(ra_zero_cnt);
		if (ra_zero_sz)
			free(ra_zero_sz);
		return 60;
	}

	if (ref_zero != nullptr)
	{
		const usize ref_size = cxcrt_allocation_size(ref_zero);
		if (cxcrt_allocation_size(ra_zero_cnt) != ref_size ||
		    cxcrt_allocation_size(ra_zero_sz) != ref_size)
		{
			free(ref_zero);
			free(ra_zero_cnt);
			free(ra_zero_sz);
			return 61;
		}
	}

	int* grown_from_zero = cx::realloc_array<int>(static_cast<int*>(ra_zero_cnt), 2);
	if (!grown_from_zero || cxcrt_allocation_size(grown_from_zero) != 2 * sizeof(int))
	{
		if (ref_zero)
			free(ref_zero);
		if (ra_zero_sz)
			free(ra_zero_sz);
		if (grown_from_zero)
			free(grown_from_zero);
		else if (ra_zero_cnt)
			free(ra_zero_cnt);
		return 62;
	}
	grown_from_zero[0] = 7;
	grown_from_zero[1] = 9;
	free(grown_from_zero);

	if (ref_zero)
		free(ref_zero);
	if (ra_zero_sz)
		free(ra_zero_sz);

	return 0;
}

} // namespace

int main()
{
	if (int rc = test_checked_array_bytes())
		return rc;
	if (int rc = test_normal_growth_and_shrink())
		return rc;
	if (int rc = test_overflow_and_failure_preserve_pointer())
		return rc;
	if (int rc = test_zero_semantics_from_realloc())
		return rc;
	return 0;
}
