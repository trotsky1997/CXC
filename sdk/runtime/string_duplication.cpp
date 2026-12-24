// SPDX-License-Identifier: Apache-2.0
#include <cx/string_duplication.hpp>
#include <cx/errno.hpp>

using usize = __SIZE_TYPE__;

extern "C" void* malloc(usize size) noexcept;

namespace
{

char* duplicate_bytes(const char* source, usize length) noexcept
{
	usize size;
	if (__builtin_add_overflow(length, usize(1), &size))
	{
		if (int* err = cx_errno_location())
			*err = CX_ENOMEM;
		return nullptr;
	}

	char* result = static_cast<char*>(malloc(size));
	if (!result)
	{
		if (int* err = cx_errno_location())
			*err = CX_ENOMEM;
		return nullptr;
	}

	for (usize i = 0; i < length; ++i)
		result[i] = source[i];
	result[length] = '\0';
	return result;
}

} // namespace

extern "C" char* strdup(const char* source) noexcept
{
	usize length = 0;
	while (source[length] != '\0')
		++length;
	return duplicate_bytes(source, length);
}

extern "C" char* strndup(const char* source, usize n) noexcept
{
	usize length = 0;
	while (length < n && source[length] != '\0')
		++length;
	return duplicate_bytes(source, length);
}
