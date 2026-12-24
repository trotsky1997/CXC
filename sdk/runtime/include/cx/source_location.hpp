// SPDX-License-Identifier: Apache-2.0
#pragma once

// C++20 source locations for freestanding environments. Names returned by
// current() refer to compiler-provided strings with static storage duration.

#if defined(__has_builtin)
#if __has_builtin(__builtin_COLUMN)
#define CX_SOURCE_LOCATION_COLUMN() __builtin_COLUMN()
#endif
#endif

#ifndef CX_SOURCE_LOCATION_COLUMN
// A zero column denotes an unavailable column.
#define CX_SOURCE_LOCATION_COLUMN() 0u
#endif

#ifndef __cpp_lib_source_location
#define __cpp_lib_source_location 201907L
#endif

namespace std
{
class source_location
{
public:
	constexpr source_location() noexcept = default;

	[[nodiscard]] static consteval source_location current(
		const char* file = __builtin_FILE(),
		const char* function = __builtin_FUNCTION(),
		unsigned line = __builtin_LINE(),
		unsigned column = CX_SOURCE_LOCATION_COLUMN()) noexcept
	{
		return source_location(file, function, line, column);
	}

	[[nodiscard]] constexpr unsigned line() const noexcept { return line_; }
	[[nodiscard]] constexpr unsigned column() const noexcept { return column_; }
	[[nodiscard]] constexpr const char* file_name() const noexcept { return file_; }
	[[nodiscard]] constexpr const char* function_name() const noexcept { return function_; }

private:
	constexpr source_location(const char* file, const char* function,
	                          unsigned line, unsigned column) noexcept
	    : file_(file), function_(function), line_(line), column_(column) {}

	const char* file_ = "";
	const char* function_ = "";
	unsigned line_ = 0;
	unsigned column_ = 0;
};
}

#undef CX_SOURCE_LOCATION_COLUMN
