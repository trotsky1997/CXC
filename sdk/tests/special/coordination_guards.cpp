// SPDX-License-Identifier: Apache-2.0
// CXC freestanding hardening for bad counts and invalid token ownership.
#include <barrier>
#include <latch>
#include <utility>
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
	if (argc != 2)
		return 1;
	std::set_terminate(rejected);
	std::latch ready(1);
	std::barrier<> here(1), other(1);
	switch (argv[1][0])
	{
	case 'n': static_cast<void>(std::latch(-1)); break;
	case 'l': static_cast<void>(std::latch(std::latch::max() + 1)); break;
	case 'u': ready.count_down(-1); break;
	case 'o': ready.count_down(2); break;
	case 'b': static_cast<void>(std::barrier<>(-1)); break;
	case 'z': static_cast<void>(here.arrive(0)); break;
	case 's': static_cast<void>(here.arrive(2)); break;
	case 'd': here.arrive_and_drop(); here.arrive_and_drop(); break;
	case 'f': other.wait(here.arrive()); break;
	case 'm':
	{
		auto first = here.arrive();
		auto second = std::move(first);
		here.wait(std::move(first));
		here.wait(std::move(second));
		break;
	}
	case 'r':
	{
		auto first = here.arrive();
		here.wait(std::move(first));
		here.wait(std::move(first));
		break;
	}
	}
	return 2;
}
