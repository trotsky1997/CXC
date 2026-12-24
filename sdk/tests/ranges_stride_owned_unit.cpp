// SPDX-License-Identifier: Apache-2.0
#include <ranges>
#if __has_include(<cx/ranges_stride.hpp>)
#include <cx/ranges_stride.hpp>
#endif

#include <array>
#include <cassert>
#include <cstddef>
#include <forward_list>
#include <iterator>
#include <type_traits>
#include <utility>

namespace {
struct bounded_sentinel
{
    std::size_t count{};
};

struct bounded_input_iter
{
    using iterator_concept = std::input_iterator_tag;
    using value_type = int;
    using difference_type = std::ptrdiff_t;

    const int* data{};
    std::size_t index{};
    std::size_t count{};

    bounded_input_iter() = default;
    bounded_input_iter(const int* d, std::size_t i, std::size_t c)
        : data(d), index(i), count(c) {}
    bounded_input_iter(const bounded_input_iter&) = delete;
    bounded_input_iter& operator=(const bounded_input_iter&) = delete;
    bounded_input_iter(bounded_input_iter&&) = default;
    bounded_input_iter& operator=(bounded_input_iter&&) = default;

    int operator*() const
    {
        assert(index < count);
        return data[index];
    }

    bounded_input_iter& operator++()
    {
        assert(index < count);
        ++index;
        return *this;
    }

    void operator++(int)
    {
        ++*this;
    }

    friend bool operator==(const bounded_input_iter& it, bounded_sentinel s)
    {
        return it.index == s.count;
    }
};

struct bounded_input_range : std::ranges::view_base
{
    const int* data{};
    std::size_t count{};

    bounded_input_iter begin() const { return {data, 0, count}; }
    bounded_sentinel end() const { return {count}; }
};

struct bounded_forward_iter
{
    using iterator_concept = std::forward_iterator_tag;
    using iterator_category = std::forward_iterator_tag;
    using value_type = int;
    using difference_type = std::ptrdiff_t;

    const int* data{};
    std::size_t index{};
    std::size_t count{};

    bounded_forward_iter() = default;
    bounded_forward_iter(const int* d, std::size_t i, std::size_t c)
        : data(d), index(i), count(c) {}

    const int& operator*() const
    {
        assert(index < count);
        return data[index];
    }

    bounded_forward_iter& operator++()
    {
        assert(index < count);
        ++index;
        return *this;
    }

    bounded_forward_iter operator++(int)
    {
        auto old = *this;
        ++*this;
        return old;
    }

    friend bool operator==(const bounded_forward_iter& a, const bounded_forward_iter& b)
    {
        return a.data == b.data && a.index == b.index;
    }

    friend bool operator==(const bounded_forward_iter& it, bounded_sentinel s)
    {
        return it.index == s.count;
    }
};

struct bounded_forward_range : std::ranges::view_base
{
    const int* data{};
    std::size_t count{};

    bounded_forward_iter begin() const { return {data, 0, count}; }
    bounded_sentinel end() const { return {count}; }
};

constexpr bool contiguous_striding()
{
    std::array<int, 7> values{1, 2, 3, 4, 5, 6, 7};
    auto strided = values | std::views::stride(3);
    static_assert(std::ranges::forward_range<decltype(strided)>);
    static_assert(std::ranges::sized_range<decltype(strided)>);
    static_assert(std::ranges::common_range<decltype(strided)>);
    if (strided.size() != 3 || strided.stride() != 3)
        return false;

    auto it = strided.begin();
    *it = 10;
    auto prev = it++;
    if (*prev != 10 || values[0] != 10)
        return false;
    if (*it != 4)
        return false;
    ++it;
    if (*it != 7)
        return false;
    ++it;
    if (it != strided.end())
        return false;

    const auto& cstrided = strided;
    auto cit = cstrided.begin();
    if (*cit != 10)
        return false;
    return strided.begin() != cstrided.end();
}
static_assert(contiguous_striding());

constexpr bool constexpr_boundaries()
{
    std::array<int, 0> empty{};
    auto none = empty | std::views::stride(2);
    if (!none.empty() || none.size() != 0 || none.begin() != none.end())
        return false;

    std::array<int, 2> pair{8, 9};
    auto wide = pair | std::views::stride(5);
    if (wide.size() != 1)
        return false;
    auto wit = wide.begin();
    if (*wit != 8 || ++wit != wide.end())
        return false;

    auto exact = pair | std::views::stride(2);
    if (exact.size() != 1)
        return false;
    auto eit = exact.begin();
    if (*eit != 8 || ++eit != exact.end())
        return false;

    auto single = pair | std::views::stride(1);
    if (single.size() != 2)
        return false;
    auto sit = single.begin();
    if (*sit != 8 || *++sit != 9 || ++sit != single.end())
        return false;
    return true;
}
static_assert(constexpr_boundaries());

void forward_list_striding()
{
    std::forward_list<int> values{4, 5, 6, 7, 8};
    auto strided = std::views::stride(values, 2);
    static_assert(std::ranges::forward_range<decltype(strided)>);
    static_assert(!std::ranges::sized_range<decltype(strided)>);
    static_assert(!std::ranges::common_range<decltype(strided)>);

    auto it = strided.begin();
    auto copy = it;
    assert(*it == 4);
    ++it;
    assert(*it == 6);
    assert(*copy == 4);
    ++it;
    assert(*it == 8);
    ++it;
    assert(it == strided.end());

    auto partial = values | std::views::stride(3);
    auto pit = partial.begin();
    assert(*pit == 4);
    ++pit;
    assert(*pit == 7);
    ++pit;
    assert(pit == partial.end());

    std::forward_list<int> empty{};
    auto none = empty | std::views::stride(3);
    assert(none.empty());
    assert(none.begin() == none.end());
}

void input_sentinel_bounds()
{
    constexpr std::array<int, 5> partial_data{10, 20, 30, 40, 50};
    auto partial = bounded_input_range{partial_data.data(), partial_data.size()} | std::views::stride(3);
    static_assert(std::ranges::input_range<decltype(partial)>);
    static_assert(!std::ranges::forward_range<decltype(partial)>);
    static_assert(!std::ranges::common_range<decltype(partial)>);
    static_assert(!std::ranges::sized_range<decltype(partial)>);

    auto it = partial.begin();
    assert(it != partial.end());
    assert(*it == 10);
    it++;
    assert(it != partial.end());
    assert(*it == 40);
    ++it;
    assert(it == partial.end());

    constexpr std::array<int, 6> exact_data{1, 2, 3, 4, 5, 6};
    auto exact = std::views::stride(bounded_input_range{exact_data.data(), exact_data.size()}, 3);
    auto eit = exact.begin();
    assert(*eit == 1);
    ++eit;
    assert(*eit == 4);
    ++eit;
    assert(eit == exact.end());

    auto wide = bounded_input_range{partial_data.data(), 2} | std::views::stride(5);
    auto wit = wide.begin();
    assert(*wit == 10);
    ++wit;
    assert(wit == wide.end());

    auto empty = bounded_input_range{nullptr, 0} | std::views::stride(3);
    assert(empty.begin() == empty.end());
}

void forward_sentinel_bounds()
{
    constexpr std::array<int, 5> data{11, 22, 33, 44, 55};
    auto view = bounded_forward_range{data.data(), data.size()} | std::views::stride(2);
    static_assert(std::ranges::forward_range<decltype(view)>);
    static_assert(!std::ranges::common_range<decltype(view)>);

    auto it = view.begin();
    assert(*it == 11);
    ++it;
    assert(*it == 33);
    ++it;
    assert(*it == 55);
    ++it;
    assert(it == view.end());

    auto partial = bounded_forward_range{data.data(), data.size()} | std::views::stride(3);
    auto pit = partial.begin();
    assert(*pit == 11);
    ++pit;
    assert(*pit == 44);
    ++pit;
    assert(pit == partial.end());

    auto empty = bounded_forward_range{nullptr, 0} | std::views::stride(2);
    assert(empty.empty());
    assert(empty.begin() == empty.end());
}

void owned_and_composed()
{
    auto owned = std::views::all(std::array<int, 6>{2, 4, 6, 8, 10, 12}) | std::views::stride(2);
    assert(owned.size() == 3);
    int sum = 0;
    for (int value : owned)
        sum += value;
    assert(sum == 18);

    auto adapted = std::views::iota(1, 8)
        | std::views::filter([](int x) { return x % 2 == 1; })
        | std::views::stride(2);
    auto it = adapted.begin();
    assert(*it == 1);
    ++it;
    assert(*it == 5);
    ++it;
    assert(it == adapted.end());
}
}

int main()
{
    assert(contiguous_striding());
    assert(constexpr_boundaries());
    forward_list_striding();
    input_sentinel_bounds();
    forward_sentinel_bounds();
    owned_and_composed();
}
