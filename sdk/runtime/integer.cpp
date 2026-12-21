// SPDX-License-Identifier: Apache-2.0
// TI-mode division on the x86-64 SysV and MinGW targets. Keep every
// intermediate unsigned so that the magnitude of INT128_MIN is representable.
using U = unsigned __int128;
using I = __int128;

namespace
{
using W = unsigned long long;
static_assert(sizeof(U) * __CHAR_BIT__ == 128 && sizeof(W) * __CHAR_BIT__ == 64 &&
              sizeof(unsigned) * __CHAR_BIT__ == 32);

U divide(U a, U b, U* remainder)
{
	if (!b)
		__builtin_trap();
	U q = 0;
	if (a >= b)
	{
		// Handle short quotients before normalization. Comparing against
		// shifted a avoids overflow when b has its top bit set.
		if (b > (a >> 1))
		{
			q = 1;
			a -= b;
		}
		else if (b > (a >> 2))
		{
			a -= b << 1;
			q = 2;
			if (a >= b)
			{
				++q;
				a -= b;
			}
		}
		else if ((a >> 64) == 0)
		{
			q = W(a) / W(b);
			a = W(a) % W(b);
		}
		else if ((b & (b - 1)) == 0)
		{
			q = a >> (127 - __builtin_clzg(b));
			a &= b - 1;
		}
		else if ((b >> 32) == 0)
		{
			// Start with the high word, then append two base-2^32 digits.
			// The previous remainder is less than b, so every numerator
			// fits a word and every appended quotient digit fits 32 bits.
			const W d = W(b);
			W x = W(a >> 64);
			q = x / d;
			auto append = [&](unsigned digit) {
				x = ((x % d) << 32) + digit;
				q = (q << 32) + x / d;
			};
			append(unsigned(a >> 32));
			append(unsigned(a));
			a = x % d;
		}
		else
		{
			// Both inputs are nonzero. Alignment may produce one leading
			// zero in q, but the shifted divisor cannot overflow. Build q
			// from left to right without a second shifting 128-bit mask.
			const int shift = __builtin_clzg(b) - __builtin_clzg(a);
			b <<= shift;
			int remaining = shift + 1;
			do
			{
				q <<= 1;
				if (a >= b)
				{
					a -= b;
					++q;
				}
				b >>= 1;
			} while (--remaining);
		}
	}
	if (remainder)
		*remainder = a;
	return q;
}

U magnitude(I value)
{
	return value < 0 ? U(0) - U(value) : U(value);
}
}

extern "C" U __udivmodti4(U a, U b, U* remainder)
{
	return divide(a, b, remainder);
}

extern "C" U __udivti3(U a, U b)
{
	return divide(a, b, nullptr);
}

extern "C" U __umodti3(U a, U b)
{
	U r;
	divide(a, b, &r);
	return r;
}

extern "C" I __divmodti4(I a, I b, I* remainder)
{
	if (U(a) == (U(1) << 127) && b == -1)
		__builtin_trap();
	U r;
	const U q = divide(magnitude(a), magnitude(b), &r);
	if (remainder)
		*remainder = I(a < 0 ? U(0) - r : r);
	return I((a < 0) != (b < 0) ? U(0) - q : q);
}

extern "C" I __divti3(I a, I b)
{
	return __divmodti4(a, b, nullptr);
}

extern "C" I __modti3(I a, I b)
{
	I r;
	__divmodti4(a, b, &r);
	return r;
}
