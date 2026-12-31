// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/mutex.hpp requires --runtime=freestanding"
#endif

#include <utility>
#ifdef CX_NATIVE_SELECTED_MUTEX
#include <functional>
#include <system_error>
// The selected stdio sync member owns the two real Linux futex leaves.
extern "C" void cxcrt_wait32(const unsigned*, unsigned) noexcept;
extern "C" void cxcrt_wake32(const unsigned*, bool) noexcept;
#else
#include <exception>
#include <functional>
#include "freestanding.hpp"
#endif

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

#ifdef CX_NATIVE_SELECTED_MUTEX
// The selected form takes one mutex. Multiple-lock acquisition requires
// an independent deadlock-avoidance implementation.
template<class M>
class scoped_lock
{
	lock_guard<M> held_;
public:
	using mutex_type = M;
	explicit scoped_lock(M& m) : held_(m) {}
	scoped_lock(adopt_lock_t, M& m) : held_(m, adopt_lock) {}
	scoped_lock(const scoped_lock&) = delete;
	scoped_lock& operator=(const scoped_lock&) = delete;
};
#endif

template<class M>
class unique_lock
{
	M* mutex_ = nullptr;
	bool locked_ = false;
	void check_lock() const
	{
#ifdef CX_NATIVE_SELECTED_MUTEX
		if (!mutex_) throw system_error(CX_EPERM, generic_category());
		if (locked_) throw system_error(CX_EDEADLK, generic_category());
#else
		if (!mutex_ || locked_) terminate();
#endif
	}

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
		check_lock();
		mutex_->lock();
		locked_ = true;
	}
	bool try_lock()
	{
		check_lock();
		return locked_ = mutex_->try_lock();
	}
    template<class Rep,class Period>
    bool try_lock_for(const chrono::duration<Rep,Period>& duration)
    {
        check_lock();
        return locked_=mutex_->try_lock_for(duration);
    }
    template<class Clock,class Duration>
    bool try_lock_until(const chrono::time_point<Clock,Duration>& end)
    {
        check_lock();
        return locked_=mutex_->try_lock_until(end);
    }
    void unlock()
    {
#ifdef CX_NATIVE_SELECTED_MUTEX
		if (!locked_) throw system_error(CX_EPERM, generic_category());
#else
		if (!locked_) terminate();
#endif
		mutex_->unlock();
		locked_ = false;
	}
	void swap(unique_lock& other) noexcept
	{
		std::swap(mutex_, other.mutex_);
		std::swap(locked_, other.locked_);
	}
	M* release() noexcept { M* old = mutex_; locked_ = false; mutex_ = nullptr; return old; }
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
    // State 0 is idle, 1 is an active call and 2 is a normal return.
    // An exceptional active call synchronizes with its successor too.
    for(;;) {
        unsigned expected=0;
        if(__atomic_compare_exchange_n(&flag.state_,&expected,1u,false,__ATOMIC_ACQUIRE,__ATOMIC_ACQUIRE))
            break;
        if(expected==2u)return;
        cxcrt_wait32(&flag.state_,1u);
    }
#if defined(__cpp_exceptions)
    try {
#endif
        std::invoke(std::forward<F>(fn),std::forward<A>(args)...);
#if defined(__cpp_exceptions)
    } catch(...) {
        __atomic_store_n(&flag.state_,0u,__ATOMIC_RELEASE);
        cxcrt_wake32(&flag.state_,true);
        throw;
    }
#endif
    __atomic_store_n(&flag.state_,2u,__ATOMIC_RELEASE);
    cxcrt_wake32(&flag.state_,true);
}
}
