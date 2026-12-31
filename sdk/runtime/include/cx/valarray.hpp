// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/valarray.hpp is the freestanding implementation. Use <valarray> for hosted programs."
#endif

#include <cstddef>
#include <initializer_list>
#include <type_traits>
#include <utility>
#ifdef CX_NATIVE_SELECTED_VALARRAY
#include <cstdint>
#include <memory>
#endif

namespace std {

template<class T> class valarray;
template<class T> constexpr T* begin(valarray<T>&) noexcept;
template<class T> constexpr const T* begin(const valarray<T>&) noexcept;
template<class T> constexpr T* end(valarray<T>&) noexcept;
template<class T> constexpr const T* end(const valarray<T>&) noexcept;

#ifndef CX_NATIVE_SELECTED_VALARRAY
// A slice describes indices start + i * stride, for 0 <= i < size.
class slice
{
	size_t start_ = 0;
	size_t size_ = 0;
	size_t stride_ = 0;

public:
	constexpr slice() noexcept = default;
	constexpr slice(size_t start, size_t size, size_t stride) noexcept
		: start_(start), size_(size), stride_(stride) {}
	constexpr size_t start() const noexcept { return start_; }
	constexpr size_t size() const noexcept { return size_; }
	constexpr size_t stride() const noexcept { return stride_; }
};
#endif

// Arithmetic-only owned contiguous storage with real bool objects.
// The selected owner uses real typed allocation failure; the broader
// original no-exception profile traps invalid extent. Both check indexing.
// Only the broader branch has owning slice extraction and numerical
// operations. No slice assignment proxies or indirect selectors here.
template<class T>
class valarray
{
#ifdef CX_NATIVE_SELECTED_VALARRAY
    static_assert(cx::rt::is_same<T,bool>::value||cx::rt::is_same<T,int>::value||
                  cx::rt::is_same<T,unsigned int>::value||cx::rt::is_same<T,int64_t>::value||
                  cx::rt::is_same<T,uint64_t>::value||cx::rt::is_same<T,double>::value,
                  "selected valarray requires one of its actual unqualified scalar element types");
#else
	static_assert(is_arithmetic_v<T> && is_same_v<T, remove_cv_t<T>>,
	              "freestanding valarray requires an unqualified arithmetic type");
#endif
	T* data_ = nullptr;
	size_t size_ = 0;

	static constexpr T* allocate(size_t n)
	{
#ifdef CX_NATIVE_SELECTED_VALARRAY
        if(n>1048576||n>size_t(__PTRDIFF_MAX__)/sizeof(T))
            throw bad_array_new_length{};
#else
		if (n > size_t(__PTRDIFF_MAX__) / sizeof(T))
			__builtin_trap();
#endif
		return n ? new T[n]{} : nullptr;
	}
#ifndef CX_NATIVE_SELECTED_VALARRAY
	constexpr void require_size(const valarray& rhs) const noexcept
	{
		if (size_ != rhs.size_)
			__builtin_trap();
	}
	template<class Op>
	constexpr valarray& update(const valarray& rhs, Op op)
	{
		require_size(rhs);
		for (size_t i = 0; i < size_; ++i)
			data_[i] = op(data_[i], rhs.data_[i]);
		return *this;
	}
	template<class Op>
	constexpr valarray& update(T rhs, Op op)
	{
		for (size_t i = 0; i < size_; ++i)
			data_[i] = op(data_[i], rhs);
		return *this;
	}
	template<class R, class Op>
	constexpr valarray<R> combine(const valarray& rhs, Op op) const
	{
		require_size(rhs);
		valarray<R> result(size_);
		for (size_t i = 0; i < size_; ++i)
			result[i] = op(data_[i], rhs.data_[i]);
		return result;
	}
	template<class R, class Op>
	constexpr valarray<R> combine(T rhs, Op op) const
	{
		valarray<R> result(size_);
		for (size_t i = 0; i < size_; ++i)
			result[i] = op(data_[i], rhs);
		return result;
	}
	template<class R, class Op>
	static constexpr valarray<R> combine_left(T lhs, const valarray& rhs, Op op)
	{
		valarray<R> result(rhs.size_);
		for (size_t i = 0; i < rhs.size_; ++i)
			result[i] = op(lhs, rhs.data_[i]);
		return result;
	}
	static constexpr size_t magnitude(int n) noexcept
	{
		return n < 0 ? size_t(-(n + 1)) + 1 : size_t(n);
	}
#endif
    template<class U> friend constexpr U* begin(valarray<U>&) noexcept;
    template<class U> friend constexpr const U* begin(const valarray<U>&) noexcept;
    template<class U> friend constexpr U* end(valarray<U>&) noexcept;
    template<class U> friend constexpr const U* end(const valarray<U>&) noexcept;

public:
	using value_type = T;

	constexpr valarray() noexcept = default;
	explicit constexpr valarray(size_t n) : data_(allocate(n)), size_(n) {}
	constexpr valarray(const T& value, size_t n) : valarray(n)
	{
		for (size_t i = 0; i < n; ++i)
			data_[i] = value;
	}
	constexpr valarray(const T* values, size_t n) : valarray(n)
	{
		if (n && !values)
			__builtin_trap();
		for (size_t i = 0; i < n; ++i)
			data_[i] = values[i];
	}
	constexpr valarray(initializer_list<T> values) : valarray(values.begin(), values.size()) {}
	constexpr valarray(const valarray& other) : valarray(other.data_, other.size_) {}
	constexpr valarray(valarray&& other) noexcept
		: data_(other.data_), size_(other.size_) {other.data_=nullptr;other.size_=0;}
	constexpr ~valarray() { delete[] data_; }

	constexpr valarray& operator=(const valarray& rhs)
	{
		if (this != &rhs)
		{
			if (size_ == rhs.size_)
			{
				for (size_t i = 0; i < size_; ++i)
					data_[i] = rhs.data_[i];
			}
			else
			{
				valarray copy(rhs);
				swap(copy);
			}
		}
		return *this;
	}
	constexpr valarray& operator=(valarray&& rhs) noexcept
	{
		if (this != &rhs)
		{
			valarray moved(std::move(rhs));
			swap(moved);
		}
		return *this;
	}
	constexpr valarray& operator=(const T& value)
	{
		for (size_t i = 0; i < size_; ++i)
			data_[i] = value;
		return *this;
	}
	constexpr valarray& operator=(initializer_list<T> values)
	{
		return *this = valarray(values);
	}
	constexpr void swap(valarray& other) noexcept
	{
        T* previous=data_;size_t count=size_;
        data_=other.data_;size_=other.size_;
        other.data_=previous;other.size_=count;
	}
	friend constexpr void swap(valarray& a, valarray& b) noexcept { a.swap(b); }

	constexpr size_t size() const noexcept { return size_; }
	constexpr T& operator[](size_t i) noexcept
	{
		if (i >= size_)
			__builtin_trap();
		return data_[i];
	}
#ifdef CX_NATIVE_SELECTED_VALARRAY
    constexpr const T& operator[](size_t i) const noexcept
#else
	constexpr T operator[](size_t i) const noexcept
#endif
	{
		if (i >= size_)
			__builtin_trap();
		return data_[i];
	}
#ifndef CX_NATIVE_SELECTED_VALARRAY
	// Owning extraction. An empty slice reads no indices. A nonempty slice
	// must have every selected index within the source. Zero stride repeats
	// the element at start. Modifying the result never modifies the source.
	constexpr valarray operator[](slice s) const
	{
		if (s.size() && (s.start() >= size_ ||
		    (s.stride() && s.size() - 1 > (size_ - 1 - s.start()) / s.stride())))
			__builtin_trap();
		valarray result(s.size());
		for (size_t i = 0; i < s.size(); ++i)
			result[i] = data_[s.start() + i * s.stride()];
		return result;
	}

	constexpr T sum() const
	{
		T result{};
		for (size_t i = 0; i < size_; ++i)
			result = static_cast<T>(result + data_[i]);
		return result;
	}
	// min and max require a nonempty array.
	constexpr T min() const
	{
		if (!size_)
			__builtin_trap();
		T result = data_[0];
		for (size_t i = 1; i < size_; ++i)
			if (data_[i] < result)
				result = data_[i];
		return result;
	}
	constexpr T max() const
	{
		if (!size_)
			__builtin_trap();
		T result = data_[0];
		for (size_t i = 1; i < size_; ++i)
			if (result < data_[i])
				result = data_[i];
		return result;
	}
#endif
	// Standard valarray resize replaces all elements with the supplied value.
	constexpr void resize(size_t n, T value = T())
	{
#ifdef CX_NATIVE_SELECTED_VALARRAY
        // Scalar assignment is nonthrowing. Same extent still resets
        // every value, but needs no replacement allocation.
        if(n==size_){for(size_t i=0;i<size_;++i)data_[i]=value;return;}
#endif
		valarray replacement(value, n);
		swap(replacement);
	}
#ifndef CX_NATIVE_SELECTED_VALARRAY
	constexpr valarray shift(int n) const
	{
		valarray result(size_);
		size_t count = magnitude(n);
		if (count >= size_)
			return result;
		if (n >= 0)
			for (size_t i = 0; i < size_ - count; ++i)
				result[i] = data_[i + count];
		else
			for (size_t i = count; i < size_; ++i)
				result[i] = data_[i - count];
		return result;
	}
	constexpr valarray cshift(int n) const
	{
		valarray result(size_);
		if (!size_)
			return result;
		size_t count = magnitude(n) % size_;
		size_t j = n < 0 && count ? size_ - count : count;
		for (size_t i = 0; i < size_; ++i)
		{
			result[i] = data_[j];
			if (++j == size_)
				j = 0;
		}
		return result;
	}
	constexpr valarray apply(T (*fn)(T)) const
	{
		if (!fn)
			__builtin_trap();
		valarray result(size_);
		for (size_t i = 0; i < size_; ++i)
			result[i] = fn(data_[i]);
		return result;
	}
	constexpr valarray apply(T (*fn)(const T&)) const
	{
		if (!fn)
			__builtin_trap();
		valarray result(size_);
		for (size_t i = 0; i < size_; ++i)
			result[i] = fn(data_[i]);
		return result;
	}

	constexpr valarray operator+() const { return *this; }
	constexpr valarray operator-() const
	{
		valarray result(size_);
		for (size_t i = 0; i < size_; ++i)
			result[i] = static_cast<T>(-data_[i]);
		return result;
	}
	constexpr valarray operator~() const requires is_integral_v<T>
	{
		valarray result(size_);
		for (size_t i = 0; i < size_; ++i)
			result[i] = static_cast<T>(~data_[i]);
		return result;
	}
	constexpr valarray<bool> operator!() const
	{
		valarray<bool> result(size_);
		for (size_t i = 0; i < size_; ++i)
			result[i] = !data_[i];
		return result;
	}

	// Binary operations require equal array sizes. Scalar operands are
	// converted to T. Integral-only operations are constrained to integers.
#define CX_VALARRAY_BINARY(OP, CONDITION) \
	constexpr valarray& operator OP##=(const valarray& rhs) CONDITION \
	{ return update(rhs, [](T a, T b) { return static_cast<T>(a OP b); }); } \
	constexpr valarray& operator OP##=(T rhs) CONDITION \
	{ return update(rhs, [](T a, T b) { return static_cast<T>(a OP b); }); } \
	friend constexpr valarray operator OP(const valarray& a, const valarray& b) CONDITION \
	{ return a.template combine<T>(b, [](T x, T y) { return static_cast<T>(x OP y); }); } \
	friend constexpr valarray operator OP(const valarray& a, T b) CONDITION \
	{ return a.template combine<T>(b, [](T x, T y) { return static_cast<T>(x OP y); }); } \
	friend constexpr valarray operator OP(T a, const valarray& b) CONDITION \
	{ return combine_left<T>(a, b, [](T x, T y) { return static_cast<T>(x OP y); }); }

	CX_VALARRAY_BINARY(+, )
	CX_VALARRAY_BINARY(-, )
	CX_VALARRAY_BINARY(*, )
	CX_VALARRAY_BINARY(/, )
	CX_VALARRAY_BINARY(%, requires is_integral_v<T>)
	CX_VALARRAY_BINARY(^, requires is_integral_v<T>)
	CX_VALARRAY_BINARY(&, requires is_integral_v<T>)
	CX_VALARRAY_BINARY(|, requires is_integral_v<T>)
	CX_VALARRAY_BINARY(<<, requires is_integral_v<T>)
	CX_VALARRAY_BINARY(>>, requires is_integral_v<T>)
#undef CX_VALARRAY_BINARY

#define CX_VALARRAY_COMPARE(OP) \
	friend constexpr valarray<bool> operator OP(const valarray& a, const valarray& b) \
	{ return a.template combine<bool>(b, [](T x, T y) { return x OP y; }); } \
	friend constexpr valarray<bool> operator OP(const valarray& a, T b) \
	{ return a.template combine<bool>(b, [](T x, T y) { return x OP y; }); } \
	friend constexpr valarray<bool> operator OP(T a, const valarray& b) \
	{ return combine_left<bool>(a, b, [](T x, T y) { return x OP y; }); }

	CX_VALARRAY_COMPARE(==)
	CX_VALARRAY_COMPARE(!=)
	CX_VALARRAY_COMPARE(<)
	CX_VALARRAY_COMPARE(<=)
	CX_VALARRAY_COMPARE(>)
	CX_VALARRAY_COMPARE(>=)
	CX_VALARRAY_COMPARE(&&)
	CX_VALARRAY_COMPARE(||)
#undef CX_VALARRAY_COMPARE
#endif
};

// Standard free contiguous range access. Empty storage is null;
// do not perform even zero pointer arithmetic on null.
template<class T> constexpr T* begin(valarray<T>& a) noexcept{return a.data_;}
template<class T> constexpr const T* begin(const valarray<T>& a) noexcept{return a.data_;}
template<class T> constexpr T* end(valarray<T>& a) noexcept{return a.size_?a.data_+a.size_:a.data_;}
template<class T> constexpr const T* end(const valarray<T>& a) noexcept{return a.size_?a.data_+a.size_:a.data_;}

} // namespace std
