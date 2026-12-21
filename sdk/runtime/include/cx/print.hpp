// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "string.hpp"
#include <array>
#include <tuple>

extern "C" bool cxrt_write(int, const char*, __SIZE_TYPE__) noexcept;

// A shared parser validates every literal at compile time and drives formatting
// at runtime. No locale, streams, variadic C interfaces or hosted allocation.
namespace cx::detail::fmt {
using std::size_t;
using std::string;
using std::string_view;

enum class kind
{
	integer,
	boolean,
	character,
	text
};
template<class T>
inline constexpr kind category = [] {
	using U = std::remove_cvref_t<T>;
	if constexpr (std::is_same_v<U, bool>)
		return kind::boolean;
	else if constexpr (std::is_same_v<U, char>)
		return kind::character;
	else if constexpr (std::is_integral_v<U> && !std::is_same_v<U, wchar_t> && !std::is_same_v<U, char8_t> &&
		!std::is_same_v<U, char16_t> && !std::is_same_v<U, char32_t>)
		return kind::integer;
	else
	{
		static_assert(std::is_same_v<U, string> || std::is_same_v<U, string_view> ||
				std::is_same_v<std::decay_t<T>, char*> || std::is_same_v<std::decay_t<T>, const char*>,
			"cxlib++ supports narrow text, char, bool and integer arguments");
		return kind::text;
	}
}();

struct spec
{
	char sign = 0;
	bool prefix = false;
	bool pad = false;
	size_t width = 0;
	char type = 0;
};

constexpr bool digit(char value)
{
	return '0' <= value && value <= '9';
}
constexpr size_t number(string_view text, size_t& pos)
{
	size_t result = 0;
	while (pos != text.size() && digit(text[pos]))
	{
		const auto next = size_t(text[pos++] - '0');
		if (result > (size_t(__INT_MAX__) - next) / 10)
			__builtin_trap();
		result = result * 10 + next;
	}
	return result;
}
constexpr spec options(string_view text, size_t& pos, kind k)
{
	spec f;
	auto take = [&](char c) {
		if (pos == text.size() || text[pos] != c)
			return false;
		++pos;
		return true;
	};
	if (take(':'))
	{
		if (take('+') || take('-') || take(' '))
			f.sign = text[pos - 1];
		f.prefix = take('#');
		f.pad = take('0');
		if (pos < text.size() && text[pos] == '0')
			__builtin_trap();
		f.width = number(text, pos);
		if (pos < text.size() && text[pos] != '}')
			f.type = text[pos++];
	}
	if (!take('}'))
		__builtin_trap();
	if (!f.type)
		f.type = k == kind::character ? 'c' : k == kind::integer ? 'd' : 's';
	if (f.type == 's' || f.type == 'c')
	{
		if (f.sign || f.pad || f.prefix || f.width ||
			(f.type == 's' ? (k != kind::text && k != kind::boolean) : k != kind::character))
			__builtin_trap();
	}
	else if (k == kind::text || string_view("dXxobB").find(f.type) == string_view::npos)
		__builtin_trap();
	return f;
}

template<class... A, class Out, class Arg>
constexpr void parse(string_view text, Out&& out, Arg&& arg)
{
	constexpr std::array<kind, sizeof...(A)> args{ category<A>... };
	size_t start = 0;
	size_t next = 0;
	bool indexed = false;
	for (size_t pos = 0; pos != text.size();)
	{
		const auto c = text[pos++];
		if (c != '{' && c != '}')
			continue;
		if (pos == text.size())
			__builtin_trap();
		if (text[pos] == c)
		{
			out(text.substr(start, pos - start));
			start = ++pos;
			continue;
		}
		if (c == '}')
			__builtin_trap();
		out(text.substr(start, pos - 1 - start));
		size_t index;
		if (digit(text[pos]))
		{
			if (next || (text[pos] == '0' && pos + 1 < text.size() && digit(text[pos + 1])))
				__builtin_trap();
			indexed = true;
			index = number(text, pos);
		}
		else
		{
			if (indexed)
				__builtin_trap();
			index = next++;
		}
		if (index >= args.size())
			__builtin_trap();
		const auto f = options(text, pos, args[index]);
		arg(index, f);
		start = pos;
	}
	out(text.substr(start));
}

template<class Out>
constexpr void integer(Out& out, unsigned long long n, bool negative, spec f)
{
	const bool upper = f.type == 'X' || f.type == 'B';
	const auto base = f.type == 'x' || f.type == 'X' ? 16u
		: f.type == 'o'                              ? 8u
		: f.type == 'b' || f.type == 'B'             ? 2u
													 : 10u;
	char prefix[3];
	size_t len = 0;
	if (negative)
		prefix[len++] = '-';
	else if (f.sign == '+' || f.sign == ' ')
		prefix[len++] = f.sign;
	if (f.prefix && base != 10 && (base != 8 || n != 0))
	{
		prefix[len++] = '0';
		if (base != 8)
			prefix[len++] = f.type;
	}
	char buf[sizeof(n) * __CHAR_BIT__];
	size_t pos = sizeof(buf);
	const char* digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
	do
	{
		buf[--pos] = digits[n % base];
		n /= base;
	} while (n);
	if (f.pad)
		out({ prefix, len });
	const auto used = len + sizeof(buf) - pos;
	for (size_t i = used; i < f.width; ++i)
		out(f.pad ? "0" : " ");
	if (!f.pad)
		out({ prefix, len });
	out({ buf + pos, sizeof(buf) - pos });
}

template<class Out, class T>
constexpr void write(Out& out, const T& arg, spec f)
{
	if constexpr (category<T> == kind::text)
		out(string_view(arg));
	else
	{
		if constexpr (category<T> == kind::boolean)
			if (f.type == 's')
				return out(arg ? "true" : "false");
		if constexpr (category<T> == kind::character)
			if (f.type == 'c')
				return out({ &arg, 1 });
		static_assert(sizeof(T) <= sizeof(unsigned long long));
		bool negative = false;
		if constexpr (std::is_signed_v<T>)
			negative = arg < 0;
		const auto n = static_cast<unsigned long long>(arg);
		integer(out, negative ? 0ull - n : n, negative, f);
	}
}

template<class Out, class... Args>
constexpr void render(Out&& out, string_view text, Args&&... args)
{
	parse<Args...>(text, out, [&](size_t index, spec f) {
		size_t i = 0;
		((i++ == index ? write(out, args, f) : void()), ...);
	});
}

// Short lines need one system call and no heap allocation. The runtime retries
// interrupted and partial writes. This profile cannot throw std::system_error.
class stream
{
	char buf_[512];
	size_t count_ = 0;

public:
	void flush()
	{
		if (count_ && !cxrt_write(1, buf_, count_))
			__builtin_trap();
		count_ = 0;
	}
	void operator()(string_view text)
	{
		while (!text.empty())
		{
			const auto n = std::min(sizeof(buf_) - count_, text.size());
			std::char_traits<char>::copy(buf_ + count_, text.data(), n);
			count_ += n;
			text.remove_prefix(n);
			if (count_ == sizeof(buf_))
				flush();
		}
	}
};
}

namespace std {
template<class Char, class... Args>
class basic_format_string
{
	static_assert(is_same_v<Char, char>, "cxlib++ requires a narrow format string");
	string_view value_;

public:
	template<class U>
		requires is_convertible_v<const U&, string_view>
	consteval basic_format_string(const U& text) : value_(text)
	{
		cx::detail::fmt::parse<Args...>(value_, [](string_view) {}, [](auto, auto) {});
	}
	constexpr string_view get() const noexcept { return value_; }
};

template<class... Args>
using format_string = basic_format_string<char, type_identity_t<Args>...>;

template<class... Args>
constexpr string format(format_string<Args...> fmt, Args&&... args)
{
	string result;
	cx::detail::fmt::render([&](string_view v) { result.append(v); }, fmt.get(), std::forward<Args>(args)...);
	return result;
}
template<class Output, class... Args>
constexpr Output format_to(Output out, format_string<Args...> fmt, Args&&... args)
{
	cx::detail::fmt::render(
		[&](string_view v) {
			for (auto c : v)
				*out++ = c;
		},
		fmt.get(), std::forward<Args>(args)...);
	return out;
}
template<class... Args>
void print(format_string<Args...> fmt, Args&&... args)
{
	cx::detail::fmt::stream out;
	cx::detail::fmt::render(out, fmt.get(), std::forward<Args>(args)...);
	out.flush();
}
template<class... Args>
void println(format_string<Args...> fmt, Args&&... args)
{
	cx::detail::fmt::stream out;
	cx::detail::fmt::render(out, fmt.get(), std::forward<Args>(args)...);
	out("\n");
	out.flush();
}
#if __cplusplus > 202302L
inline void println()
{
	std::print("\n");
}
#endif
}
