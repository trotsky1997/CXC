// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/mutex.hpp requires --runtime=freestanding"
#endif

#include <utility>
#include <exception>
#include <functional>
#include "freestanding.hpp"

namespace std::chrono { template<class Rep,class Period> struct duration; template<class Clock,class Duration> struct time_point; }

namespace std
{
class mutex
{
	// 0 unlocked, 1 uncontended, 2 one or more potential waiters.
	unsigned state_ = 0;

public:
	constexpr mutex() noexcept = default;
	mutex(const mutex&) = delete;
	mutex& operator=(const mutex&) = delete;
	bool try_lock() noexcept
	{
		unsigned idle = 0;
		return __atomic_compare_exchange_n(&state_, &idle, 1u, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED);
	}
	void lock()
	{
		if (try_lock())
			return;
		while (__atomic_exchange_n(&state_, 2u, __ATOMIC_ACQUIRE) != 0)
			cxcrt_wait32(&state_, 2u);
	}
	void unlock() noexcept
	{
		if (__atomic_exchange_n(&state_, 0u, __ATOMIC_RELEASE) == 2)
			cxcrt_wake32(&state_, false);
	}
};
struct defer_lock_t { explicit defer_lock_t() = default; };
struct try_to_lock_t { explicit try_to_lock_t() = default; };
struct adopt_lock_t { explicit adopt_lock_t() = default; };
inline constexpr defer_lock_t defer_lock{};
inline constexpr try_to_lock_t try_to_lock{};
inline constexpr adopt_lock_t adopt_lock{};

template<class M>
class lock_guard
{
	M& mutex_;

public:
	using mutex_type = M;
	explicit lock_guard(M& m) : mutex_(m) { m.lock(); }
	lock_guard(M& m, adopt_lock_t) noexcept : mutex_(m) {}
	lock_guard(const lock_guard&) = delete;
	lock_guard& operator=(const lock_guard&) = delete;
	~lock_guard() { mutex_.unlock(); }
};

template<class M>
class unique_lock
{
	M* mutex_ = nullptr;
	bool locked_ = false;

public:
	using mutex_type = M;
	constexpr unique_lock() noexcept = default;
	explicit unique_lock(M& m) : mutex_(&m) { lock(); }
	unique_lock(M& m, defer_lock_t) noexcept : mutex_(&m) {}
	unique_lock(M& m, try_to_lock_t) : mutex_(&m), locked_(m.try_lock()) {}
	unique_lock(M& m, adopt_lock_t) noexcept : mutex_(&m), locked_(true) {}
    template<class Rep,class Period>
    unique_lock(M& m,const chrono::duration<Rep,Period>& duration):mutex_(&m),locked_(m.try_lock_for(duration)){}
    template<class Clock,class Duration>
    unique_lock(M& m,const chrono::time_point<Clock,Duration>& end):mutex_(&m),locked_(m.try_lock_until(end)){} 
	unique_lock(const unique_lock&) = delete;
	unique_lock& operator=(const unique_lock&) = delete;
	unique_lock(unique_lock&& other) noexcept { swap(other); }
	unique_lock& operator=(unique_lock&& other) noexcept
	{
		unique_lock(std::move(other)).swap(*this);
		return *this;
	}
	~unique_lock() { if (locked_) mutex_->unlock(); }
	void lock()
	{
		if (!mutex_ || locked_)
			terminate();
		mutex_->lock();
		locked_ = true;
	}
	bool try_lock()
	{
		if (!mutex_ || locked_)
			terminate();
		return locked_ = mutex_->try_lock();
	}
    template<class Rep,class Period>
    bool try_lock_for(const chrono::duration<Rep,Period>& duration)
    {
        if(!mutex_ || locked_)terminate();
        return locked_=mutex_->try_lock_for(duration);
    }
    template<class Clock,class Duration>
    bool try_lock_until(const chrono::time_point<Clock,Duration>& end)
    {
        if(!mutex_ || locked_)terminate();
        return locked_=mutex_->try_lock_until(end);
    }
    void unlock()
    {
        if (!locked_)
			terminate();
		mutex_->unlock();
		locked_ = false;
	}
	void swap(unique_lock& other) noexcept
	{
		std::swap(mutex_, other.mutex_);
		std::swap(locked_, other.locked_);
	}
	M* release() noexcept { locked_ = false; return std::exchange(mutex_, nullptr); }
	M* mutex() const noexcept { return mutex_; }
	bool owns_lock() const noexcept { return locked_; }
	explicit operator bool() const noexcept { return locked_; }
};
template<class M> void swap(unique_lock<M>& a, unique_lock<M>& b) noexcept { a.swap(b); }

struct once_flag
{
	constexpr once_flag() noexcept = default;
	once_flag(const once_flag&) = delete;
	once_flag& operator=(const once_flag&) = delete;

private:
	unsigned state_ = 0;
	template<class F, class... A> friend void call_once(once_flag&, F&&, A&&...);
};

template<class F, class... A> void call_once(once_flag& flag, F&& fn, A&&... args)
{
	unsigned expected = 0;
	if (__atomic_compare_exchange_n(&flag.state_, &expected, 1u, false, __ATOMIC_ACQUIRE, __ATOMIC_ACQUIRE))
	{
		std::invoke(std::forward<F>(fn), std::forward<A>(args)...);
		__atomic_store_n(&flag.state_, 2u, __ATOMIC_RELEASE);
		cxcrt_wake32(&flag.state_, true);
	}
	else
	{
		while (__atomic_load_n(&flag.state_, __ATOMIC_ACQUIRE) != 2u)
			cxcrt_wait32(&flag.state_, 1u);
	}
}
}
