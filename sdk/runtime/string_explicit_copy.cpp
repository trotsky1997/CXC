// SPDX-License-Identifier: Apache-2.0
#include <cx/string_explicit_copy.hpp>

extern "C" void* memccpy(void* destination, const void* source, int c, __SIZE_TYPE__ count) noexcept
{
	auto* dst = static_cast<unsigned char*>(destination);
	const auto* src = static_cast<const unsigned char*>(source);
	const auto target = static_cast<unsigned char>(c);
	for (__SIZE_TYPE__ i = 0; i < count; ++i)
	{
		const unsigned char byte = src[i];
		dst[i] = byte;
		if (byte == target)
			return dst + i + 1;
	}
	return nullptr;
}

extern "C" void* memset_explicit(void* destination, int c, __SIZE_TYPE__ count) noexcept
{
	auto* dst = static_cast<volatile unsigned char*>(destination);
	const auto byte = static_cast<unsigned char>(c);
	for (__SIZE_TYPE__ i = 0; i < count; ++i)
		dst[i] = byte;
	return destination;
}
