// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "vector.hpp"
#include <string_view>

namespace std {
// The zero-storage state is also the moved-from representation. data() still
// returns a distinct, non-null, zero-terminated character array in that state.
template<class Char, class Traits = char_traits<Char>, class Allocator = allocator<Char>>
class basic_string
{
	static_assert(is_same_v<Traits, char_traits<Char>> && is_same_v<Allocator, allocator<Char>>,
		"freestanding string requires standard traits and allocator");
	using view = basic_string_view<Char, Traits>;
	vector<Char, Allocator> storage_;
	Char zero_{};

	constexpr size_t required(size_t more) const noexcept
	{
		if (more > max_size() - size())
			__builtin_trap();
		return size() + more + 1;
	}

public:
	using value_type = Char;
	using traits_type = Traits;
	using allocator_type = Allocator;
	using size_type = size_t;
	using difference_type = ptrdiff_t;
	using reference = Char&;
	using const_reference = const Char&;
	using pointer = Char*;
	using const_pointer = const Char*;
	using iterator = Char*;
	using const_iterator = const Char*;
	static constexpr size_t npos = size_t(-1);

	constexpr basic_string() noexcept = default;
	constexpr basic_string(const basic_string&) = default;
	constexpr basic_string(basic_string&&) noexcept = default;
	constexpr basic_string& operator=(const basic_string&) = default;
	constexpr basic_string& operator=(basic_string&&) noexcept = default;
	constexpr basic_string(size_t n, Char c) { resize(n, c); }
	constexpr basic_string(const Char* s, size_t n) { append(s, n); }
	constexpr basic_string(const Char* s) : basic_string(s, Traits::length(s)) {}
	constexpr basic_string(nullptr_t) = delete;
	constexpr basic_string(initializer_list<Char> init) : basic_string(init.begin(), init.size()) {}
	constexpr explicit basic_string(view s) : basic_string(s.data(), s.size()) {}
	template<input_iterator It>
	constexpr basic_string(It first, It last)
	{
		for (; first != last; ++first)
			push_back(*first);
	}

	constexpr Char* data() noexcept { return storage_.empty() ? &zero_ : storage_.data(); }
	constexpr const Char* data() const noexcept { return storage_.empty() ? &zero_ : storage_.data(); }
	constexpr const Char* c_str() const noexcept { return data(); }
	constexpr size_t size() const noexcept { return storage_.empty() ? 0 : storage_.size() - 1; }
	constexpr size_t length() const noexcept { return size(); }
	constexpr bool empty() const noexcept { return size() == 0; }
	constexpr size_t capacity() const noexcept { return storage_.capacity() ? storage_.capacity() - 1 : 0; }
	constexpr size_t max_size() const noexcept { return storage_.max_size() - 1; }
	constexpr void reserve(size_t n)
	{
		if (n > max_size())
			__builtin_trap();
		if (n > capacity())
			storage_.reserve(n + 1);
	}
	constexpr void clear() noexcept { storage_.clear(); }
	constexpr void shrink_to_fit() { storage_.shrink_to_fit(); }
	constexpr void swap(basic_string& other) noexcept { storage_.swap(other.storage_); }
	friend constexpr void swap(basic_string& left, basic_string& right) noexcept { left.swap(right); }
	constexpr iterator begin() noexcept { return data(); }
	constexpr const_iterator begin() const noexcept { return data(); }
	constexpr iterator end() noexcept { return data() + size(); }
	constexpr const_iterator end() const noexcept { return data() + size(); }
	constexpr const_iterator cbegin() const noexcept { return begin(); }
	constexpr const_iterator cend() const noexcept { return end(); }
	constexpr Char& operator[](size_t i)
	{
		if (i > size())
			__builtin_trap();
		return data()[i];
	}
	constexpr const Char& operator[](size_t i) const
	{
		if (i > size())
			__builtin_trap();
		return data()[i];
	}
	constexpr Char& at(size_t i)
	{
		if (i >= size())
			__builtin_trap();
		return data()[i];
	}
	constexpr const Char& at(size_t i) const
	{
		if (i >= size())
			__builtin_trap();
		return data()[i];
	}
	constexpr Char& front() { return at(0); }
	constexpr const Char& front() const { return at(0); }
	constexpr Char& back() { return at(size() - 1); }
	constexpr const Char& back() const { return at(size() - 1); }
	constexpr void push_back(Char c)
	{
		if (storage_.empty())
			storage_.push_back(Char{});
		storage_.push_back(Char{});
		back() = c;
	}
	constexpr void pop_back()
	{
		back() = Char{};
		storage_.pop_back();
	}
	constexpr void resize(size_t n, Char c = Char())
	{
		if (n > max_size())
			__builtin_trap();
		const auto old = size();
		if (n == old)
			return;
		storage_.resize(n + 1, c);
		if (n > old)
			storage_[old] = c;
		storage_[n] = Char{};
	}
	constexpr basic_string& append(const Char* s, size_t n)
	{
		if (!n)
			return *this;
		const auto count = required(n);
		const auto old = size();
		if (count > storage_.capacity())
		{
			// Keep the original allocation alive until s has been copied.
			vector<Char> fresh;
			fresh.reserve(std::max(count, old + 1 + std::min(old, max_size() - old)));
			fresh.resize(count);
			Traits::copy(fresh.data(), data(), old);
			Traits::copy(fresh.data() + old, s, n);
			storage_.swap(fresh);
		}
		else
		{
			storage_.resize(count);
			Traits::move(data() + old, s, n);
		}
		return *this;
	}
	constexpr basic_string& append(view v) { return append(v.data(), v.size()); }
	constexpr basic_string& append(size_t n, Char c)
	{
		resize(required(n) - 1, c);
		return *this;
	}
	constexpr basic_string& operator+=(view v) { return append(v); }
	constexpr basic_string& operator+=(Char c)
	{
		push_back(c);
		return *this;
	}
	constexpr basic_string& operator=(const Char* s) { return *this = basic_string(s); }
	constexpr basic_string& operator=(view v) { return *this = basic_string(v); }
	constexpr basic_string& operator=(Char c)
	{
		clear();
		push_back(c);
		return *this;
	}
	constexpr operator view() const noexcept { return { data(), size() }; }
	constexpr basic_string substr(size_t pos = 0, size_t n = npos) const
	{
		if (pos > size())
			__builtin_trap();
		return basic_string(data() + pos, std::min(n, size() - pos));
	}
	constexpr size_t find(view part, size_t pos = 0) const noexcept { return view(*this).find(part, pos); }
	constexpr size_t find(Char c, size_t pos = 0) const noexcept { return view(*this).find(c, pos); }
	constexpr bool starts_with(view part) const noexcept { return view(*this).starts_with(part); }
	constexpr bool ends_with(view part) const noexcept { return view(*this).ends_with(part); }
	constexpr bool contains(view part) const noexcept { return view(*this).find(part) != npos; }
	constexpr int compare(view rhs) const noexcept { return view(*this).compare(rhs); }
	friend constexpr bool operator==(const basic_string& a, const basic_string& b) noexcept
	{
		return a.compare(b) == 0;
	}
	friend constexpr auto operator<=>(const basic_string& a, const basic_string& b) noexcept
	{
		return a.compare(b) <=> 0;
	}
	friend constexpr basic_string operator+(basic_string a, const basic_string& b)
	{
		a.append(b);
		return a;
	}
	friend constexpr basic_string operator+(basic_string a, Char c)
	{
		a.push_back(c);
		return a;
	}
	friend constexpr basic_string operator+(Char c, const basic_string& b)
	{
		basic_string result(1, c);
		result.append(b);
		return result;
	}
};
using string = basic_string<char>;
using u8string = basic_string<char8_t>;
using u16string = basic_string<char16_t>;
using u32string = basic_string<char32_t>;
using wstring = basic_string<wchar_t>;
inline namespace literals {
inline namespace string_literals {
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wliteral-suffix"
constexpr string operator""s(const char* s, size_t n)
{
	return string(s, n);
}
#pragma GCC diagnostic pop
}
}
}
