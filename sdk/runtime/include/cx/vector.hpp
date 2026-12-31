// SPDX-License-Identifier: Apache-2.0
#pragma once
#if defined(CX_NATIVE_SELECTED_FINITE_VECTOR)
#include <cx/native_vector.hpp>
#else
#if __STDC_HOSTED__
#error "cx/vector.hpp is the freestanding implementation. Use <vector> for hosted programs."
#endif

#include <algorithm>
#include <compare>
#include <initializer_list>
#include <iterator>
#include <limits>
#include "ranges.hpp"
#include "memory.hpp"
#include <utility>

namespace std {
// This profile has no exception unwinder. Allocation failure, exceeding max_size,
// or an invalid subscript traps. The packed bool specialization is not provided.
template<class T, class Allocator = allocator<T>>
class vector
{
	static_assert(is_same_v<Allocator, allocator<T>>, "freestanding vector supports std::allocator");
	static_assert(is_same_v<T, remove_cv_t<T>> && !is_same_v<T, bool>, "unsupported freestanding vector element");
	T* data_ = nullptr;
	size_t size_ = 0;
	size_t capacity_ = 0;

	// Keep observers with their allocation, including across swap and move.
	// Invalidating one range detaches the affected cursors before memory dies.
	// No allocation is needed to obtain or copy an iterator.
	struct observer
	{
		mutable const vector* owner = nullptr;
		mutable observer* next = nullptr;
		mutable observer* prev = nullptr;
		mutable bool stale = false;
		size_t index = 0;
	};
	mutable observer* head_ = nullptr;
	mutable unsigned char busy_ = 0;

	constexpr void lock() const noexcept
	{
		if (!std::is_constant_evaluated())
			while (__atomic_test_and_set(&busy_, __ATOMIC_ACQUIRE))
				__builtin_ia32_pause();
	}
	constexpr void unlock() const noexcept
	{
		if (!std::is_constant_evaluated())
			__atomic_clear(&busy_, __ATOMIC_RELEASE);
	}
	constexpr void attach(observer* o) const noexcept
	{
		lock();
		o->owner = this;
		o->prev = nullptr;
		o->next = head_;
		if (head_)
			head_->prev = o;
		head_ = o;
		unlock();
	}
	constexpr void detach(observer* o) const noexcept
	{
		lock();
		if (o->prev)
			o->prev->next = o->next;
		else
			head_ = o->next;
		if (o->next)
			o->next->prev = o->prev;
		o->owner = nullptr;
		o->next = o->prev = nullptr;
		unlock();
	}
	constexpr void invalidate(size_t from) noexcept
	{
		for (auto o = head_; o;)
		{
			auto next = o->next;
			if (o->index >= from)
			{
				detach(o);
				o->stale = true;
			}
			o = next;
		}
	}
	constexpr void rebind() noexcept
	{
		for (auto o = head_; o; o = o->next)
			o->owner = this;
	}
	template<bool ReadOnly>
	class cursor
	{
		friend class vector;
		template<bool>
		friend class cursor;
		// A constant evaluator can materialize a returned cursor in a
		// temporary slot. Give its observer a stable address there. At runtime
		// the node lives in the iterator and never allocates.
		observer local_{};
		constexpr observer& state() noexcept
		{
			if consteval
			{
				if (local_.next)
					return *local_.next;
			}
			return local_;
		}
		constexpr const observer& state() const noexcept
		{
			if consteval
			{
				if (local_.next)
					return *local_.next;
			}
			return local_;
		}
		constexpr observer* link() noexcept
		{
			if consteval
			{
				if (!local_.next)
					local_.next = new observer(local_);
			}
			return &state();
		}
		constexpr void reset(const observer* o) noexcept
		{
			if (&state() == o)
				return;
			if (state().owner)
				state().owner->detach(&state());
			state().index = o->index;
			state().stale = o->stale;
			if (o->owner)
				o->owner->attach(link());
		}
		constexpr cursor(const vector* v, size_t i)
		{
			state().index = i;
			v->attach(link());
		}
		constexpr void check() const noexcept
		{
			if (state().stale || (state().owner && state().index > state().owner->size_))
				__builtin_trap();
		}
		template<bool Other>
		constexpr void compatible(const cursor<Other>& rhs) const noexcept
		{
			check();
			rhs.check();
			if (state().owner != rhs.state().owner)
				__builtin_trap();
		}

	public:
		using value_type = T;
		using difference_type = ptrdiff_t;
		using iterator_category = random_access_iterator_tag;
		using iterator_concept = contiguous_iterator_tag;
		using reference = conditional_t<ReadOnly, const T&, T&>;
		using pointer = conditional_t<ReadOnly, const T*, T*>;

		constexpr cursor() noexcept = default;
		constexpr cursor(const cursor& rhs) noexcept { reset(&rhs.state()); }
		template<bool Other>
			requires(ReadOnly && !Other)
		constexpr cursor(const cursor<Other>& rhs) noexcept
		{
			reset(&rhs.state());
		}
		constexpr cursor& operator=(const cursor& rhs) noexcept
		{
			reset(&rhs.state());
			return *this;
		}
		constexpr ~cursor()
		{
			if (state().owner)
				state().owner->detach(&state());
			if consteval
			{
				delete local_.next;
			}
		}
		constexpr pointer operator->() const noexcept
		{
			check();
			return state().owner && state().owner->data_ ? state().owner->data_ + state().index : nullptr;
		}
		constexpr reference operator*() const noexcept
		{
			check();
			if (!state().owner || state().index == state().owner->size_)
				__builtin_trap();
			return state().owner->data_[state().index];
		}
		constexpr reference operator[](difference_type offset) const { return *(*this + offset); }
		constexpr cursor& operator+=(difference_type offset) noexcept
		{
			check();
			size_t i;
			if (__builtin_add_overflow(state().index, offset, &i) || i > (state().owner ? state().owner->size_ : 0))
				__builtin_trap();
			state().index = i;
			return *this;
		}
		constexpr cursor& operator-=(difference_type offset) noexcept
		{
			if (offset == numeric_limits<difference_type>::min())
				__builtin_trap();
			return *this += -offset;
		}
		constexpr cursor& operator++() noexcept { return *this += 1; }
		constexpr cursor& operator--() noexcept { return *this -= 1; }
		constexpr cursor operator++(int) noexcept
		{
			auto old = *this;
			++*this;
			return old;
		}
		constexpr cursor operator--(int) noexcept
		{
			auto old = *this;
			--*this;
			return old;
		}
		constexpr cursor operator+(difference_type n) const noexcept
		{
			auto c = *this;
			c += n;
			return c;
		}
		constexpr cursor operator-(difference_type n) const noexcept
		{
			auto c = *this;
			c -= n;
			return c;
		}
		friend constexpr cursor operator+(difference_type n, const cursor& pos) noexcept { return pos + n; }
		template<bool Other>
		constexpr difference_type operator-(const cursor<Other>& rhs) const noexcept
		{
			compatible(rhs);
			return difference_type(state().index) - difference_type(rhs.state().index);
		}
		template<bool Other>
		constexpr bool operator==(const cursor<Other>& rhs) const noexcept
		{
			check();
			rhs.check();
			return state().owner == rhs.state().owner && state().index == rhs.state().index;
		}
		template<bool Other>
		constexpr auto operator<=>(const cursor<Other>& rhs) const noexcept
		{
			compatible(rhs);
			return state().index <=> rhs.state().index;
		}
	};

	constexpr void truncate(size_t n) noexcept
	{
		if (n < size_)
			invalidate(n);
		while (size_ > n)
			std::destroy_at(data_ + --size_);
	}
	constexpr void release() noexcept
	{
		invalidate(0);
		truncate(0);
		if (data_)
			Allocator().deallocate(data_, capacity_);
	}
	constexpr size_t growth(size_t more) const noexcept
	{
		if (more > max_size() - size_)
			__builtin_trap();
		return size_ + std::min(max_size() - size_, std::max(size_, more));
	}
	// The new elements are constructed before relocating old ones. An argument
	// may alias an element of this vector, e.g. v.emplace_back(v.front()).
	template<class Append>
	constexpr void replace(size_t capacity, size_t size, Append append)
	{
		auto* dest = capacity ? Allocator().allocate(capacity) : nullptr;
		for (size_t i = size_; i < size; ++i)
			append(dest + i);
		for (size_t i = 0; i < size_; ++i)
			std::construct_at(dest + i, std::move_if_noexcept(data_[i]));
		release();
		data_ = dest;
		capacity_ = capacity;
		size_ = size;
	}
	constexpr void replace(size_t capacity)
	{
		replace(capacity, size_, [](T*) {});
	}
	// Make the gap in place when there is room. Move backward so a live
	// element is never overwritten before its value has been transferred.
	// The caller must stabilize aliased arguments before that first move.
	template<class Fill>
	constexpr void insert_gap(size_t at, size_t count, Fill fill)
	{
		if (at > size_ || count > max_size() - size_)
			__builtin_trap();
		if (!count)
			return;
		if (count > capacity_ - size_)
		{
			auto capacity = growth(count);
			auto* dest = Allocator().allocate(capacity);
			// Construct the insertion before touching any of the old values.
			for (size_t j = 0; j < count; ++j)
				fill(dest + at + j);
			for (size_t i = 0; i < size_; ++i)
				std::construct_at(dest + (i < at ? i : i + count), std::move_if_noexcept(data_[i]));
			auto next = size_ + count;
			release();
			data_ = dest;
			capacity_ = capacity;
			size_ = next;
			return;
		}
		invalidate(at);
		for (size_t i = size_; i != at;)
		{
			--i;
			if (i + count >= size_)
				std::construct_at(data_ + i + count, std::move_if_noexcept(data_[i]));
			else
				data_[i + count] = std::move(data_[i]);
		}
		for (size_t i = 0; i < count; ++i)
		{
			if (at + i < size_)
				std::destroy_at(data_ + at + i);
			fill(data_ + at + i);
		}
		size_ += count;
	}

	template<input_iterator It, sentinel_for<It> End>
	static constexpr size_t range_length(It& first, End last)
		requires(forward_iterator<It> || sized_sentinel_for<End, It>)
	{
		if constexpr (sized_sentinel_for<End, It>)
			return static_cast<size_t>(last - first);
		else
			return static_cast<size_t>(std::ranges::distance(first, last));
	}

	template<input_iterator It, sentinel_for<It> End>
	constexpr void take(It first, End last)
	{
		if constexpr (forward_iterator<It> || sized_sentinel_for<End, It>)
			if (first != last)
				reserve(range_length(first, last));
		for (; first != last; ++first)
			emplace_back(*first);
	}

	template<input_iterator It, sentinel_for<It> End>
	constexpr void insert_sequence(size_t at, It first, End last)
	{
		if constexpr (forward_iterator<It> || sized_sentinel_for<End, It>)
		{
			if (first == last)
				return;
			auto n = range_length(first, last);
			insert_gap(at, n, [&](T* dest) {
				std::construct_at(dest, *first);
				++first;
			});
		}
		else
		{
			// Consume a single-pass, unsized source once. The destination
			// still moves its suffix just once.
			vector staged;
			staged.take(std::move(first), last);
			size_t i = 0;
			insert_gap(at, staged.size(),
					   [&](T* dest) { std::construct_at(dest, std::move_if_noexcept(staged[i++])); });
		}
	}

	template<class... Args>
	constexpr void change_size(size_t n, const Args&... args)
	{
		if (n <= size_)
			return truncate(n);
		if (n > capacity_)
			return replace(growth(n - size_), n, [&](T* slot) { std::construct_at(slot, args...); });
		invalidate(size_);
		while (size_ < n)
			std::construct_at(data_ + size_++, args...);
	}

public:
	using value_type = T;
	using size_type = size_t;
	using difference_type = ptrdiff_t;
	using allocator_type = Allocator;
	using reference = T&;
	using const_reference = const T&;
	using pointer = T*;
	using const_pointer = const T*;
	using iterator = cursor<false>;
	using const_iterator = cursor<true>;
	using reverse_iterator = std::reverse_iterator<iterator>;
	using const_reverse_iterator = std::reverse_iterator<const_iterator>;

	constexpr vector() noexcept = default;
	constexpr explicit vector(const Allocator&) noexcept {}
	constexpr explicit vector(size_t n, const Allocator& = Allocator()) { resize(n); }
	constexpr vector(size_t n, const T& v, const Allocator& = Allocator()) { resize(n, v); }
	template<input_iterator It>
	constexpr vector(It first, It last, const Allocator& = Allocator())
	{
		take(std::move(first), std::move(last));
	}
	template<ranges::input_range Range>
		requires convertible_to<ranges::range_reference_t<Range>, T>
	constexpr vector(from_range_t, Range&& values, const Allocator& = Allocator())
	{
		take(ranges::begin(values), ranges::end(values));
	}
	constexpr vector(initializer_list<T> init, const Allocator& a = Allocator()) : vector(init.begin(), init.end(), a)
	{}
	constexpr vector(const vector& other) : vector(other.begin(), other.end()) {}
	constexpr vector(vector&& other) noexcept { swap(other); }
	constexpr vector(const vector& other, const Allocator&) : vector(other) {}
	constexpr vector(vector&& other, const Allocator&) noexcept : vector(std::move(other)) {}
	constexpr ~vector() { release(); }
	constexpr vector& operator=(const vector& other)
	{
		if (this != &other)
			vector(other).swap(*this);
		return *this;
	}
	constexpr vector& operator=(vector&& other) noexcept
	{
		vector(std::move(other)).swap(*this);
		return *this;
	}
	constexpr vector& operator=(initializer_list<T> init)
	{
		vector(init).swap(*this);
		return *this;
	}
	constexpr void assign(size_t n, const T& value) { vector(n, value).swap(*this); }
	template<input_iterator It>
	constexpr void assign(It first, It last)
	{
		vector(std::move(first), std::move(last)).swap(*this);
	}
	constexpr void assign(initializer_list<T> init) { assign(init.begin(), init.end()); }
	template<ranges::input_range Range>
		requires convertible_to<ranges::range_reference_t<Range>, T>
	constexpr void assign_range(Range&& values)
	{
		vector(from_range, std::forward<Range>(values)).swap(*this);
	}
	constexpr allocator_type get_allocator() const noexcept { return {}; }
	constexpr void swap(vector& other) noexcept
	{
		std::swap(data_, other.data_);
		std::swap(size_, other.size_);
		std::swap(capacity_, other.capacity_);
		std::swap(head_, other.head_);
		rebind();
		other.rebind();
	}
	friend constexpr void swap(vector& lhs, vector& rhs) noexcept { lhs.swap(rhs); }
	constexpr bool empty() const noexcept { return !size_; }
	constexpr size_t size() const noexcept { return size_; }
	constexpr size_t capacity() const noexcept { return capacity_; }
	constexpr size_t max_size() const noexcept { return size_t(__PTRDIFF_MAX__) / sizeof(T); }
	constexpr void reserve(size_t n)
	{
		if (n > max_size())
			__builtin_trap();
		if (n > capacity_)
			replace(n);
	}
	constexpr void shrink_to_fit()
	{
		if (capacity_ != size_)
			replace(size_);
	}
	constexpr T* data() noexcept { return data_; }
	constexpr const T* data() const noexcept { return data_; }
	constexpr iterator begin() noexcept { return iterator(this, 0); }
	constexpr const_iterator begin() const noexcept { return const_iterator(this, 0); }
	constexpr iterator end() noexcept { return iterator(this, size_); }
	constexpr const_iterator end() const noexcept { return const_iterator(this, size_); }
	constexpr const_iterator cbegin() const noexcept { return begin(); }
	constexpr const_iterator cend() const noexcept { return end(); }
	constexpr reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
	constexpr const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
	constexpr reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
	constexpr const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
	constexpr const_reverse_iterator crbegin() const noexcept { return rbegin(); }
	constexpr const_reverse_iterator crend() const noexcept { return rend(); }
	constexpr T& operator[](size_t i)
	{
		if (i >= size_)
			__builtin_trap();
		return data_[i];
	}
	constexpr const T& operator[](size_t i) const
	{
		if (i >= size_)
			__builtin_trap();
		return data_[i];
	}
	constexpr T& at(size_t i) { return (*this)[i]; }
	constexpr const T& at(size_t i) const { return (*this)[i]; }
	constexpr T& front() { return (*this)[0]; }
	constexpr const T& front() const { return (*this)[0]; }
	constexpr T& back() { return (*this)[size_ - 1]; }
	constexpr const T& back() const { return (*this)[size_ - 1]; }
	template<class... Args>
	constexpr T& emplace_back(Args&&... args)
	{
		if (size_ == capacity_)
			replace(growth(1), size_ + 1, [&](T* slot) { std::construct_at(slot, std::forward<Args>(args)...); });
		else
		{
			std::construct_at(data_ + size_, std::forward<Args>(args)...);
			invalidate(size_);
			++size_;
		}
		return back();
	}
	constexpr void push_back(const T& item) { emplace_back(item); }
	constexpr void push_back(T&& item) { emplace_back(std::move(item)); }
	constexpr void pop_back()
	{
		if (empty())
			__builtin_trap();
		truncate(size_ - 1);
	}
	constexpr void clear() noexcept
	{
		invalidate(0);
		truncate(0);
	}
	constexpr void resize(size_t n) { change_size(n); }
	constexpr void resize(size_t n, const T& value) { change_size(n, value); }
	template<class... Args>
	constexpr iterator emplace(const_iterator pos, Args&&... args)
	{
		const auto at = size_t(pos - cbegin());
		if (at == size_)
			emplace_back(std::forward<Args>(args)...);
		else if (size_ == capacity_)
			insert_gap(at, 1, [&](T* dest) { std::construct_at(dest, std::forward<Args>(args)...); });
		else
		{
			T value(std::forward<Args>(args)...);
			insert_gap(at, 1, [&](T* dest) { std::construct_at(dest, std::move_if_noexcept(value)); });
		}
		return iterator(this, at);
	}
	constexpr iterator insert(const_iterator pos, const T& value) { return emplace(pos, value); }
	constexpr iterator insert(const_iterator pos, T&& value) { return emplace(pos, std::move(value)); }
	constexpr iterator insert(const_iterator pos, size_t n, const T& value)
	{
		const auto at = size_t(pos - cbegin());
		if (n)
		{
			T copy(value);
			insert_gap(at, n, [&](T* dest) { std::construct_at(dest, static_cast<const T&>(copy)); });
		}
		return iterator(this, at);
	}
	template<input_iterator It>
	constexpr iterator insert(const_iterator pos, It first, It last)
	{
		const auto at = size_t(pos - cbegin());
		insert_sequence(at, std::move(first), std::move(last));
		return iterator(this, at);
	}
	constexpr iterator insert(const_iterator pos, initializer_list<T> values)
	{
		return insert(pos, values.begin(), values.end());
	}
	template<ranges::input_range Range>
		requires convertible_to<ranges::range_reference_t<Range>, T>
	constexpr iterator insert_range(const_iterator pos, Range&& values)
	{
		const auto at = size_t(pos - cbegin());
		insert_sequence(at, ranges::begin(values), ranges::end(values));
		return iterator(this, at);
	}
	template<ranges::input_range Range>
		requires convertible_to<ranges::range_reference_t<Range>, T>
	constexpr void append_range(Range&& values)
	{
		insert_sequence(size_, ranges::begin(values), ranges::end(values));
	}
	constexpr iterator erase(const_iterator first, const_iterator last)
	{
		const auto index = size_t(first - begin());
		const auto removed = size_t(last - first);
		if (removed > size_ - index)
			__builtin_trap();
		if (removed)
		{
			invalidate(index);
			for (size_t i = index, j = index + removed; j < size_; ++i, ++j)
				data_[i] = std::move(data_[j]);
			truncate(size_ - removed);
		}
		return iterator(this, index);
	}
	constexpr iterator erase(const_iterator pos)
	{
		if (pos == end())
			__builtin_trap();
		return erase(pos, pos + 1);
	}
	friend constexpr bool operator==(const vector& a, const vector& b)
	{
		return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin());
	}
	friend constexpr auto operator<=>(const vector& a, const vector& b)
	{
		return std::lexicographical_compare_three_way(
			a.begin(), a.end(), b.begin(), b.end(), [](const T& x, const T& y) {
				if constexpr (three_way_comparable<T>)
					return x <=> y;
				else
					return x < y ? weak_ordering::less : y < x ? weak_ordering::greater : weak_ordering::equivalent;
			});
	}
};
template<input_iterator It, class Alloc = allocator<iter_value_t<It>>>
vector(It, It, Alloc = Alloc()) -> vector<iter_value_t<It>, Alloc>;
template<ranges::input_range Range, class Alloc = allocator<ranges::range_value_t<Range>>>
vector(from_range_t, Range&&, Alloc = Alloc()) -> vector<ranges::range_value_t<Range>, Alloc>;

template<class T, class A, class U = T>
constexpr size_t erase(vector<T, A>& values, const U& value)
{
	auto first = std::remove(values.begin(), values.end(), value);
	auto n = size_t(values.end() - first);
	values.erase(first, values.end());
	return n;
}
template<class T, class A, class Predicate>
constexpr size_t erase_if(vector<T, A>& values, Predicate pred)
{
	auto first = std::remove_if(values.begin(), values.end(), pred);
	auto n = size_t(values.end() - first);
	values.erase(first, values.end());
	return n;
}
}

#endif // CX_NATIVE_SELECTED_FINITE_VECTOR
