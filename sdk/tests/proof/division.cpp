// SPDX-License-Identifier: Apache-2.0
// The helper entry points are intentionally separate from the C++ expressions.
// Direct helper calls have a trap contract even where a C++ expression has none.
#include <cstdio>
#include <cstdlib>
#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#endif

using U = unsigned __int128;
using I = __int128;
using W = unsigned long long;

extern "C" U trial_udivmodti4(U, U, U*);
extern "C" U trial_udivti3(U, U);
extern "C" U trial_umodti3(U, U);
extern "C" I trial_divmodti4(I, I, I*);
extern "C" I trial_divti3(I, I);
extern "C" I trial_modti3(I, I);

#ifdef _WIN32
static LONG WINAPI trap(EXCEPTION_POINTERS* event)
{
	if (event->ExceptionRecord->ExceptionCode == EXCEPTION_ILLEGAL_INSTRUCTION)
		ExitProcess(77);
	return EXCEPTION_CONTINUE_SEARCH;
}
#endif

static int exceptional(int which)
{
#ifdef _WIN32
	if (!AddVectoredExceptionHandler(1, trap))
		return 3;
#else
	if (std::signal(SIGILL, [](int) { std::_Exit(77); }) == SIG_ERR)
		return 3;
#endif
	const U a = which < 6 ? 0 : U(1) << 127;
	const I b = which < 12 ? 0 : -1;
	U ur;
	I sr;
	switch (which % 6)
	{
	case 0: trial_udivmodti4(a, 0, &ur); break;
	case 1: trial_udivti3(a, 0); break;
	case 2: trial_umodti3(a, 0); break;
	case 3: trial_divmodti4(I(a), b, &sr); break;
	case 4: trial_divti3(I(a), b); break;
	case 5: trial_modti3(I(a), b); break;
	}
	return 4;
}

int main(int argc, char** argv)
{
	if (argc == 2)
		return exceptional(std::atoi(argv[1]));
	if (!std::freopen("inputs.txt", "r", stdin) || !std::freopen("results.txt", "w", stdout))
		return 2;
	char kind;
	W ah, al, bh, bl;
	while (std::scanf(" %c %llx %llx %llx %llx", &kind, &ah, &al, &bh, &bl) == 5)
	{
		const U a = (U(ah) << 64) | al, b = (U(bh) << 64) | bl;
		if (b == 0)
			return 5;
		U q, r;
		if (kind == 'U')
		{
			q = trial_udivmodti4(a, b, &r);
			if (trial_udivmodti4(a, b, nullptr) != q || trial_udivti3(a, b) != q ||
			    trial_umodti3(a, b) != r || a / b != q || a % b != r)
				return 6;
		}
		else
		{
			if (kind != 'S' || (a == (U(1) << 127) && b == ~U(0)))
				return 7;
			const I x = I(a), y = I(b);
			I rem;
			const I quot = trial_divmodti4(x, y, &rem);
			if (trial_divmodti4(x, y, nullptr) != quot || trial_divti3(x, y) != quot ||
			    trial_modti3(x, y) != rem || x / y != quot || x % y != rem)
				return 8;
			q = U(quot);
			r = U(rem);
		}
		std::printf("%016llx%016llx %016llx%016llx\n", W(q >> 64), W(q), W(r >> 64), W(r));
	}
	return std::feof(stdin) ? 0 : 9;
}
