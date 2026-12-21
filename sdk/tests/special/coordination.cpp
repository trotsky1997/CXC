// SPDX-License-Identifier: Apache-2.0
#ifdef AS_MODULE
import std;
#else
#include <barrier>
#include <latch>
#include <thread>
#include <utility>
#ifndef CX_HOSTED_REFERENCE
static_assert(__cpp_lib_latch >= 201907L && __cpp_lib_barrier >= 202302L);
#endif
#endif

namespace
{
constexpr int lanes = 4;
constinit std::latch open(0);
#ifndef CX_HOSTED_REFERENCE
constinit std::barrier<> idle(0);
#endif

bool countdown()
{
	open.count_down(0);
	open.arrive_and_wait(0);
	std::latch wide(std::latch::max());
	wide.count_down(std::latch::max() - 1);
	if (wide.try_wait())
		return false;
	wide.arrive_and_wait();

	std::latch entered(lanes + 2), start(1), published(lanes);
	int values[lanes]{}, sums[2]{};
	std::thread workers[lanes + 2];
	for (int lane = 0; lane < lanes; ++lane)
		workers[lane] = std::thread([&, lane] {
			entered.count_down();
			start.wait();
			values[lane] = lane + 1;
			published.count_down();
		});
	for (int i = 0; i < 2; ++i)
		workers[lanes + i] = std::thread([&, i] {
			entered.count_down();
			published.arrive_and_wait(0);
			for (int value : values)
				sums[i] += value;
		});
	entered.wait();
	const bool blocked = !published.try_wait();
	start.count_down();
	published.wait();
	for (auto& worker : workers)
		worker.join();
	return blocked && sums[0] == 10 && sums[1] == 10 && published.try_wait();
}

bool phases()
{
	// The completion reads all ordinary stores made before arrival. Each
	// participant reads its result before arriving at the following phase.
	constexpr int rounds = 640;
	int values[lanes]{}, errors[lanes]{};
	int completed = 0, result = 0;
	std::barrier step(lanes, [&]() noexcept {
		result = 0;
		for (int value : values)
			result += value;
		++completed;
	});
	std::thread workers[lanes];
	for (int lane = 0; lane < lanes; ++lane)
		workers[lane] = std::thread([&, lane] {
			for (int round = 0; round < rounds; ++round)
			{
				values[lane] = 10 * round + lane;
				if (lane % 2)
					step.arrive_and_wait();
				else
				{
					auto ticket = step.arrive();
					if (!(round % 17))
						std::this_thread::yield();
					step.wait(std::move(ticket));
				}
				if (result != 40 * round + 6 || completed != round + 1)
					++errors[lane];
			}
		});
	for (auto& worker : workers)
		worker.join();
	for (int error : errors)
		if (error)
			return false;
	return completed == rounds;
}

struct Complete
{
	int& visits;
	explicit Complete(int& count) : visits(count) {}
	Complete(const Complete&) = delete;
	Complete(Complete&&) noexcept = default;
	void operator()() & noexcept { ++visits; }
};

bool drops()
{
	int count = 0;
	std::barrier stage(4, Complete(count));
	// Two drops reduce the next phase to two, regardless of their order.
	std::thread a([&] { stage.arrive_and_drop(); });
	std::thread b([&] { stage.arrive_and_drop(); });
	stage.wait(stage.arrive(2));
	a.join();
	b.join();
	if (count != 1)
		return false;
	auto token = stage.arrive();
	auto last = stage.arrive();
	auto moved = std::move(token);
	token = std::move(last);
	stage.wait(std::move(moved));
	stage.wait(std::move(token));
	if (count != 2)
		return false;
	stage.arrive_and_drop();
	stage.arrive_and_wait();
	stage.arrive_and_wait();
	stage.arrive_and_drop();
	// CXC runs completion on the last arrival even without a call to wait.
	return count == 5;
}
}

int main()
{
	if (!countdown())
		return 1;
	if (!phases())
		return 2;
	if (!drops())
		return 3;
	return 0;
}
