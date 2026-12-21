// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "string.hpp"
#include <array>
#include <tuple>
#include "decimal.hpp"

extern "C" bool cxcrt_write(int, const char*, __SIZE_TYPE__) noexcept;

// A shared parser validates every literal at compile time and drives formatting
// at runtime. No locale, streams, variadic C interfaces or hosted allocation.
namespace cx::detail::fmt {
using std::size_t;
using std::string;
using std::string_view;

enum class kind
{
	integer,
	pointer,
	floating,
	boolean,
	character,
	text
};
template<class T>
inline constexpr kind category = [] {
	using U = std::remove_cvref_t<T>;
	if constexpr (std::is_same_v<U, std::nullptr_t> || std::is_same_v<U, void*> || std::is_same_v<U, const void*>)
		return kind::pointer;
	else if constexpr (std::is_same_v<U, bool>)
		return kind::boolean;
	else if constexpr (std::is_same_v<U, char>)
		return kind::character;
	else if constexpr (std::is_same_v<U, float> || std::is_same_v<U, double>)
		return kind::floating;
	else if constexpr (std::is_integral_v<U> && !std::is_same_v<U, wchar_t> && !std::is_same_v<U, char8_t> &&
					   !std::is_same_v<U, char16_t> && !std::is_same_v<U, char32_t>)
		return kind::integer;
	else
	{
		static_assert(std::is_same_v<U, string> || std::is_same_v<U, string_view> ||
						  std::is_same_v<std::decay_t<T>, char*> || std::is_same_v<std::decay_t<T>, const char*>,
					  "cxlib++ supports narrow text, char, bool, integer, pointer, float and double arguments");
		return kind::text;
	}
}();

struct spec
{
	char sign = 0;
	bool prefix = false;
	bool pad = false;
	size_t width = 0;
	int precision = -1;
	size_t width_arg = string_view::npos;
	size_t precision_arg = string_view::npos;
	char type = 0, align = 0;
	string_view fill = " ";
};

constexpr bool digit(char value)
{
	return value >= '0' && value <= '9';
}
constexpr bool alignment(char value)
{
	return value == '<' || value == '^' || value == '>';
}
constexpr size_t number(string_view text, size_t& pos)
{
	size_t n = 0;
	while (pos < text.size() && digit(text[pos]))
	{
		auto next = size_t(text[pos++] - '0');
		if (n > (size_t(__INT_MAX__) - next) / 10)
			__builtin_trap();
		n = n * 10 + next;
	}
	return n;
}

// Advance one Unicode scalar, or one byte on ill-formed text. Padding must
// not split a scalar in a UTF-8 literal, a text argument or a fill character.
constexpr unsigned scalar(string_view text, size_t& pos)
{
	unsigned head = static_cast<unsigned char>(text[pos++]);
	if (head < 0x80)
		return head;
	if (head < 0xc2 || head > 0xf4)
		return 0xfffd;
	unsigned n = head < 0xe0 ? 1 : head < 0xf0 ? 2 : 3;
	if (text.size() - pos < n)
		return 0xfffd;
	unsigned result = head & (0x3f >> n);
	for (unsigned i = 0; i < n; ++i)
	{
		auto next = static_cast<unsigned char>(text[pos + i]);
		if ((next & 0xc0) != 0x80)
			return 0xfffd;
		result = (result << 6) | (next & 63);
	}
	if ((n == 2 && result < 0x800) || (n == 3 && result < 0x10000) || (result >= 0xd800 && result <= 0xdfff) ||
		result > 0x10ffff)
		return 0xfffd;
	pos += n;
	return result;
}

constexpr unsigned columns(unsigned c)
{
	return c >= 0x1100 &&
			(c <= 0x115f || c == 0x2329 || c == 0x232a || (c >= 0x2e80 && c <= 0xa4cf && c != 0x303f) ||
			 (c >= 0xac00 && c <= 0xd7a3) || (c >= 0xf900 && c <= 0xfaff) || (c >= 0xfe10 && c <= 0xfe19) ||
			 (c >= 0xfe30 && c <= 0xfe6f) || (c >= 0xff01 && c <= 0xff60) || (c >= 0xffe0 && c <= 0xffe6) ||
			 (c >= 0x1f300 && c <= 0x1faff) || (c >= 0x20000 && c <= 0x3fffd))
		? 2
		: 1;
}
constexpr bool extender(unsigned c)
{
	return (c >= 0x300 && c <= 0x36f) || (c >= 0x1ab0 && c <= 0x1aff) || (c >= 0x1dc0 && c <= 0x1dff) ||
		(c >= 0x20d0 && c <= 0x20ff) || (c >= 0xfe00 && c <= 0xfe0f) || (c >= 0xfe20 && c <= 0xfe2f) ||
		(c >= 0x1f3fb && c <= 0x1f3ff) || (c >= 0xe0100 && c <= 0xe01ef);
}

template<class Index>
constexpr spec options(string_view text, size_t& pos, kind k, Index&& index)
{
	spec f;
	auto take = [&](char c) {
		if (pos == text.size() || text[pos] != c)
			return false;
		++pos;
		return true;
	};
	auto parameter = [&] {
		auto id = index(true);
		if (!take('}'))
			__builtin_trap();
		return id;
	};
	if (take(':'))
	{
		if (pos != text.size() && text[pos] != '{' && text[pos] != '}')
		{
			auto end = pos;
			scalar(text, end);
			if (end < text.size() && alignment(text[end]))
			{
				f.fill = text.substr(pos, end - pos);
				f.align = text[end];
				pos = end + 1;
			}
			else if (alignment(text[pos]))
				f.align = text[pos++];
		}
		if (take('+') || take('-') || take(' '))
			f.sign = text[pos - 1];
		f.prefix = take('#');
		f.pad = take('0');
		if (pos < text.size() && text[pos] == '0')
			__builtin_trap();
		if (take('{'))
			f.width_arg = parameter();
		else
			f.width = number(text, pos);
		if (take('.'))
		{
			if (take('{'))
				f.precision_arg = parameter();
			else
			{
				if (pos == text.size() || !digit(text[pos]))
					__builtin_trap();
				f.precision = int(number(text, pos));
			}
		}
		if (pos < text.size() && text[pos] != '}')
			f.type = text[pos++];
	}
	if (!take('}'))
		__builtin_trap();
	if (k == kind::floating)
	{
		if (f.type && string_view("aAeEfFgG").find(f.type) == string_view::npos)
			__builtin_trap();
		return f;
	}
	if (k != kind::text && (f.precision >= 0 || f.precision_arg != string_view::npos))
		__builtin_trap();
	if (!f.type)
		f.type = k == kind::character ? 'c' : k == kind::integer ? 'd' : k == kind::pointer ? 'p' : 's';
	if (k == kind::pointer)
	{
		if ((f.type != 'p' && f.type != 'P') || f.sign || f.prefix)
			__builtin_trap();
		f.prefix = true;
		f.type = f.type == 'p' ? 'x' : 'X';
	}
	else if (f.type == 's' || f.type == 'c')
	{
		if (f.sign || f.pad || f.prefix ||
			(f.type == 's' ? (k != kind::text && k != kind::boolean) : (k != kind::character && k != kind::integer)))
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
	size_t next = 0, start = 0, pos = 0;
	bool indexed = false;
	auto index = [&](bool dynamic) {
		size_t id;
		if (pos < text.size() && digit(text[pos]))
		{
			if (next || (text[pos] == '0' && pos + 1 < text.size() && digit(text[pos + 1])))
				__builtin_trap();
			indexed = true;
			id = number(text, pos);
		}
		else
		{
			if (indexed)
				__builtin_trap();
			id = next++;
		}
		if (id >= args.size() || (dynamic && args[id] != kind::integer))
			__builtin_trap();
		return id;
	};
	while (pos != text.size())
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
		const auto id = index(false);
		arg(id, options(text, pos, args[id], index));
		start = pos;
	}
	out(text.substr(start));
}

template<class Out, class Value>
constexpr void field(Out& out, const spec& f, size_t length, bool numeric, Value&& write)
{
	const size_t extra = f.width > length ? f.width - length : 0;
	const auto align = f.align ? f.align : numeric ? '>' : '<';
	const size_t before = align == '<' ? 0 : align == '>' ? extra : extra / 2;
	for (size_t i = 0; i < before; ++i)
		out(f.fill);
	write();
	for (size_t i = before; i < extra; ++i)
		out(f.fill);
}
template<class Out>
constexpr void text_field(Out& out, string_view text, const spec& f)
{
	if (!f.width && f.precision < 0)
		return out(text);
	size_t width = 0, pos = 0;
	bool joined = false;
	while (pos != text.size())
	{
		size_t end = pos;
		auto c = scalar(text, end);
		bool follows = pos && (joined || c == 0x200d || extender(c));
		joined = c == 0x200d;
		unsigned w = follows ? 0 : columns(c);
		if (f.precision >= 0 && width + w > size_t(f.precision))
			break;
		pos = end;
		width += w;
	}
	field(out, f, width, false, [&] { out(text.substr(0, pos)); });
}
template<class Out, class Value>
constexpr void number_field(Out& out, const spec& f, string_view prefix, size_t n, bool finite, Value&& write)
{
	const size_t length = prefix.size() + n;
	bool pad = f.pad && !f.align && finite && f.width > length;
	field(out, f, pad ? f.width : length, true, [&] {
		if (!prefix.empty())
			out(prefix);
		if (pad)
			fp::zeros(out, f.width - length);
		write();
	});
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
	number_field(out, f, { prefix, len }, sizeof(buf) - pos, true, [&] { out({ buf + pos, sizeof(buf) - pos }); });
}

template<class Out, class T>
constexpr void floating(Out& out, T x, spec f)
{
	using fmt = std::chars_format;
	char type = char(f.type | ' ');
	fmt style = type == 'e' ? fmt::scientific
		: type == 'f'       ? fmt::fixed
		: type == 'g'       ? fmt::general
		: type == 'a'       ? fmt::hex
							: fmt{};
	bool upper = f.type >= 'A' && f.type <= 'Z';
	int precision = f.precision;
	if (precision < 0 && f.type && type != 'a')
		precision = 6;
	const fp::representation body(x, style, precision, upper, f.prefix);
	char sign = body.negative ? '-' : f.sign == '-' ? 0 : f.sign;
	number_field(out, f, { &sign, size_t(sign != 0) }, body.length(), !body.special, [&] { body.emit(out); });
}
template<class Out, class T>
constexpr void write(Out& out, const T& arg, spec f)
{
	if constexpr (category<T> == kind::text)
	{
		if constexpr (std::is_pointer_v<std::remove_cvref_t<T>>)
			if (!arg)
				__builtin_trap();
		text_field(out, string_view(arg), f);
	}
	else if constexpr (category<T> == kind::pointer)
	{
		if constexpr (std::is_same_v<std::remove_cvref_t<T>, std::nullptr_t>)
			integer(out, 0, false, f);
		else
			integer(out, reinterpret_cast<std::uintptr_t>(arg), false, f);
	}
	else if constexpr (category<T> == kind::floating)
		floating(out, arg, f);
	else
	{
		if constexpr (category<T> == kind::boolean)
		{
			if (f.type == 's')
				return text_field(out, arg ? "true" : "false", f);
		}
		else if (f.type == 'c')
		{
			if constexpr (std::is_signed_v<T>)
				if (arg < std::numeric_limits<char>::min())
					__builtin_trap();
			if (arg > std::numeric_limits<char>::max())
				__builtin_trap();
			const char c = static_cast<char>(arg);
			return text_field(out, { &c, 1 }, f);
		}
		static_assert(sizeof(T) <= sizeof(unsigned long long));
		bool negative = false;
		if constexpr (std::is_signed_v<T>)
			negative = arg < 0;
		const auto n = static_cast<unsigned long long>(arg);
		integer(out, negative ? 0ull - n : n, negative, f);
	}
}

template<class T>
constexpr int count(const T& arg)
{
	if constexpr (category<T> == kind::integer)
	{
		if constexpr (std::is_signed_v<T>)
			if (arg < 0)
				__builtin_trap();
		if (static_cast<unsigned long long>(arg) > __INT_MAX__)
			__builtin_trap();
		return int(arg);
	}
	else
		__builtin_trap();
}

template<class... Args>
constexpr int parameter(size_t index, const Args&... args)
{
	size_t i = 0;
	int result = 0;
	((i++ == index ? void(result = count(args)) : void()), ...);
	return result;
}

template<class Out, class... Args>
constexpr void render(Out&& out, string_view text, Args&&... args)
{
	parse<Args...>(text, out, [&](size_t index, spec f) {
		if (f.width_arg != string_view::npos)
			f.width = size_t(parameter(f.width_arg, args...));
		if (f.precision_arg != string_view::npos)
			f.precision = parameter(f.precision_arg, args...);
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
		if (count_ && !cxcrt_write(1, buf_, count_))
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
constexpr size_t formatted_size(format_string<Args...> fmt, Args&&... args)
{
	size_t length = 0;
	cx::detail::fmt::render(
		[&](string_view v) {
			if (__builtin_add_overflow(length, v.size(), &length))
				__builtin_trap();
		},
		fmt.get(), std::forward<Args>(args)...);
	return length;
}

template<class Output>
struct format_to_n_result
{
	Output out;
	iter_difference_t<Output> size;
};

template<class Output, class... Args>
constexpr format_to_n_result<Output> format_to_n(Output out, iter_difference_t<Output> n, format_string<Args...> fmt,
												 Args&&... args)
{
	using difference = iter_difference_t<Output>;
	difference length = 0;
	cx::detail::fmt::render(
		[&](string_view text) {
			if (n > length)
			{
				auto count = std::min(size_t(n - length), text.size());
				for (size_t i = 0; i < count; ++i)
					*out++ = text[i];
			}
			if (__builtin_add_overflow(length, text.size(), &length))
				__builtin_trap();
		},
		fmt.get(), std::forward<Args>(args)...);
	return { std::move(out), length };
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
