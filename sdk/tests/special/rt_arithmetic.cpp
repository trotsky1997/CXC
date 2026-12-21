// SPDX-License-Identifier: Apache-2.0
// This test links a renamed copy of the same division routines. The other
// side of the comparison uses the hosted compiler's independent helper library.
using U = unsigned __int128;
using I = __int128;

extern "C" U trial_udivmodti4(U, U, U*);
extern "C" U trial_udivti3(U, U);
extern "C" U trial_umodti3(U, U);
extern "C" I trial_divmodti4(I, I, I*);
extern "C" I trial_divti3(I, I);
extern "C" I trial_modti3(I, I);

namespace
{
bool check(U a, U b)
{
	if (!b)
		return true;
	U r;
	if (trial_udivmodti4(a, b, &r) != a / b || r != a % b ||
	    trial_udivti3(a, b) != a / b || trial_umodti3(a, b) != a % b)
		return false;
	if (a == (U(1) << 127) && b == ~U(0))
		return true;
	const I x = I(a), y = I(b);
	I sr;
	return trial_divmodti4(x, y, &sr) == x / y && sr == x % y &&
	       trial_divti3(x, y) == x / y && trial_modti3(x, y) == x % y;
}

U next()
{
	static U x = (U(0x9e3779b97f4a7c15ULL) << 64) | U(0x421bf9dd98dbd16bULL);
	x ^= x << 23;
	x ^= x >> 31;
	x ^= x << 47;
	return x;
}
}

int main()
{
	constexpr U hi = U(1) << 127;
	constexpr U digit = U(1) << 32, word = U(1) << 64;
	// word / (digit + 1) needs a 65-bit last numerator if a 32-bit
	// digit loop mistakenly accepts a 33-bit divisor.
	constexpr U edge[]{0, 1, 2, 3, 7, 10, digit - 1, digit, digit + 1, U(1) << 63,
	                   word - 1, word, word + 1, hi - 1, hi, hi + 1, ~U(1), ~U(0)};
	for (U x : edge)
		for (U y : edge)
			if (!check(x, y))
				return 1;
	for (unsigned k = 0; k < 128; ++k)
	{
		const U bit = U(1) << k;
		if (!check(~U(0), bit) || !check(~U(0), bit - 1) || !check(~U(0), bit + 1) ||
		    !check(hi, bit) || !check(hi + 1, -bit))
			return 3;
	}
	for (unsigned n = 0; n < 100000; ++n)
	{
		const U a = next();
		U b = next() >> (n % 128);
		b = b ? b : 1;
		if (!check(a, b) || !check(a, -b))
			return 2;
	}
}
