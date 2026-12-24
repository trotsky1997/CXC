// SPDX-License-Identifier: Apache-2.0
#include <ranges>

#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <forward_list>
#include <iterator>
#include <ranges>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
struct Sentinel {
    int stop_value;
};

struct NullTermForwardIter {
    using iterator_category = std::forward_iterator_tag;
    using iterator_concept = std::forward_iterator_tag;
    using value_type = int;
    using difference_type = std::ptrdiff_t;

    const int* ptr = nullptr;

    constexpr NullTermForwardIter() = default;
    constexpr explicit NullTermForwardIter(const int* p) : ptr(p) {}

    constexpr const int& operator*() const { return *ptr; }
    constexpr const int* operator->() const { return ptr; }

    constexpr NullTermForwardIter& operator++()
    {
        ++ptr;
        return *this;
    }

    constexpr NullTermForwardIter operator++(int)
    {
        auto tmp = *this;
        ++*this;
        return tmp;
    }

    friend constexpr bool operator==(const NullTermForwardIter& a, const NullTermForwardIter& b) = default;
    friend constexpr bool operator==(const NullTermForwardIter& it, Sentinel s)
    {
        return it.ptr == nullptr || *it.ptr == s.stop_value;
    }
};

struct NullTermForwardRange {
    const int* data = nullptr;
    int stop_value = -1;

    constexpr NullTermForwardIter begin() const { return NullTermForwardIter{data}; }
    constexpr Sentinel end() const { return Sentinel{stop_value}; }
};

static_assert(std::forward_iterator<NullTermForwardIter>);
static_assert(std::sentinel_for<Sentinel, NullTermForwardIter>);
static_assert(std::ranges::forward_range<NullTermForwardRange>);
static_assert(!std::ranges::common_range<NullTermForwardRange>);
static_assert(!std::ranges::sized_range<NullTermForwardRange>);

using LvalueChunk = decltype(std::declval<std::vector<int>&>() | std::views::chunk(2));
using ConstLvalueChunk = decltype(std::declval<const std::vector<int>&>() | std::views::chunk(2));
using OwnedChunk = decltype(std::vector<int>{1, 2, 3} | std::views::chunk(2));
using SentinelChunk = decltype(std::declval<NullTermForwardRange&>() | std::views::chunk(2));

static_assert(std::same_as<LvalueChunk, std::ranges::chunk_view<std::ranges::ref_view<std::vector<int>>>>);
static_assert(std::same_as<ConstLvalueChunk, std::ranges::chunk_view<std::ranges::ref_view<const std::vector<int>>>>);
static_assert(std::same_as<OwnedChunk, std::ranges::chunk_view<std::ranges::owning_view<std::vector<int>>>>);
static_assert(std::ranges::view<LvalueChunk>);
static_assert(std::ranges::forward_range<LvalueChunk>);
static_assert(std::ranges::sized_range<LvalueChunk>);
static_assert(std::ranges::common_range<LvalueChunk>);
static_assert(std::ranges::view<OwnedChunk>);
static_assert(std::ranges::forward_range<OwnedChunk>);
static_assert(std::ranges::sized_range<OwnedChunk>);
static_assert(std::ranges::view<SentinelChunk>);
static_assert(std::ranges::forward_range<SentinelChunk>);
static_assert(!std::ranges::common_range<SentinelChunk>);
static_assert(!std::ranges::sized_range<SentinelChunk>);
static_assert(std::same_as<decltype(std::declval<SentinelChunk&>().end()), std::default_sentinel_t>);
static_assert(std::convertible_to<
    std::ranges::iterator_t<LvalueChunk>,
    std::ranges::iterator_t<const LvalueChunk>>);

constexpr bool test_constexpr_chunk()
{
    constexpr std::array<int, 5> arr{1, 2, 3, 4, 5};
    auto cv = arr | std::views::chunk(2);
    if (cv.size() != 3 || cv.empty())
        return false;

    const int expected[3][2] = {{1, 2}, {3, 4}, {5, 0}};
    const int expected_len[3] = {2, 2, 1};
    int ci = 0;
    for (auto chunk : cv)
    {
        int ei = 0;
        for (int val : chunk)
        {
            if (ci >= 3 || ei >= 2 || val != expected[ci][ei])
                return false;
            ++ei;
        }
        if (ei != expected_len[ci])
            return false;
        ++ci;
    }
    return ci == 3;
}

static_assert(test_constexpr_chunk());

template<class R>
std::vector<std::vector<int>> collect_chunks(R&& r)
{
    std::vector<std::vector<int>> out;
    for (auto chunk : r)
    {
        std::vector<int> part;
        for (int v : chunk)
            part.push_back(v);
        out.push_back(std::move(part));
    }
    return out;
}

void test_caller_owned_and_sizes()
{
    std::vector<int> vec{1, 2, 3, 4, 5};
    auto cv = vec | std::views::chunk(2);
    assert(cv.size() == 3);
    assert(!cv.empty());

    auto chunks = collect_chunks(cv);
    assert((chunks == std::vector<std::vector<int>>{{1, 2}, {3, 4}, {5}}));

    for (auto chunk : cv)
    {
        for (int& x : chunk)
            x *= 10;
    }
    assert((vec == std::vector<int>{10, 20, 30, 40, 50}));

    std::vector<int> exact{1, 2, 3, 4};
    auto cv_exact = std::views::chunk(exact, 2);
    assert(cv_exact.size() == 2);
    assert((collect_chunks(cv_exact) == std::vector<std::vector<int>>{{1, 2}, {3, 4}}));

    auto cv_one = exact | std::views::chunk(1);
    assert(cv_one.size() == 4);
    assert((collect_chunks(cv_one) == std::vector<std::vector<int>>{{1}, {2}, {3}, {4}}));

    auto cv_large = exact | std::views::chunk(10);
    assert(cv_large.size() == 1);
    assert((collect_chunks(cv_large) == std::vector<std::vector<int>>{{1, 2, 3, 4}}));
}

void test_self_owned_rvalue()
{
    auto cv = std::vector<int>{7, 8, 9, 10, 11} | std::views::chunk(2);
    auto moved = std::move(cv);
    assert(moved.size() == 3);
    assert((collect_chunks(moved) == std::vector<std::vector<int>>{{7, 8}, {9, 10}, {11}}));

    std::ranges::chunk_view direct(std::vector<int>{1, 2, 3}, 2);
    assert(direct.size() == 2);
    assert((collect_chunks(direct) == std::vector<std::vector<int>>{{1, 2}, {3}}));
}

void test_forward_multipass_and_sentinel()
{
    std::forward_list<int> fl{1, 2, 3, 4, 5};
    auto cv = fl | std::views::chunk(2);

    auto it1 = cv.begin();
    auto it2 = it1;
    ++it1;
    assert(it1 != it2);
    assert(it1 != cv.end());
    assert(it1 != std::default_sentinel);

    std::vector<int> first_copy;
    for (int v : *it2)
        first_copy.push_back(v);
    assert((first_copy == std::vector<int>{1, 2}));

    std::vector<int> second;
    for (int v : *it1)
        second.push_back(v);
    assert((second == std::vector<int>{3, 4}));

    ++it1;
    std::vector<int> third;
    for (int v : *it1)
        third.push_back(v);
    assert((third == std::vector<int>{5}));

    ++it1;
    assert(it1 == cv.end());
    assert(it1 == std::default_sentinel);

    const int raw[] = {4, 5, 6, 7, 8, -1};
    NullTermForwardRange ntr{raw, -1};
    auto ntr_chunks = ntr | std::views::chunk(3);
    assert((collect_chunks(ntr_chunks) == std::vector<std::vector<int>>{{4, 5, 6}, {7, 8}}));
}

void test_lazy_evaluation()
{
    int eval_count = 0;
    std::vector<int> src{1, 2, 3, 4, 5};
    auto transformed = src | std::views::transform([&](int x) {
        ++eval_count;
        return x * 10;
    });
    auto cv = transformed | std::views::chunk(2);
    assert(eval_count == 0);

    auto it = cv.begin();
    assert(eval_count == 0);

    auto chunk0 = *it;
    assert(eval_count == 0);

    std::vector<int> vals0;
    for (int v : chunk0)
        vals0.push_back(v);
    assert((vals0 == std::vector<int>{10, 20}));
    assert(eval_count == 2);

    ++it;
    ++it;
    assert(eval_count == 2);

    std::vector<int> vals2;
    for (int v : *it)
        vals2.push_back(v);
    assert((vals2 == std::vector<int>{50}));
    assert(eval_count == 3);

    ++it;
    assert(it == cv.end());
    assert(eval_count == 3);
}

void test_empty_views_and_const()
{
    std::vector<int> empty_vec;
    auto cv_empty_vec = empty_vec | std::views::chunk(3);
    assert(cv_empty_vec.empty());
    assert(cv_empty_vec.size() == 0);
    assert(cv_empty_vec.begin() == cv_empty_vec.end());
    assert(cv_empty_vec.begin() == std::default_sentinel);

    auto cv_empty_view = std::views::empty<int> | std::views::chunk(2);
    assert(cv_empty_view.empty());
    assert(cv_empty_view.size() == 0);
    assert(cv_empty_view.begin() == cv_empty_view.end());

    std::ranges::chunk_view<std::ranges::empty_view<int>> cv_default;
    assert(cv_default.empty());
    assert(cv_default.size() == 0);
    assert(cv_default.begin() == cv_default.end());

    const int empty_raw[] = {-1};
    auto cv_empty_sent = NullTermForwardRange{empty_raw, -1} | std::views::chunk(2);
    assert(cv_empty_sent.empty());
    assert(cv_empty_sent.begin() == cv_empty_sent.end());
    assert(cv_empty_sent.begin() == std::default_sentinel);

    std::vector<int> data{1, 2, 3};
    auto cv_mut = data | std::views::chunk(2);
    const auto& cv_const = cv_mut;
    auto it = cv_mut.begin();
    auto cit = cv_const.begin();
    assert(it == cit);
    assert(cv_const.size() == 2);

    auto piped = data | std::views::chunk(2) | std::views::take(1);
    assert((collect_chunks(piped) == std::vector<std::vector<int>>{{1, 2}}));
}
}

int main()
{
    test_caller_owned_and_sizes();
    test_self_owned_rvalue();
    test_forward_multipass_and_sentinel();
    test_lazy_evaluation();
    test_empty_views_and_const();
    return 0;
}
