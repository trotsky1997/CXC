// SPDX-License-Identifier: Apache-2.0
// CX freestanding hardening. These calls deliberately violate lock
// preconditions and must terminate before attempting an OS wait.
#include <condition_variable>
#include <thread>
#include <cx/freestanding.hpp>

namespace
{
[[noreturn]] void rejected()
{
	cx::rt::println("rejected");
	cxcrt_exit(0);
}
}

int main(int argc, char** argv)
{
	std::condition_variable changed;
	if (argc != 2)
		return 1;
	if (argv[1][0] == 'm')
	{
		std::mutex first, second;
		std::condition_variable enrolled;
		bool ready = false;
		std::unique_lock controller(first);
		std::thread waiter([&] {
			std::unique_lock held(first);
			ready = true;
			enrolled.notify_one();
			changed.wait(held);
		});
		enrolled.wait(controller, [&] { return ready; });
		std::unique_lock other(second);
		std::set_terminate(rejected);
		changed.wait(other);
		cxcrt_exit(2);
	}
	std::unique_lock<std::mutex> empty;
	std::set_terminate(rejected);
	if (argv[1][0] == 'w')
		changed.wait(empty);
	else if (argv[1][0] == 't')
		changed.wait_for(empty, std::chrono::seconds(0), [] { return true; });
	else if (argv[1][0] == 'e')
		std::notify_all_at_thread_exit(changed, std::move(empty));
	return 3;
}
