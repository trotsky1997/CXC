// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/thread.hpp requires --runtime=freestanding"
#endif

#include <compare>
#include <exception>
#include <functional>
#include <tuple>
#include <type_traits>
#include <utility>
#include "freestanding.hpp"

namespace std
{
// The standalone runtime has no exception transport. Errors for which the
// hosted API throws system_error call terminate here. The C API is fallible.
class thread
{
public:
	class id
	{
		unsigned value_ = 0;
		constexpr explicit id(unsigned value) noexcept : value_(value) {}
		friend class thread;
		friend struct hash<id>;

	public:
		constexpr id() noexcept = default;
		friend constexpr auto operator<=>(id, id) noexcept = default;
	};

	using native_handle_type = void*;
	constexpr thread() noexcept = default;
	thread(const thread&) = delete;
	thread& operator=(const thread&) = delete;
	thread(thread&& other) noexcept : handle_(exchange(other.handle_, nullptr)) {}
	thread& operator=(thread&& other) noexcept
	{
		if (joinable())
			terminate();
		handle_ = exchange(other.handle_, nullptr);
		return *this;
	}
	~thread() { if (joinable()) terminate(); }

	template<class F, class... A>
		requires (!is_same_v<remove_cvref_t<F>, thread>)
	explicit thread(F&& fn, A&&... args)
	{
		using State = tuple<decay_t<F>, decay_t<A>...>;
		static_assert(is_invocable_v<decay_t<F>, decay_t<A>...>);
		auto* state = new State(std::forward<F>(fn), std::forward<A>(args)...);
		handle_ = cxcrt_launch(+[](void* ptr) {
			auto* call = static_cast<State*>(ptr);
			std::apply([](auto&& f, auto&&... values) {
				std::invoke(std::move(f), std::move(values)...);
			}, std::move(*call));
			delete call;
		}, state, 0);
		if (!handle_)
		{
			delete state;
			terminate();
		}
	}

	void swap(thread& other) noexcept { std::swap(handle_, other.handle_); }
	bool joinable() const noexcept { return handle_ != nullptr; }
	void join()
	{
		if (!cxcrt_join(handle_))
			terminate();
		handle_ = nullptr;
	}
	void detach()
	{
		if (!cxcrt_detach(handle_))
			terminate();
		handle_ = nullptr;
	}
	id get_id() const noexcept { return id(cxcrt_worker_id(handle_)); }
	native_handle_type native_handle() { return handle_; }
	static unsigned hardware_concurrency() noexcept { return cxcrt_hardware_concurrency(); }
	static id __current() noexcept { return id(cxcrt_thread_id()); }

private:
	native_handle_type handle_ = nullptr;
};
inline void swap(thread& a, thread& b) noexcept { a.swap(b); }
template<> struct hash<thread::id>
{
	size_t operator()(thread::id value) const noexcept { return value.value_; }
};
namespace this_thread
{
inline thread::id get_id() noexcept { return thread::__current(); }
inline void yield() noexcept { cxcrt_thread_yield(); }
}
}

#include "jthread.hpp"
