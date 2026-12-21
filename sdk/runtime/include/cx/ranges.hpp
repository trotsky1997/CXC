// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <iterator>
#include <ranges>
#include <tuple>
#include <utility>

// The hosted implementation provides the tag, conversions and closures.
// The freestanding headers retain the view algorithms, but omit containers.
#if __cplusplus > 202002L && !defined(__glibcxx_ranges_to_container)
namespace std {
struct from_range_t
{
	explicit from_range_t() = default;
};
inline constexpr from_range_t from_range{};
}

namespace cx::detail::collect {
namespace r = std::ranges;

template<class C, class R>
concept compatible = !r::input_range<C> || std::convertible_to<r::range_reference_t<R>, r::range_value_t<C>>;

template<class R>
concept classic = r::common_range<R> &&
	std::derived_from<typename std::iterator_traits<r::iterator_t<R>>::iterator_category, std::input_iterator_tag>;

// Used only for CTAD if a container has an iterator-pair deduction guide
// but no from_range guide. A sentinel in the input need not be an iterator.
template<class R>
struct probe
{
	using iterator_category = std::input_iterator_tag;
	using value_type = r::range_value_t<R>;
	using difference_type = std::ptrdiff_t;
	using reference = r::range_reference_t<R>;
	using pointer = std::add_pointer_t<reference>;
	reference operator*() const;
	pointer operator->() const;
	probe& operator++();
	probe operator++(int);
	bool operator==(const probe&) const;
};

template<class C, class V>
constexpr void append(C& result, V&& value)
{
	if constexpr (requires { result.emplace_back(std::forward<V>(value)); })
		result.emplace_back(std::forward<V>(value));
	else if constexpr (requires { result.push_back(std::forward<V>(value)); })
		result.push_back(std::forward<V>(value));
	else if constexpr (requires { result.emplace(result.end(), std::forward<V>(value)); })
		result.emplace(result.end(), std::forward<V>(value));
	else
		result.insert(result.end(), std::forward<V>(value));
}

template<class C, class R>
constexpr void reserve(C& result, R& source)
{
	if constexpr (r::sized_range<C> && requires(r::range_size_t<C> n) {
					  result.reserve(n);
					  { result.capacity() } -> std::same_as<r::range_size_t<C>>;
					  { result.max_size() } -> std::same_as<r::range_size_t<C>>;
				  })
	{
#if defined(__cpp_lib_ranges_reserve_hint)
		if constexpr (r::approximately_sized_range<R>)
			result.reserve(static_cast<r::range_size_t<C>>(r::reserve_hint(source)));
#else
		if constexpr (r::sized_range<R>)
			result.reserve(static_cast<r::range_size_t<C>>(r::size(source)));
#endif
	}
}

template<class...>
inline constexpr bool partial = true;
template<class First, class... Args>
inline constexpr bool partial<First, Args...> = !r::input_range<First>;

// A closure owns its bound constructor arguments. Forward the closure's
// value category so a consumed closure can pass move-only arguments.
template<class Convert, class... Args>
struct closure : r::range_adaptor_closure<closure<Convert, Args...>>
{
	std::tuple<Args...> args;

	template<class Self, r::input_range R>
	constexpr auto operator()(this Self&& self, R&& source)
	{
		return std::apply(
			[&](auto&&... values) {
				return Convert{}(std::forward<R>(source), std::forward<decltype(values)>(values)...);
			},
			std::forward<Self>(self).args);
	}
};
template<class Convert, class... Args>
constexpr auto bind(Args&&... values)
{
	using result = closure<Convert, std::decay_t<Args>...>;
	return result{ {}, std::tuple<std::decay_t<Args>...>(std::forward<Args>(values)...) };
}
}

namespace std::ranges {
template<class C, input_range R, class... Args>
	requires(!view<C>)
constexpr C to(R&& source, Args&&... values)
{
	static_assert(is_class_v<C> && same_as<C, remove_cv_t<C>>);
	namespace collect = ::cx::detail::collect;
	if constexpr (!collect::compatible<C, R>)
	{
		static_assert(input_range<range_reference_t<R>>,
					  "range elements cannot be converted to the destination value type");
		auto convert = [](auto&& nested) {
			return ranges::to<range_value_t<C>>(std::forward<decltype(nested)>(nested));
		};
		return ranges::to<C>(views::transform(ref_view(source), convert), std::forward<Args>(values)...);
	}
	else if constexpr (constructible_from<C, R, Args...>)
		return C(std::forward<R>(source), std::forward<Args>(values)...);
	else if constexpr (constructible_from<C, from_range_t, R, Args...>)
		return C(from_range, std::forward<R>(source), std::forward<Args>(values)...);
	else if constexpr (collect::classic<R> && constructible_from<C, iterator_t<R>, sentinel_t<R>, Args...>)
		return C(ranges::begin(source), ranges::end(source), std::forward<Args>(values)...);
	else
	{
		C result(std::forward<Args>(values)...);
		collect::reserve(result, source);
		for (auto&& v : source)
			collect::append(result, std::forward<decltype(v)>(v));
		return result;
	}
}

template<template<class...> class C, input_range R, class... Args>
constexpr auto to(R&& source, Args&&... values)
{
	auto select = [] {
		using it = ::cx::detail::collect::probe<R>;
		if constexpr (requires { C(declval<R>(), declval<Args>()...); })
			return type_identity<decltype(C(declval<R>(), declval<Args>()...))>{};
		else if constexpr (requires { C(from_range, declval<R>(), declval<Args>()...); })
			return type_identity<decltype(C(from_range, declval<R>(), declval<Args>()...))>{};
		else
			return type_identity<decltype(C(declval<it>(), declval<it>(), declval<Args>()...))>{};
	};
	using container = typename decltype(select())::type;
	return ranges::to<container>(std::forward<R>(source), std::forward<Args>(values)...);
}

template<class C, class... Args>
	requires(!view<C> && ::cx::detail::collect::partial<Args...>)
constexpr auto to(Args&&... values)
{
	static_assert(is_class_v<C> && same_as<C, remove_cv_t<C>>);
	using convert = decltype([](auto&&... x) { return ranges::to<C>(std::forward<decltype(x)>(x)...); });
	return ::cx::detail::collect::bind<convert>(std::forward<Args>(values)...);
}

template<template<class...> class C, class... Args>
	requires(::cx::detail::collect::partial<Args...>)
constexpr auto to(Args&&... values)
{
	using convert = decltype([](auto&&... x) { return ranges::to<C>(std::forward<decltype(x)>(x)...); });
	return ::cx::detail::collect::bind<convert>(std::forward<Args>(values)...);
}
}
#endif
