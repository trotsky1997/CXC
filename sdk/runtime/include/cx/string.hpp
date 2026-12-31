// SPDX-License-Identifier: Apache-2.0
#pragma once
// The actual selected Native runtime supplies finite byte and path code-unit owners.
// Other existing generic string implementations keep their own required
// vector/allocator/view closure; it is not part of this selected profile.
#if defined(CX_NATIVE_SELECTED_CHAR_STRING)
#include <cx/native_char_string.hpp>
#else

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

	constexpr static size_t slice_size(size_t length, size_t pos, size_t n)
	{
		if (pos > length)
			__builtin_trap();
		return std::min(length - pos, n);
	}
	constexpr size_t offset(const Char* it) const
	{
		// Do not subtract unrelated pointers. In constant evaluation the
		// language also rejects invalid pointer comparisons on dereference.
		if consteval
		{
			if (it < data() || it > data() + size())
				__builtin_trap();
			return size_t(it - data());
		}
		else
		{
			auto begin = reinterpret_cast<__UINTPTR_TYPE__>(data());
			auto value = reinterpret_cast<__UINTPTR_TYPE__>(it);
			if (value < begin || value - begin > size() * sizeof(Char) || (value - begin) % sizeof(Char))
				__builtin_trap();
			return (value - begin) / sizeof(Char);
		}
	}
	constexpr size_t distance(const Char* first, const Char* last) const
	{
		auto a = offset(first), b = offset(last);
		if (a > b)
			__builtin_trap();
		return b - a;
	}

	// source == nullptr denotes a fill. Use separate storage when growth
	// would move an aliased input before it has been read. Shrinking can
	// copy the input first, then close the gap with a single memmove.
	constexpr basic_string& splice(size_t pos, size_t count, const Char* source, size_t n, Char fill = {})
	{
		const auto old = size();
		const auto removed = slice_size(old, pos, count);
		if (n > max_size() - (old - removed))
			__builtin_trap();
		if (!n && !removed)
			return *this;
		const auto next = old - removed + n;
		const auto suffix = old - pos - removed;
		const auto write = [&](Char* dst) {
			if (!n)
				return;
			if (source)
				Traits::move(dst, source, n);
			else
				Traits::assign(dst, n, fill);
		};
		bool aliases = false;
		if (source && n > removed && suffix)
		{
			if consteval
			{
				// Pointer ordering across allocations is not constexpr.
				// Constant evaluation can always afford a temporary.
				aliases = true;
			}
			else
			{
				auto before = std::less<const Char*>{};
				aliases = !before(source, data()) && !before(data() + old, source);
			}
		}
		if (next > capacity() || aliases)
		{
			vector<Char> fresh;
			auto target = next > capacity() ? std::max(next, old + std::min(max_size() - old, old)) : capacity();
			fresh.reserve(target + 1);
			fresh.resize(next + 1);
			if (pos)
				Traits::copy(fresh.data(), data(), pos);
			write(fresh.data() + pos);
			if (suffix)
				Traits::copy(fresh.data() + pos + n, data() + pos + removed, suffix);
			storage_.swap(fresh);
		}
		else
		{
			if (next > old)
				storage_.resize(next + 1);
			auto* dst = data() + pos;
			if (n <= removed)
				write(dst);
			if (n != removed && suffix)
				Traits::move(dst + n, dst + removed, suffix);
			if (n > removed)
				write(dst);
			if (next < old)
				storage_.resize(next + 1);
			data()[next] = Char{};
		}
		return *this;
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
	using reverse_iterator = std::reverse_iterator<iterator>;
	using const_reverse_iterator = std::reverse_iterator<const_iterator>;
	static constexpr size_t npos = size_t(-1);

	constexpr basic_string() noexcept = default;
	constexpr explicit basic_string(const Allocator&) noexcept {}
	constexpr basic_string(const basic_string& s, const Allocator&) : basic_string(s) {}
	constexpr basic_string(basic_string&& s, const Allocator&) noexcept : basic_string(std::move(s)) {}
	constexpr basic_string(const basic_string& s, size_type pos, size_type count = npos, const Allocator& = Allocator())
	{
		auto n = slice_size(s.size(), pos, count);
		append(s.data() + pos, n);
	}
	constexpr basic_string(const basic_string&) = default;
	constexpr basic_string(basic_string&&) noexcept = default;
	constexpr basic_string& operator=(const basic_string&) = default;
	constexpr basic_string& operator=(basic_string&&) noexcept = default;
	constexpr basic_string(size_t n, Char c, const Allocator& = Allocator()) { resize(n, c); }
	constexpr basic_string(const Char* s, size_t n, const Allocator& = Allocator()) { append(s, n); }
	constexpr basic_string(const Char* s, const Allocator& = Allocator())
	{
		if (!s)
			__builtin_trap();
		append(s, Traits::length(s));
	}
	constexpr basic_string(nullptr_t) = delete;
	constexpr basic_string(initializer_list<Char> init, const Allocator& = Allocator())
		: basic_string(init.begin(), init.size())
	{}
	constexpr explicit basic_string(view s, const Allocator& = Allocator()) : basic_string(s.data(), s.size()) {}
	template<input_iterator It>
	constexpr basic_string(It first, It last, const Allocator& = Allocator())
	{
		for (; first != last; ++first)
			push_back(*first);
	}

	template<ranges::input_range Range>
		requires convertible_to<ranges::range_reference_t<Range>, Char>
	constexpr basic_string(from_range_t, Range&& range, const Allocator& = Allocator())
	{
		if constexpr (ranges::sized_range<Range>)
			reserve(ranges::size(range));
		for (auto&& c : range)
			push_back(static_cast<Char>(c));
	}
	constexpr allocator_type get_allocator() const noexcept { return {}; }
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
		{
			storage_.reserve(n + 1);
			if (storage_.empty())
				storage_.push_back(Char{});
		}
	}
	constexpr void clear() noexcept
	{
		if (!storage_.empty())
		{
			storage_.resize(1);
			storage_.front() = Char{};
		}
	}
	constexpr void shrink_to_fit() { storage_.shrink_to_fit(); }
	constexpr void swap(basic_string& other) noexcept { storage_.swap(other.storage_); }
	friend constexpr void swap(basic_string& left, basic_string& right) noexcept { left.swap(right); }
	constexpr iterator begin() noexcept { return data(); }
	constexpr const_iterator begin() const noexcept { return data(); }
	constexpr iterator end() noexcept { return data() + size(); }
	constexpr const_iterator end() const noexcept { return data() + size(); }
	constexpr const_iterator cbegin() const noexcept { return begin(); }
	constexpr const_iterator cend() const noexcept { return end(); }
	constexpr reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
	constexpr reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
	constexpr const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
	constexpr const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
	constexpr const_reverse_iterator crbegin() const noexcept { return rbegin(); }
	constexpr const_reverse_iterator crend() const noexcept { return rend(); }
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

	template<class Operation>
	constexpr void resize_and_overwrite(size_t n, Operation operation)
	{
		resize(n);
		// Even a zero-capacity string has a writable terminator.
		auto count = std::move(operation)(data(), size_t(n));
		if constexpr (is_signed_v<decltype(count)>)
			if (count < 0)
				__builtin_trap();
		if (size_t(count) > n)
			__builtin_trap();
		const auto used = size_t(count);
		resize(used);
		data()[used] = Char{};
	}

	constexpr basic_string& append(const Char* s, size_t n)
	{
		if (n && !s)
			__builtin_trap();
		return splice(size(), 0, s, n);
	}
	constexpr basic_string& append(view v) { return append(v.data(), v.size()); }
	constexpr basic_string& append(view s, size_t pos, size_t n = npos)
	{
		auto count = slice_size(s.size(), pos, n);
		return count ? append(s.data() + pos, count) : *this;
	}
	constexpr basic_string& append(size_t n, Char c) { return splice(size(), 0, nullptr, n, c); }
	constexpr basic_string& append(initializer_list<Char> chars) { return append(chars.begin(), chars.size()); }
	template<input_iterator It>
	constexpr basic_string& append(It first, It last)
	{
		return append(basic_string(std::move(first), std::move(last)));
	}
	template<ranges::input_range Range>
		requires convertible_to<ranges::range_reference_t<Range>, Char>
	constexpr basic_string& append_range(Range&& range)
	{
		if constexpr (ranges::contiguous_range<Range> && ranges::sized_range<Range> &&
					  same_as<ranges::range_value_t<Range>, Char> && requires {
						  { ranges::data(range) } -> convertible_to<const Char*>;
					  })
			return append(ranges::data(range), ranges::size(range));
		else
			return append(basic_string(from_range, std::forward<Range>(range)));
	}

	constexpr basic_string& assign(const Char* s) { return assign(view(s)); }
	constexpr basic_string& assign(basic_string&& other) noexcept { return *this = std::move(other); }
	constexpr basic_string& assign(view v) { return splice(0, size(), v.data(), v.size()); }
	constexpr basic_string& assign(const Char* s, size_t n)
	{
		if (n && !s)
			__builtin_trap();
		return splice(0, size(), s, n);
	}
	constexpr basic_string& assign(view v, size_t pos, size_t n = npos)
	{
		auto count = slice_size(v.size(), pos, n);
		return assign(count ? v.data() + pos : nullptr, count);
	}
	constexpr basic_string& assign(size_t count, Char c) { return splice(0, size(), nullptr, count, c); }
	constexpr basic_string& assign(initializer_list<Char> chars) { return assign(chars.begin(), chars.size()); }
	template<input_iterator It>
	constexpr basic_string& assign(It first, It last)
	{
		return assign(basic_string(std::move(first), std::move(last)));
	}
	template<ranges::input_range Range>
		requires convertible_to<ranges::range_reference_t<Range>, Char>
	constexpr basic_string& assign_range(Range&& range)
	{
		return assign(basic_string(from_range, std::forward<Range>(range)));
	}

	constexpr basic_string& insert(size_t pos, view v) { return splice(pos, 0, v.data(), v.size()); }
	constexpr basic_string& insert(size_t pos, view v, size_t start, size_t count = npos)
	{
		auto n = slice_size(v.size(), start, count);
		return splice(pos, 0, n ? v.data() + start : nullptr, n);
	}
	constexpr basic_string& insert(size_t pos, const Char* s, size_t count)
	{
		if (count && !s)
			__builtin_trap();
		return splice(pos, 0, s, count);
	}
	constexpr basic_string& insert(size_t pos, size_t count, Char c) { return splice(pos, 0, nullptr, count, c); }
	template<class Pos>
		requires(is_pointer_v<Pos> && convertible_to<Pos, const Char*>)
	constexpr iterator insert(Pos it, size_t count, Char c)
	{
		auto pos = offset(it);
		insert(pos, count, c);
		return data() + pos;
	}
	template<class Pos>
		requires(is_pointer_v<Pos> && convertible_to<Pos, const Char*>)
	constexpr iterator insert(Pos it, Char c)
	{
		return insert(it, 1, c);
	}
	template<input_iterator It>
	constexpr iterator insert(const_iterator it, It first, It last)
	{
		auto pos = offset(it);
		insert(pos, basic_string(std::move(first), std::move(last)));
		return data() + pos;
	}
	template<class Pos>
		requires(is_pointer_v<Pos> && convertible_to<Pos, const Char*>)
	constexpr iterator insert(Pos it, initializer_list<Char> init)
	{
		return insert(it, init.begin(), init.end());
	}
	template<ranges::input_range Range>
		requires convertible_to<ranges::range_reference_t<Range>, Char>
	constexpr iterator insert_range(const_iterator it, Range&& range)
	{
		const auto pos = offset(it);
		insert(pos, basic_string(from_range, std::forward<Range>(range)));
		return data() + pos;
	}

	constexpr basic_string& erase(size_t pos = 0, size_t count = npos) { return splice(pos, count, nullptr, 0); }
	template<class Pos>
		requires(is_pointer_v<Pos> && convertible_to<Pos, const Char*>)
	constexpr iterator erase(Pos it)
	{
		auto pos = offset(it);
		if (pos == size())
			__builtin_trap();
		erase(pos, 1);
		return data() + pos;
	}
	template<class Pos>
		requires(is_pointer_v<Pos> && convertible_to<Pos, const Char*>)
	constexpr iterator erase(Pos first, const_iterator last)
	{
		auto pos = offset(first);
		erase(pos, distance(first, last));
		return data() + pos;
	}
	constexpr basic_string& replace(size_t pos, size_t removed, view v)
	{
		return splice(pos, removed, v.data(), v.size());
	}
	constexpr basic_string& replace(size_t pos, size_t removed, view v, size_t start, size_t count = npos)
	{
		auto n = slice_size(v.size(), start, count);
		return splice(pos, removed, n ? v.data() + start : nullptr, n);
	}
	constexpr basic_string& replace(size_t pos, size_t removed, const Char* s, size_t n)
	{
		if (n && !s)
			__builtin_trap();
		return splice(pos, removed, s, n);
	}
	constexpr basic_string& replace(size_t pos, size_t removed, size_t n, Char c)
	{
		return splice(pos, removed, nullptr, n, c);
	}
	template<class Pos>
		requires(is_pointer_v<Pos> && convertible_to<Pos, const Char*>)
	constexpr basic_string& replace(Pos first, const_iterator last, view v)
	{
		return replace(offset(first), distance(first, last), v);
	}
	template<class Pos>
		requires(is_pointer_v<Pos> && convertible_to<Pos, const Char*>)
	constexpr basic_string& replace(Pos first, const_iterator last, const Char* s, size_t n)
	{
		return replace(offset(first), distance(first, last), s, n);
	}
	template<class Pos>
		requires(is_pointer_v<Pos> && convertible_to<Pos, const Char*>)
	constexpr basic_string& replace(Pos first, const_iterator last, size_t n, Char c)
	{
		return replace(offset(first), distance(first, last), n, c);
	}
	template<input_iterator It>
	constexpr basic_string& replace(const_iterator first, const_iterator last, It from, It to)
	{
		return replace(first, last, basic_string(std::move(from), std::move(to)));
	}
	template<class Pos>
		requires(is_pointer_v<Pos> && convertible_to<Pos, const Char*>)
	constexpr basic_string& replace(Pos first, const_iterator last, initializer_list<Char> init)
	{
		return replace(first, last, init.begin(), init.size());
	}
	template<ranges::input_range Range>
		requires convertible_to<ranges::range_reference_t<Range>, Char>
	constexpr basic_string& replace_with_range(const_iterator first, const_iterator last, Range&& range)
	{
		return replace(first, last, basic_string(from_range, std::forward<Range>(range)));
	}

	constexpr size_t copy(Char* out, size_t count, size_t pos = 0) const
	{
		auto n = slice_size(size(), pos, count);
		if (n)
		{
			if (!out)
				__builtin_trap();
			Traits::copy(out, data() + pos, n);
		}
		return n;
	}

	constexpr basic_string& operator+=(view v) { return append(v); }
	constexpr basic_string& operator+=(Char c)
	{
		push_back(c);
		return *this;
	}
	constexpr basic_string& operator+=(initializer_list<Char> chars) { return append(chars); }
	constexpr basic_string& operator=(initializer_list<Char> chars) { return assign(chars); }
	constexpr basic_string& operator=(nullptr_t) = delete;
	constexpr basic_string& operator=(const Char* s) { return assign(s); }
	constexpr basic_string& operator=(view v) { return assign(v); }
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
	constexpr size_t find(view v, size_t pos = 0) const noexcept { return view(*this).find(v, pos); }
	constexpr size_t find(Char c, size_t pos = 0) const noexcept { return view(*this).find(c, pos); }
	constexpr size_t find(const Char* s, size_t pos, size_t n) const { return view(*this).find(s, pos, n); }
	constexpr size_t rfind(view v, size_t pos = npos) const noexcept { return view(*this).rfind(v, pos); }
	constexpr size_t rfind(Char c, size_t pos = npos) const noexcept { return view(*this).rfind(c, pos); }
	constexpr size_t rfind(const Char* s, size_t pos, size_t n) const { return view(*this).rfind(s, pos, n); }
	constexpr size_t find_first_of(view v, size_t pos = 0) const noexcept { return view(*this).find_first_of(v, pos); }
	constexpr size_t find_first_of(Char c, size_t pos = 0) const noexcept { return view(*this).find_first_of(c, pos); }
	constexpr size_t find_first_of(const Char* s, size_t pos, size_t n) const
	{
		return view(*this).find_first_of(s, pos, n);
	}
	constexpr size_t find_last_of(view v, size_t pos = npos) const noexcept { return view(*this).find_last_of(v, pos); }
	constexpr size_t find_last_of(Char c, size_t pos = npos) const noexcept { return view(*this).find_last_of(c, pos); }
	constexpr size_t find_last_of(const Char* s, size_t pos, size_t n) const
	{
		return view(*this).find_last_of(s, pos, n);
	}
	constexpr size_t find_first_not_of(view v, size_t pos = 0) const noexcept
	{
		return view(*this).find_first_not_of(v, pos);
	}
	constexpr size_t find_first_not_of(Char c, size_t pos = 0) const noexcept
	{
		return view(*this).find_first_not_of(c, pos);
	}
	constexpr size_t find_first_not_of(const Char* s, size_t pos, size_t n) const
	{
		return view(*this).find_first_not_of(s, pos, n);
	}
	constexpr size_t find_last_not_of(view v, size_t pos = npos) const noexcept
	{
		return view(*this).find_last_not_of(v, pos);
	}
	constexpr size_t find_last_not_of(Char c, size_t pos = npos) const noexcept
	{
		return view(*this).find_last_not_of(c, pos);
	}
	constexpr size_t find_last_not_of(const Char* s, size_t pos, size_t n) const
	{
		return view(*this).find_last_not_of(s, pos, n);
	}
	constexpr bool starts_with(view part) const noexcept { return view(*this).starts_with(part); }
	constexpr bool ends_with(view part) const noexcept { return view(*this).ends_with(part); }
	constexpr bool contains(view part) const noexcept { return view(*this).find(part) != npos; }
	constexpr bool starts_with(Char c) const noexcept { return !empty() && Traits::eq(front(), c); }
	constexpr bool ends_with(Char c) const noexcept { return !empty() && Traits::eq(back(), c); }
	constexpr bool contains(Char c) const noexcept { return find(c) != npos; }
	constexpr int compare(size_t pos, size_t n, view v) const
	{
		auto count = slice_size(size(), pos, n);
		return view(data() + pos, count).compare(v);
	}
	constexpr int compare(size_t pos, size_t n, view v, size_t start, size_t count = npos) const
	{
		auto used = slice_size(v.size(), start, count);
		return compare(pos, n, used ? view(v.data() + start, used) : view{});
	}
	constexpr int compare(size_t pos, size_t n, const Char* s, size_t count) const
	{
		return compare(pos, n, view(s, count));
	}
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
template<input_iterator It, class Alloc = allocator<iter_value_t<It>>>
basic_string(It, It, Alloc = Alloc()) -> basic_string<iter_value_t<It>, char_traits<iter_value_t<It>>, Alloc>;
template<ranges::input_range R, class Alloc = allocator<ranges::range_value_t<R>>>
basic_string(from_range_t, R&&, Alloc = Alloc())
	-> basic_string<ranges::range_value_t<R>, char_traits<ranges::range_value_t<R>>, Alloc>;

template<class Char, class Traits, class Alloc, class U = Char>
constexpr size_t erase(basic_string<Char, Traits, Alloc>& s, const U& item)
{
	auto pos = std::remove(s.begin(), s.end(), item);
	size_t n = size_t(s.end() - pos);
	s.erase(pos, s.end());
	return n;
}
template<class Char, class Traits, class Alloc, class Pred>
constexpr size_t erase_if(basic_string<Char, Traits, Alloc>& s, Pred pred)
{
	auto pos = std::remove_if(s.begin(), s.end(), pred);
	size_t n = size_t(s.end() - pos);
	s.erase(pos, s.end());
	return n;
}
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

#endif // CX_NATIVE_SELECTED_CHAR_STRING
