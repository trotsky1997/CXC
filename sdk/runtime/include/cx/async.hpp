// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace cx::async::impl
{
// A fixed-size executor. Closing stops submissions and drains accepted work.
// Keep the pool on its owning thread. A task must not destroy its own pool.
class pool
{
	std::mutex mutex_;
	std::condition_variable ready_;
	std::deque<std::function<void()>> work_;
	bool closing_ = false;
	std::vector<std::jthread> workers_;

	void worker()
	{
		for (;;)
		{
			std::function<void()> fn;
			{
				std::unique_lock lock(mutex_);
				ready_.wait(lock, [&]{ return closing_ || !work_.empty(); });
				if (work_.empty())
					return;
				fn = std::move(work_.front());
				work_.pop_front();
			}
			fn();
		}
	}

public:
	explicit pool(std::size_t count = std::thread::hardware_concurrency())
	{
		if (!count)
			count = 1;
		workers_.reserve(count);
		try
		{
			for (std::size_t i = 0; i < count; ++i)
				workers_.emplace_back([this]{ worker(); });
		}
		catch (...)
		{
			close();
			throw;
		}
	}

	pool(const pool&) = delete;
	pool& operator=(const pool&) = delete;
	~pool() { close(); }

	std::size_t concurrency() const noexcept { return workers_.size(); }

	void close()
	{
		{
			std::lock_guard lock(mutex_);
			closing_ = true;
		}
		ready_.notify_all();
	}

	template<class F>
	auto submit(F&& fn) -> std::future<std::invoke_result_t<std::decay_t<F>&>>
	{
		using result = std::invoke_result_t<std::decay_t<F>&>;
		auto task = std::make_shared<std::packaged_task<result()>>(std::forward<F>(fn));
		auto promise = task->get_future();
		{
			std::lock_guard lock(mutex_);
			if (closing_)
				throw std::logic_error("submission after pool.close()");
			work_.emplace_back([task = std::move(task)]{ (*task)(); });
		}
		ready_.notify_one();
		return promise;
	}
};
}

#ifndef CX_DETAIL_BUILD_MODULE
namespace cx::async
{
	using impl::pool;
}
#endif
