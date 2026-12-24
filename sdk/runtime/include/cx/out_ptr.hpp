// SPDX-License-Identifier: Apache-2.0
#pragma once

#if __STDC_HOSTED__
#error "cx/out_ptr.hpp requires a freestanding target"
#endif

#include <memory>
#include <tuple>
#include <type_traits>
#include <utility>

#ifndef __cpp_lib_out_ptr
namespace std {
namespace __cx_out_ptr_detail {

template<class T, class = void>
struct traits_pointer {};

template<class T>
struct traits_pointer<T, void_t<typename pointer_traits<T>::element_type>> {
    using type = typename pointer_traits<T>::element_type*;
};

template<class T, class = void>
struct element_pointer : traits_pointer<T> {};

template<class T>
struct element_pointer<T, void_t<typename T::element_type>>
{
	using type = typename T::element_type*;
};

template<class T, class = void>
struct smart_pointer : element_pointer<T> {};

template<class T>
struct smart_pointer<T, void_t<typename T::pointer>>
{
	using type = typename T::pointer;
};

template<class T>
struct smart_pointer<T*, void> { using type = T*; };

template<class T, class Requested>
struct selected_pointer { using type = Requested; };

template<class T>
struct selected_pointer<T, void> : smart_pointer<T> {};

template<class T>
inline constexpr bool is_shared = false;

template<class T>
inline constexpr bool is_shared<shared_ptr<T>> = true;

// Convert to the owner's pointer type before calling reset or its constructor.
template<class Smart, class Pointer>
constexpr auto owner_pointer(Pointer p)
{
	if constexpr (requires { typename smart_pointer<Smart>::type; })
		return static_cast<typename smart_pointer<Smart>::type>(p);
	else return p;
}

template<class Smart>
constexpr void clear(Smart& smart)
{
	if constexpr (is_pointer_v<Smart>)
		smart = nullptr;
	else if constexpr (requires { smart.reset(); })
		smart.reset();
	else
		smart = Smart();
}

template<class Smart, class Pointer, class... Args>
constexpr void adopt(Smart& smart, Pointer p, tuple<Args...>& args)
{
	if constexpr (is_pointer_v<Smart>)
	{
		static_assert(sizeof...(Args) == 0, "raw pointers do not take reset arguments");
		smart = static_cast<Smart>(p);
	}
	else
	{
		auto q = owner_pointer<Smart>(p);
		apply([&](auto&&... xs) constexpr {
			if constexpr (requires { smart.reset(q, std::forward<decltype(xs)>(xs)...); })
				smart.reset(q, std::forward<decltype(xs)>(xs)...);
			else
				smart = Smart(q, std::forward<decltype(xs)>(xs)...);
		}, std::move(args));
	}
}

// The void buffer supports C APIs taking void** while preserving a separate,
// typed buffer for constexpr calls taking Pointer*.
template<class Pointer>
class buffer
{
	Pointer ptr;
	void* erased = nullptr;
	bool use_erased = false;

public:
	constexpr explicit buffer(Pointer p) noexcept : ptr(p) {}
	constexpr Pointer* address() const noexcept { return addressof(const_cast<Pointer&>(ptr)); }
	void** erased_address() noexcept
		requires (is_pointer_v<Pointer> && !is_same_v<Pointer, void*>)
	{
		if (!use_erased) {
			erased = const_cast<void*>(static_cast<const volatile void*>(ptr));
			use_erased = true;
		}
		return addressof(erased);
	}
	constexpr Pointer value() const noexcept
	{
		if constexpr (is_pointer_v<Pointer> && !is_same_v<Pointer, void*>)
		{
			if (use_erased)
				return static_cast<Pointer>(erased);
		}
		return ptr;
	}
};

template<class Smart, class Pointer>
constexpr Pointer release(Smart& smart)
{
	if constexpr (is_pointer_v<Smart>)
		return static_cast<Pointer>(smart);
	else
		return static_cast<Pointer>(smart.release());
}

} // namespace __cx_out_ptr_detail

template<class Smart, class Pointer, class... Args>
class out_ptr_t
{
	static_assert(!__cx_out_ptr_detail::is_shared<Smart> || sizeof...(Args) != 0,
		"out_ptr for shared_ptr requires a deleter");
	static_assert(!is_pointer_v<Smart> || sizeof...(Args) == 0);
	Smart& smart;
	__cx_out_ptr_detail::buffer<Pointer> ptr;
	tuple<Args...> args;

public:
	explicit constexpr out_ptr_t(Smart& s, Args... xs)
		: smart(s), ptr(Pointer()), args(std::forward<Args>(xs)...)
	{
		__cx_out_ptr_detail::clear(smart);
	}
	out_ptr_t(const out_ptr_t&) = delete;
	out_ptr_t& operator=(const out_ptr_t&) = delete;
	constexpr ~out_ptr_t()
	{
		auto p = ptr.value();
		if constexpr (is_pointer_v<Smart>)
			__cx_out_ptr_detail::adopt(smart, p, args);
		else if (p != Pointer())
			__cx_out_ptr_detail::adopt(smart, p, args);
	}
	constexpr operator Pointer*() const noexcept { return ptr.address(); }
	operator void**() const noexcept
		requires (is_pointer_v<Pointer> && !is_same_v<Pointer, void*>)
	{
		return const_cast<__cx_out_ptr_detail::buffer<Pointer>&>(ptr).erased_address();
	}
};

template<class Smart, class Pointer, class... Args>
class inout_ptr_t
{
	static_assert(!__cx_out_ptr_detail::is_shared<Smart>, "inout_ptr does not support shared_ptr");
	static_assert(!is_pointer_v<Smart> || sizeof...(Args) == 0);
	Smart& smart;
	tuple<Args...> args;
	__cx_out_ptr_detail::buffer<Pointer> ptr;

public:
	explicit constexpr inout_ptr_t(Smart& s, Args... xs)
		: smart(s), args(std::forward<Args>(xs)...),
		  ptr(__cx_out_ptr_detail::release<Smart, Pointer>(s))
	{}
	inout_ptr_t(const inout_ptr_t&) = delete;
	inout_ptr_t& operator=(const inout_ptr_t&) = delete;
	constexpr ~inout_ptr_t()
	{
		auto p = ptr.value();
		if constexpr (is_pointer_v<Smart>)
			__cx_out_ptr_detail::adopt(smart, p, args);
		else if (p != Pointer())
			__cx_out_ptr_detail::adopt(smart, p, args);
	}
	constexpr operator Pointer*() const noexcept { return ptr.address(); }
	operator void**() const noexcept
		requires (is_pointer_v<Pointer> && !is_same_v<Pointer, void*>)
	{
		return const_cast<__cx_out_ptr_detail::buffer<Pointer>&>(ptr).erased_address();
	}
};

template<class Pointer = void, class Smart, class... Args>
[[nodiscard]] constexpr auto out_ptr(Smart& smart, Args&&... args)
{
	using P = typename __cx_out_ptr_detail::selected_pointer<Smart, Pointer>::type;
	return out_ptr_t<Smart, P, Args&&...>(smart, std::forward<Args>(args)...);
}

template<class Pointer = void, class Smart, class... Args>
[[nodiscard]] constexpr auto inout_ptr(Smart& smart, Args&&... args)
{
	using P = typename __cx_out_ptr_detail::selected_pointer<Smart, Pointer>::type;
	return inout_ptr_t<Smart, P, Args&&...>(smart, std::forward<Args>(args)...);
}

} // namespace std
#define __cpp_lib_out_ptr 202106L
#endif
