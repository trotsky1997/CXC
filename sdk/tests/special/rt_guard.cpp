// SPDX-License-Identifier: Apache-2.0
#include <atomic>
#include <thread>

using guard = unsigned long long;
extern "C" int trial_guard_acquire(guard*);
extern "C" void trial_guard_release(guard*);
extern "C" void trial_guard_abort(guard*);

int main()
{
	guard g{};
	if (!trial_guard_acquire(&g))
		return 1;
	trial_guard_abort(&g);
	std::atomic<int> acquired{}, seen{};
	int payload = 0;
	std::thread workers[12];
	for (auto& t : workers)
		t = std::thread([&] {
			if (trial_guard_acquire(&g))
			{
				++acquired;
				payload = 1234;
				trial_guard_release(&g);
			}
			if (payload == 1234)
				++seen;
		});
	for (auto& t : workers)
		t.join();
	return acquired == 1 && seen == 12 && g == 1 ? 0 : 2;
}
