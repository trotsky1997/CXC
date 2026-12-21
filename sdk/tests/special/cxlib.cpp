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
	std::vector<int> a{ 4, 3, 1 };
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

// A move-only input iterator exercises both the unsized and sized single-pass paths.
template<bool Sized>
struct Source
{
	struct Cursor
	{
		using value_type = int;
		using difference_type = std::ptrdiff_t;
		using iterator_concept = std::input_iterator_tag;
		int current;
		constexpr explicit Cursor(int n) : current(n) {}
		Cursor(Cursor&&) = default;
		Cursor& operator=(Cursor&&) = default;
		constexpr int operator*() const { return current; }
		constexpr Cursor& operator++()
		{
			++current;
			return *this;
		}
		constexpr void operator++(int) { ++*this; }
		constexpr bool operator==(int n) const { return current == n; }
		friend constexpr difference_type operator-(int n, const Cursor& it)
			requires Sized
		{
			return n - it.current;
		}
		friend constexpr difference_type operator-(const Cursor& it, int n)
			requires Sized
		{
			return it.current - n;
		}
	};
	int start, stop;
	constexpr Cursor begin() const { return Cursor(start); }
	constexpr int end() const { return stop; }
};
static_assert(std::ranges::input_range<Source<false>> && !std::ranges::forward_range<Source<false>>);
static_assert(std::sized_sentinel_for<int, Source<true>::Cursor>);

constexpr bool changes()
{
	std::vector<int> v{ 1, 2, 3 };
	v.shrink_to_fit();
	auto placed = v.emplace(v.cbegin() + 1, v.back());
	if (placed != v.begin() + 1 || v != std::vector<int>{ 1, 3, 2, 3 })
		return false;
	v.reserve(32);
	auto pre = v.cbegin();
	auto no_change = v.end();
	auto* base = v.data();
	if (v.insert(v.end(), 0, v.front()) != no_change)
		return false;
	auto middle = v.insert(v.begin() + 1, 2, v[2]);
	if (*pre != 1 || *middle != 2 || v.data() != base || v != std::vector<int>{ 1, 2, 2, 3, 2, 3 })
		return false;
	if (*v.insert(v.cend() - 1, { 4, 5, 6 }) != 4 || v[7] != 6 || v.back() != 3)
		return false;
	if (std::erase(v, 2) != 3 || std::erase_if(v, [](int i) { return i > 3; }) != 3 || v != std::vector<int>{ 1, 3, 3 })
		return false;
	v.assign(4, v.front());
	int input[]{ 10, 11 };
	v.assign(input, input + 2);
	if (v.size() != 2 || v.back() != 11)
		return false;
	v.assign_range(Source<false>{ 1, 4 });
	if (v != std::vector<int>{ 1, 2, 3 })
		return false;
	v.append_range(Source<true>{ 4, 6 });
	v.insert_range(v.cbegin(), Source<false>{ -1, 1 });
	auto values = std::views::iota(6, 9) | std::views::filter([](int x) { return x != 7; });
	v.append_range(values);
	std::vector other(std::from_range, Source<true>{ -1, 7 });
	other.insert(other.end(), 8);
	if (other != v || !(std::vector<int>{ -2, 1 } < v) || !(v < std::vector<int>{ -1, 1 }))
		return false;
	std::vector a(input, input + 2);
	auto i = a.begin();
	other = std::move(a);
	if (i != other.cbegin() || *i != 10)
		return false;
	other.insert_range(other.end(), input);
	return other == std::vector<int>{ 10, 11, 10, 11 };
}
static_assert(changes());

struct Sum
{
	int total;
	constexpr explicit Sum(int start) : total(start) {}
	constexpr void push_back(int n) { total += n; }
};

constexpr bool collections()
{
	auto even = std::views::iota(1, 8) | std::views::filter([](int x) { return x % 2 == 0; });
	auto doubled = std::views::transform([](int n) { return n * 2; }) | std::ranges::to<std::vector>();
	auto v = even | doubled;
	if (v != std::vector<int>{ 4, 8, 12 })
		return false;
	auto last = std::ranges::to<std::vector<int>>(Source<false>{ 2, 5 });
	if (last.size() != 3 || last.back() != 4 || (v | std::ranges::to<Sum>(7)).total != 31)
		return false;
	int grid[][2]{ { 1, 2 }, { 3, 4 } };
	auto matrix = std::ranges::to<std::vector<std::vector<int>>>(grid);
	auto flat = matrix | std::views::join | std::ranges::to<std::vector<int>>(std::allocator<int>{});
	if (matrix[1][0] != 3 || flat != std::vector<int>{ 1, 2, 3, 4 })
		return false;
	std::vector<std::unique_ptr<int>> moved;
	moved.push_back(std::make_unique<int>(42));
	auto dest = std::ranges::to<std::vector>(std::views::as_rvalue(moved));
	return !moved.front() && *dest.front() == 42;
}
static_assert(collections());

constexpr bool formatting()
{
	if (std::format("{:>5}|{:*^7}|{:.3}", "计算", "abc", "算法") != " 计算|**abc**|算")
		return false;
	if (std::format("{0:>{1}.{2}f}|{0:<{1}.{2}g}", 3.125, 7, 2) != "   3.12|3.1    ")
		return false;
	if (std::format("{:0{}.{}f}", -1.25, 8, 2) != "-0001.25")
		return false;
	if (std::format("{:c} {:08p} {:^6}", 65, nullptr, true) != "A 0x000000  true ")
		return false;
	if (std::format("{:.0f},{:.0f},{:a},{:.0e},{:.3g}", 2.5, 3.5, 1.5, -0., 99.99) != "2,4,1.8p+0,-0e+00,100")
		return false;
#if __cplusplus > 202611L
	if (std::format("{} {}", -0., 1e5) != "-0e+00 100000")
		return false;
#else
	if (std::format("{} {}", -0., 1e5) != "-0 1e+05")
		return false;
#endif
	char buf[8]{};
	auto r = std::format_to_n(buf, 4, "{} {:04}", "abc", 7);
	auto z = std::format_to_n(buf + 4, -1, "{:.4g}", 1.25);
	if (r.out != buf + 4 || r.size != 8 || z.out != buf + 4 || z.size != 4 || std::string_view(buf) != "abc ")
		return false;
	if (std::formatted_size("{:.2f} {}", 3.125, "计算") != 11)
		return false;
	auto converted = std::to_chars(buf, buf + sizeof buf, 0.125);
	if (converted.ec != std::errc{} || std::string_view(buf, converted.ptr) != "0.125")
		return false;
	double value = 0;
	auto parsed = std::from_chars(buf, converted.ptr, value);
	return parsed.ec == std::errc{} && parsed.ptr == converted.ptr && value == 0.125;
}
static_assert(formatting());
constexpr bool strings()
{
	std::string s = "hello";
	s.reserve(24);
	s.insert(0, 1, '?').replace(0, 1, "");
	s.insert(1, s);
	if (s != "hhelloello" || s.rfind("ell") != 6)
		return false;
	s.erase(1, 5).replace(1, 2, s.data() + 2, 3);
	if (s != "hllolo" || s[6] || !s.starts_with('h') || !s.ends_with('o') || !s.contains('l'))
		return false;
	if (s.find_first_of("xzlo") != 1 || s.find_last_of('l') != 4 || s.find_first_not_of("hl") != 3 ||
		s.find_last_not_of('o') != 4)
		return false;
	if (s.compare(3, 3, "olo") != 0 || s.compare(1, 2, "ell", 1, 2) != 0)
		return false;
	auto first = s.erase(s.begin() + 1, s.end());
	if (first != s.end() || s != "h")
		return false;
	s.append_range("elp"sv);
	auto after = s.insert_range(s.end(), "!!"sv);
	if (*after != '!' || s != "help!!")
		return false;
	s.replace_with_range(s.begin(), s.begin() + 4, "ok"sv);
	s.insert(s.begin(), { '!', '?' });
	if (std::erase(s, '!') != 3 || std::erase_if(s, [](char c) { return c == '?'; }) != 1 || s != "ok")
		return false;
	std::basic_string t(std::from_range, s | std::views::reverse);
	if (t != "ko")
		return false;
	t.assign_range(std::views::iota(65, 69) | std::views::transform([](int n) { return char(n); }));
	if (t != "ABCD" || *t.rbegin() != 'D')
		return false;
	t.resize_and_overwrite(10, [](char* p, std::size_t n) {
		for (std::size_t i = 4; i < n; ++i)
			p[i] = '-';
		return n - 2;
	});
	if (t != "ABCD----" || t[8])
		return false;
	t.resize_and_overwrite(0, [](char*, std::size_t n) { return n; });
	if (!t.empty() || t.c_str()[0])
		return false;
	t.assign("abcdef", 6).assign(2, '!').append(s, 1);
	char text[4]{};
	return t.copy(text, 3) == 3 && std::string_view(text) == "!!k" && std::string(s, 1) == "k";
}
static_assert(strings());

struct Base
{
	int id = 31;
};
struct Tracked : Base, std::enable_shared_from_this<Tracked>
{
	int& count;
	constexpr explicit Tracked(int& count) : count(count) { ++count; }
	constexpr ~Tracked() { --count; }
};

template<class T>
struct TrackingAllocator
{
	using value_type = T;
	int& blocks;
	constexpr explicit TrackingAllocator(int& blocks) : blocks(blocks) {}
	template<class U>
	constexpr TrackingAllocator(const TrackingAllocator<U>& other) : blocks(other.blocks)
	{}
	constexpr T* allocate(std::size_t n)
	{
		++blocks;
		return std::allocator<T>{}.allocate(n);
	}
	constexpr void deallocate(T* p, std::size_t n)
	{
		--blocks;
		std::allocator<T>{}.deallocate(p, n);
	}
};

constexpr bool ownership()
{
	int alive = 0, blocks = 0;
	std::weak_ptr<Tracked> weak;
	{
		auto a = std::allocate_shared<Tracked>(TrackingAllocator<Tracked>(blocks), alive);
		if (!a || a.use_count() != 1 || alive != 1 || blocks != 1)
			return false;
		weak = a->weak_from_this();
		auto b = a->shared_from_this();
		if (!b || !b.owner_equal(a) || weak.expired() || b.use_count() != 2)
			return false;
		std::shared_ptr<int> alias(a, &a->id);
		std::shared_ptr<const Base> base = std::move(b);
		std::weak_ptr<const Base> observer = weak;
		if (b || base->id != 31 || !observer.owner_equal(alias) || *alias != 31)
			return false;
		a.reset();
		if (weak.use_count() != 2 || !weak.lock())
			return false;
		std::shared_ptr<void> erased = std::move(alias);
		if (alias || erased.use_count() != 2)
			return false;
	}
	if (alive || !weak.expired() || weak.lock() || blocks != 1)
		return false;
	weak.reset();
	if (blocks)
		return false;
	std::shared_ptr<Tracked> owned(std::make_unique<Tracked>(alive));
	if (owned->shared_from_this() != owned || alive != 1)
		return false;
	owned.reset();
	if (alive != 0)
		return false;
	std::shared_ptr<int[]> many = std::make_shared<int[4]>(3);
	std::weak_ptr<int[]> view = many;
	if (view.lock()[0] != 3 || view.lock()[3] != 3)
		return false;
	many = std::make_shared<int[]>(8);
	if (many[6] != 0 || !view.expired())
		return false;
	auto number = std::make_unique_for_overwrite<int>();
	*number = 10;
	auto values = std::make_shared_for_overwrite<int[]>(4);
	values[3] = *number;
	auto allocation = std::allocator<int>{}.allocate_at_least(8);
	auto n = allocation.count;
	std::allocator<int>{}.deallocate(allocation.ptr, n);
	return *number == 10 && n >= 8 && values[3] == 10;
}
static_assert(ownership());

struct Deleter
{
	int* counter;
	void operator()(int* p) const
	{
		++*counter;
		delete p;
	}
};
bool owners()
{
	int calls = 0;
	{
		std::shared_ptr<int> a(new int(17), Deleter{ &calls });
		auto b = std::static_pointer_cast<const int>(a);
		if (*b != 17 || a.owner_before(b) || b.owner_before(a) || a.owner_hash() != b.owner_hash() ||
			std::get_deleter<Deleter>(b)->counter != &calls || std::get_deleter<int>(b))
			return false;
		std::shared_ptr<int> empty(nullptr, Deleter{ &calls });
		if (empty || empty.use_count() != 1 || empty.owner_equal(a))
			return false;
	}
	if (calls != 2)
		return false;
	struct Left
	{
		int x = 1;
	};
	struct Right
	{
		int y = 2;
	};
	struct Derived : Left, virtual Right
	{};
	auto p = std::make_shared<Derived>();
	std::weak_ptr<Derived> weak = p;
	std::weak_ptr<Right> q = weak;
	if (q.lock()->y != 2)
		return false;
	p.reset();
	std::weak_ptr<Right> after = weak;
	return after.expired() && after.owner_equal(q);
}

// Check every prefix/suffix overlap, including copies of the old terminator.
bool overlapping_strings()
{
	constexpr char raw[] = "12345678";
	for (int reserved = 0; reserved < 2; ++reserved)
		for (std::size_t from = 0; from <= 8; ++from)
			for (std::size_t count = 0; count <= 9 - from; ++count)
				for (std::size_t to = 0; to <= 8; ++to)
					for (std::size_t remove = 0; remove <= 9; ++remove)
					{
						std::string s(raw);
						if (reserved)
							s.reserve(40);
						else
							s.shrink_to_fit();
						s.replace(to, remove, s.data() + from, count);
						if (s.size() != to + count + 8 - std::min(to + remove, std::size_t(8)) || s.c_str()[s.size()])
							return false;
						std::size_t i = 0;
						for (; i < to; ++i)
							if (s[i] != raw[i])
								return false;
						for (std::size_t j = 0; j < count; ++j)
							if (s[i++] != raw[from + j])
								return false;
						for (std::size_t j = to + remove; j < 8; ++j)
							if (s[i++] != raw[j])
								return false;
					}
	return true;
}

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
	Element& operator=(Element&& other) noexcept
	{
		n = other.n;
		other.n = -1;
		return *this;
	}
	~Element() { --alive; }
};

void handler()
{}

int main()
{
	if (!constants() || !iterators() || !changes() || !collections() || !formatting() || !strings() ||
		!overlapping_strings() || !ownership() || !owners())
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
	{
		std::vector<Element> elements;
		for (int i = 0; i < 4; ++i)
			elements.emplace_back(i);
		elements.reserve(8);
		elements.emplace(elements.cbegin() + 1, elements.back());
		elements.insert(elements.cbegin() + 2, 3, elements.back());
		if (Element::alive != 8 || elements[1].n != 3 || elements[2].n != 3 || elements[4].n != 3 ||
			elements[5].n != 1 || elements.back().n != 3)
			return 15;
		elements.insert(elements.cbegin() + 5, 2, elements.back());
		if (Element::alive != 10 || elements[6].n != 3 || elements[7].n != 1)
			return 16;
	}
	if (Element::alive)
		return 5;

	std::vector<std::unique_ptr<int>> ptrs;
	for (int i = 0; i < 65; ++i)
		ptrs.push_back(std::make_unique<int>(i));
	ptrs.erase(ptrs.begin(), ptrs.begin() + 43);
	if (*ptrs.front() != 43 || *ptrs.back() != 64)
		return 6;
	ptrs.insert(ptrs.begin() + 2, std::make_unique<int>(100));
	std::unique_ptr<int> extra[2]{ std::make_unique<int>(81), std::make_unique<int>(82) };
	ptrs.insert(ptrs.begin(), std::make_move_iterator(extra), std::make_move_iterator(extra + 2));
	if (extra[0] || extra[1] || *ptrs.front() != 81 || *ptrs[1] != 82 || *ptrs[4] != 100)
		return 17;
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
