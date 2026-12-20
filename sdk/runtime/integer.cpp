// SPDX-License-Identifier: Apache-2.0
// TI-mode division on the x86-64 SysV and MinGW targets. Keep every
// intermediate unsigned so that the magnitude of INT128_MIN is representable.
using U = unsigned __int128;
using I = __int128;

namespace
{
U divide(U a, U b, U* remainder)
{
	if (!b)
		__builtin_trap();
	U q = 0;
	if (a >= b)
	{
		U bit = 1;
		while (b <= (a >> 1))
		{
			b <<= 1;
			bit <<= 1;
		}
		do
		{
			if (a >= b)
			{
				a -= b;
				q |= bit;
			}
			b >>= 1;
			bit >>= 1;
		} while (bit);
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
