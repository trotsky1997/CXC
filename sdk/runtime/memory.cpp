// CXC freestanding compiler support. Only support for compiler-generated
// memory operations is pulled in from this archive. No C library required.
using usize = __SIZE_TYPE__;
using uptr = __UINTPTR_TYPE__;
using byte = unsigned char;

extern "C" void* memcpy(void* dst, const void* src, usize n) noexcept
{
	auto d = static_cast<byte*>(dst);
	auto s = static_cast<const byte*>(src);
	for (usize i = 0; i < n; ++i)
		d[i] = s[i];
	return dst;
}

extern "C" void* memmove(void* dst, const void* src, usize n) noexcept
{
	auto d = static_cast<byte*>(dst);
	auto s = static_cast<const byte*>(src);
	if (reinterpret_cast<uptr>(d) > reinterpret_cast<uptr>(s))
		while (n)
		{
			--n;
			d[n] = s[n];
		}
	else
		for (usize i = 0; i < n; ++i)
			d[i] = s[i];
	return dst;
}

extern "C" void* memset(void* dst, int c, usize n) noexcept
{
	auto d = static_cast<byte*>(dst);
	for (usize i = 0; i < n; ++i)
		d[i] = static_cast<byte>(c);
	return dst;
}

extern "C" int memcmp(const void* lhs, const void* rhs, usize n) noexcept
{
	auto a = static_cast<const byte*>(lhs);
	auto b = static_cast<const byte*>(rhs);
	for (usize i = 0; i < n; ++i)
		if (a[i] != b[i])
			return int(a[i]) - int(b[i]);
	return 0;
}
