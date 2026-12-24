// SPDX-License-Identifier: Apache-2.0
#pragma once

// This header can be used without any system or standard library headers.
extern "C" bool cxcrt_write(int, const char*, __SIZE_TYPE__) noexcept;
extern "C" void* cxcrt_allocate(__SIZE_TYPE__, __SIZE_TYPE__) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;
extern "C" void cxcrt_wait32(const unsigned*, unsigned) noexcept;
extern "C" void cxcrt_wake32(const unsigned*, bool) noexcept;
extern "C" __SIZE_TYPE__ cxcunwind_capture(void**, __SIZE_TYPE__, __SIZE_TYPE__) noexcept;
extern "C" unsigned cxcrt_thread_id() noexcept;
extern "C" unsigned cxcrt_worker_id(const void*) noexcept;
extern "C" bool cxcrt_detach(void*) noexcept;
extern "C" unsigned cxcrt_hardware_concurrency() noexcept;
extern "C" void cxcrt_thread_yield() noexcept;
extern "C" void* cxcrt_launch(void (*)(void*), void*, __SIZE_TYPE__) noexcept;
extern "C" bool cxcrt_join(void*) noexcept;
// Non-consuming absolute monotonic wait: complete=1, timeout=0, error=-1.
extern "C" int cxcrt_worker_wait_until(void*, unsigned long long) noexcept;
extern "C" [[noreturn]] void cxcrt_exit(int) noexcept;

namespace cx::rt
{
using size_t = __SIZE_TYPE__;

template<class T>
class span
{
	T* ptr_;
	size_t count_;

public:
	constexpr span() : ptr_(nullptr), count_(0) {}
	template<size_t N>
	constexpr span(T (&a)[N]) : ptr_(a), count_(N) {}
	constexpr span(T* p, size_t n) : ptr_(p), count_(n)
	{
		if ((!p && n) || n > __PTRDIFF_MAX__ / sizeof(T))
			__builtin_trap();
	}
	constexpr size_t size() const noexcept { return count_; }
	constexpr T* data() const noexcept { return ptr_; }
	constexpr T* begin() const noexcept { return ptr_; }
	constexpr T* end() const noexcept { return count_ ? ptr_ + count_ : ptr_; }
	constexpr T* get(size_t index) const noexcept { return index < count_ ? ptr_ + index : nullptr; }
	constexpr T& operator[](size_t index) const
	{
		if (index >= count_)
			__builtin_trap();
		return ptr_[index];
	}
	constexpr span subspan(size_t start, size_t n) const
	{
		if (start > count_ || n > count_ - start)
			__builtin_trap();
		return {start ? ptr_ + start : ptr_, n};
	}
};
template<class T, size_t N> span(T (&)[N]) -> span<T>;

// Non-copyable byte storage with fallible allocation and no exceptions.
class buffer
{
	void* p_;
	size_t n_;

public:
	explicit buffer(size_t n, size_t alignment = alignof(void*)) noexcept
	    : p_(cxcrt_allocate(n, alignment)), n_(p_ ? n : 0) {}
	buffer(const buffer&) = delete;
	buffer& operator=(const buffer&) = delete;
	buffer(buffer&& other) noexcept : p_(other.p_), n_(other.n_)
	{
		other.p_ = nullptr;
		other.n_ = 0;
	}
	buffer& operator=(buffer&& other) noexcept
	{
		if (&other != this)
		{
			cxcrt_deallocate(p_);
			p_ = other.p_;
			n_ = other.n_;
			other.p_ = nullptr;
			other.n_ = 0;
		}
		return *this;
	}
	~buffer() { cxcrt_deallocate(p_); }
	explicit operator bool() const noexcept { return p_ != nullptr; }
	span<unsigned char> bytes() const noexcept { return {static_cast<unsigned char*>(p_), n_}; }
};

constexpr size_t length(const char* s)
{
	size_t n = 0;
	while (s[n])
		++n;
	return n;
}

inline bool write(span<const char> s, int fd = 1) noexcept
{
	return cxcrt_write(fd, s.data(), s.size());
}

inline bool print(const char* s, int fd = 1) noexcept
{
	return write({s, length(s)}, fd);
}

inline bool println(const char* s, int fd = 1) noexcept
{
	return print(s, fd) && write({"\n", 1}, fd);
}

template<class T> constexpr bool checked_add(T a, T b, T& result) noexcept
{
	return !__builtin_add_overflow(a, b, &result);
}

template<class T> constexpr bool checked_sub(T a, T b, T& result) noexcept
{
	return !__builtin_sub_overflow(a, b, &result);
}

template<class T> constexpr bool checked_mul(T a, T b, T& result) noexcept
{
	return !__builtin_mul_overflow(a, b, &result);
}
}
