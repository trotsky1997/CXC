// SPDX-License-Identifier: Apache-2.0
#ifdef CX_USE_HEADERS
#include <cx/std.hpp>
#else
import std;
#endif

using namespace std::literals;

static_assert(std::contiguous_iterator<std::vector<int>::iterator>);
static_assert(std::contiguous_iterator<std::vector<int>::const_iterator>);
static_assert(std::ranges::contiguous_range<const std::vector<int>>);

constexpr bool iterators()
{
	std::vector<int> a{4, 3, 1};
	a.reserve(10);
	auto first = a.begin();
	const auto second = first + 1;
	a.push_back(2);
	if (*second != 3 || first[3] != 2 || std::to_address(a.end()) != a.data() + 4)
		return false;
	std::vector<int> b;
	a.swap(b);
	if (first != b.cbegin() || b.cend() - first != 4 || 1 + b.begin() != second)
		return false;
	std::ranges::sort(b);
	auto after = b.erase(b.cbegin() + 2);
	std::vector<int> moved(std::move(b));
	return *after == 4 && *first == 1 && *second == 2 && moved.end() - first == 3;
}

static_assert(iterators());

constexpr bool constants()
{
	std::vector<int> v{ 1, 2, 3 };
	v.push_back(v.front());
	v.resize(8, v[2]);
	v.erase(v.begin() + 2, v.begin() + 7);
	std::optional<int> o = 42;
	std::expected<int, int> e = *o;
	auto p = std::make_unique<int>(*e);
	std::string s = "foo"s;
	s += s;
	s.reserve(40);
	s.append(s.data() + 2, 3);
	return v == std::vector<int>{ 1, 2, 3 } && s == "foofooofo"sv && *p == 42 &&
		std::format("{{{1}}} {0:08x} {0:#b} {2}", -17, "cx", true) == "{cx} -0000011 -0b10001 true";
}
static_assert(constants());

struct alignas(128) Element
{
	static inline int alive;
	int n;
	explicit Element(int v) : n(v) { ++alive; }
	Element(const Element& other) : Element(other.n) {}
	Element(Element&& other) noexcept : Element(other.n) { other.n = -1; }
	~Element() { --alive; }
};

void handler()
{}

int main()
{
	if (!constants() || !iterators())
		return 1;
	{
		std::vector<Element> a;
		a.emplace_back(11);
		a.push_back(a.front());
		a.reserve(31);
		a.shrink_to_fit();
		if (Element::alive != 2 || a.back().n != 11 || std::uintptr_t(a.data()) % alignof(Element))
			return 2;
		auto copy = a;
		copy.pop_back();
		auto b = std::move(a);
		if (b.size() != 2 || copy.back().n != 11 || Element::alive != 3)
			return 3;
		b.clear();
		b.shrink_to_fit();
		if (Element::alive != 1)
			return 4;
	}
	if (Element::alive)
		return 5;

	std::vector<std::unique_ptr<int>> ptrs;
	for (int i = 0; i < 65; ++i)
		ptrs.push_back(std::make_unique<int>(i));
	ptrs.erase(ptrs.begin(), ptrs.begin() + 43);
	if (*ptrs.front() != 43 || *ptrs.back() != 64)
		return 6;
	auto zeros = std::make_unique<int[]>(5);
	if (zeros[4] != 0)
		return 7;

	std::string s("a\0bc", 4);
	s += s;
	if (s.size() != 8 || s[1] || s[5] || s[8] || s.substr(2, 2) != "bc")
		return 8;
	std::wstring wide = L"hello";
	wide.append(wide).append(2, L'!');
	if (wide.size() != 12 || !wide.contains(L"ohe") || !wide.ends_with(L"!!"))
		return 9;
	std::array<int, 3> values{ 3, 2, 1 };
	std::ranges::sort(values);
	std::span<int> view(values);
	if (std::accumulate(view.begin(), view.end(), 0) != 6)
		return 10;
	auto old = std::set_new_handler(handler);
	if (std::get_new_handler() != handler || std::set_new_handler(old) != handler)
		return 11;
	auto previous = std::set_terminate(handler);
	if (std::get_terminate() != handler || std::set_terminate(previous) != handler)
		return 12;
	auto number = new (std::nothrow) int(5);
	if (!number || *number != 5)
		return 13;
	delete number;
	char formatted[12]{};
	auto last = std::format_to(formatted, "{:#06X}", 15);
	if (last != formatted + 6 || std::string_view(formatted) != "0X000F")
		return 14;
	std::println("Hello, {}!", "cx"s);
	std::print("{} {:+d} {:#06X} {:d} ", '!', 2u, 15, 'x');
	std::println("{} {}", std::numeric_limits<long long>::min(), std::numeric_limits<unsigned long long>::max());
	std::println("{}", std::string(1027, 'x'));
	return 0;
}
