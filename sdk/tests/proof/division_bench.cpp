// SPDX-License-Identifier: Apache-2.0
// A shared caller object and deterministic inputs for both runtime objects.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>

using U = unsigned __int128;
using W = unsigned long long;
extern "C" U trial_udivmodti4(U, U, U*);

static U next()
{
	static U x = (U(0x9e3779b97f4a7c15ULL) << 64) | U(0x421bf9dd98dbd16bULL);
	x ^= x << 23;
	x ^= x >> 31;
	x ^= x << 47;
	return x;
}

struct Pair { U a, b; };
constexpr unsigned count = 8192;
static Pair data[count];

int main(int argc, char** argv)
{
	using Clock = std::chrono::steady_clock;
	if (argc != 2)
		return 1;
	const unsigned rounds = std::atoi(argv[1]);
	if (!rounds || rounds > 10000)
		return 1;
	const char* names[]{"powers", "narrow", "wide_small", "mixed", "balanced", "close", "less", "equal"};
	const U hi = U(1) << 127;
	for (unsigned kind = 0; kind < 8; ++kind)
	{
		for (unsigned i = 0; i < count; ++i)
		{
			U a = next() | hi, b = next() | 1;
			switch (kind)
			{
			case 0: b = U(1) << (i % 128); break;
			case 1: a = W(a); b = (b >> 96) | 3; break;
			case 2: b = (b >> 120) | 3; break;
			case 3: b = (b >> (i % 128)) | 1; break;
			case 4: a = next(); break;
			case 5: b = (b >> 2) | (hi >> 2); break;
			case 6: a >>= 1; b |= hi; break;
			case 7: b = a; break;
			}
			data[i] = {a, b};
		}
		U result = 0;
		const auto start = Clock::now();
		const auto cpu = std::clock();
		for (unsigned i = 0; i < rounds; ++i)
			for (auto p : data)
			{
				U r;
				const U q = trial_udivmodti4(p.a, p.b, &r);
				result += q + (r << 1);
			}
		const auto ticks = std::clock() - cpu;
		const auto wall = std::chrono::duration<double, std::nano>(Clock::now() - start).count();
		const double calls = double(count) * rounds;
		std::printf("%s %016llx%016llx %.3f %.3f\n", names[kind], W(result >> 64), W(result),
		            wall / calls, 1e9 * ticks / CLOCKS_PER_SEC / calls);
	}
}
