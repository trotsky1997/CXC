// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/memory.hpp requires a freestanding target"
#endif
#include <memory>
#include <type_traits>
#include <utility>

namespace std {
template<class T>
class allocator
{
public:
	using value_type = T;
	using size_type = size_t;
	using difference_type = ptrdiff_t;
	using propagate_on_container_move_assignment = true_type;
	using is_always_equal = true_type;

	constexpr allocator() noexcept = default;
	template<class U>
	constexpr allocator(const allocator<U>&) noexcept
	{}
	[[nodiscard]] constexpr T* allocate(size_t n)
	{
		if (n > size_t(-1) / sizeof(T))
			__builtin_trap();
		auto bytes = n * sizeof(T);
		if constexpr (alignof(T) > __STDCPP_DEFAULT_NEW_ALIGNMENT__)
			if (!is_constant_evaluated())
				return static_cast<T*>(::operator new(bytes, align_val_t(alignof(T))));
		return static_cast<T*>(::operator new(bytes));
	}
	constexpr void deallocate(T* data, size_t) noexcept
	{
		if constexpr (alignof(T) > __STDCPP_DEFAULT_NEW_ALIGNMENT__)
			if (!is_constant_evaluated())
				return ::operator delete(data, align_val_t(alignof(T)));
		::operator delete(data);
	}
	template<class U>
	constexpr bool operator==(const allocator<U>&) const noexcept
	{
		return true;
	}
};

template<class T, class... Args>
	requires(!is_array_v<T>)
constexpr unique_ptr<T> make_unique(Args&&... args)
{
	return unique_ptr<T>(new T(std::forward<Args>(args)...));
}
template<class T>
	requires is_unbounded_array_v<T>
constexpr unique_ptr<T> make_unique(size_t n)
{
	return unique_ptr<T>(new remove_extent_t<T>[n]());
}
}
