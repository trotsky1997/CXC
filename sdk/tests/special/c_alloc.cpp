// SPDX-License-Identifier: Apache-2.0
#include <cstdlib>
#include <cx/freestanding.hpp>

namespace
{
void put(const char c) { cxcrt_write(1, &c, 1); }
struct Local { ~Local() { put('T'); } };
struct Global { ~Global() { put('G'); } } global;
void first() { put('A'); }
void second() { put('B'); }
void quick() { put('Q'); }
void renew() { put('R'); std::at_quick_exit(quick); }
}

int main(int argc, char** argv)
{
	thread_local Local thread;
	(void)&thread;
	if (std::at_quick_exit(first) || std::at_quick_exit(renew) || std::atexit(second))
		return 1;
	if (argc == 2)
	{
		if (argv[1][0] == 'q')
			std::quick_exit(0);
		if (argv[1][0] == 'n')
			std::exit(0);
		std::_Exit(0);
	}
	volatile __SIZE_TYPE__ limit = __SIZE_MAX__;
	if (std::calloc(limit, 2))
		return 2;
	auto p = static_cast<unsigned char*>(std::calloc(511, 2));
	if (!p || reinterpret_cast<__UINTPTR_TYPE__>(p) % alignof(long double))
		return 3;
	for (int i = 0; i != 1022; ++i)
	{
		if (p[i])
			return 4;
		p[i] = static_cast<unsigned char>(i);
	}
	if (std::realloc(p, limit))
		return 5;
	p = static_cast<unsigned char*>(std::realloc(p, 12345));
	if (!p)
		return 6;
	for (int i = 0; i != 1022; ++i)
		if (p[i] != static_cast<unsigned char>(i))
			return 7;
	p = static_cast<unsigned char*>(std::realloc(p, 8));
	if (!p || p[7] != 7)
		return 8;
	std::free(p);
	std::free(nullptr);
	p = static_cast<unsigned char*>(std::aligned_alloc(4096, 8192));
	if (!p || reinterpret_cast<__UINTPTR_TYPE__>(p) % 4096)
		return 9;
	p[8191] = 3;
	std::free(p);
	return 0;
}
