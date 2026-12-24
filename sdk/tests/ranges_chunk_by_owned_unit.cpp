// SPDX-License-Identifier: Apache-2.0
#include <ranges>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <forward_list>
#include <functional>
#include <iterator>
#include <memory>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
constexpr bool contiguous_and_bidirectional()
{
    std::array<int, 7> values{1, 1, 2, 3, 3, 3, 1};
    auto chunks = values | std::views::chunk_by(std::equal_to<>{});
    static_assert(std::ranges::forward_range<decltype(chunks)>);
    static_assert(std::ranges::bidirectional_range<decltype(chunks)>);
    static_assert(std::ranges::common_range<decltype(chunks)>);
    static_assert(!std::ranges::sized_range<decltype(chunks)>);
    static_assert(!std::ranges::borrowed_range<decltype(chunks)>);

    if (chunks.empty()) return false;
    if (*chunks.front().begin() != 1 || *chunks.back().begin() != 1) return false;

    auto it = chunks.begin();
    auto first = *it;
    if (std::ranges::size(first) != 2 || *first.begin() != 1) return false;

    auto previous = it++;
    if (*(*previous).begin() != 1) return false;
    auto second = *it;
    if (std::ranges::size(second) != 1 || *second.begin() != 2) return false;
    *second.begin() = 20;
    if (values[2] != 20) return false;

    ++it;
    auto third = *it;
    if (std::ranges::size(third) != 3 || *third.begin() != 3) return false;

    auto before_decrement = it--;
    if (*(*before_decrement).begin() != 3 || *(*it).begin() != 20) return false;

    ++it;
    ++it;
    auto fourth = *it;
    if (std::ranges::size(fourth) != 1 || *fourth.begin() != 1) return false;

    ++it;
    if (it != chunks.end()) return false;
    --it;
    return *(*it).begin() == 1;
}
static_assert(contiguous_and_bidirectional());

constexpr bool asymmetric_bidirectional()
{
    std::array<int, 6> values{5, 1, 3, 2, 4, 4};
    auto chunks = std::views::chunk_by(values, std::less<>{});

    auto it = chunks.begin();
    if (std::ranges::size(*it) != 1 || *(*it).begin() != 5) return false;
    ++it;
    if (std::ranges::size(*it) != 2 || *(*it).begin() != 1 || *std::ranges::next((*it).begin()) != 3) return false;
    ++it;
    if (std::ranges::size(*it) != 2 || *(*it).begin() != 2 || *std::ranges::next((*it).begin()) != 4) return false;
    ++it;
    if (std::ranges::size(*it) != 1 || *(*it).begin() != 4) return false;
    ++it;
    if (it != chunks.end()) return false;

    --it;
    if (std::ranges::size(*it) != 1 || *(*it).begin() != 4) return false;
    --it;
    if (std::ranges::size(*it) != 2 || *(*it).begin() != 2) return false;
    --it;
    if (std::ranges::size(*it) != 2 || *(*it).begin() != 1) return false;
    --it;
    if (std::ranges::size(*it) != 1 || *(*it).begin() != 5) return false;
    return it == chunks.begin();
}
static_assert(asymmetric_bidirectional());

void forward_only_list()
{
    std::forward_list<int> values{1, 2, 4, 5, 6, 8};
    auto chunks = std::views::chunk_by(values, [](int a, int b) { return b - a == 1; });
    static_assert(std::ranges::forward_range<decltype(chunks)>);
    static_assert(!std::ranges::bidirectional_range<decltype(chunks)>);
    static_assert(std::ranges::common_range<decltype(chunks)>);

    auto it = chunks.begin();
    auto copy = it;
    ++it;
    assert(std::ranges::distance(*copy) == 2);
    assert(*(*copy).begin() == 1);
    assert(std::ranges::distance(*it) == 3);
    assert(*(*it).begin() == 4);
    ++it;
    assert(std::ranges::distance(*it) == 1);
    assert(*(*it).begin() == 8);
    ++it;
    assert(it == chunks.end());
}

struct zero_terminated_range {
    struct sentinel {};

    struct iterator {
        using difference_type = std::ptrdiff_t;
        using value_type = int;
        const int* ptr = nullptr;

        const int& operator*() const { return *ptr; }
        iterator& operator++() { ++ptr; return *this; }
        iterator operator++(int) { auto old = *this; ++ptr; return old; }
        bool operator==(const iterator&) const = default;
        friend bool operator==(const iterator& it, sentinel) { return *it.ptr == 0; }
    };

    const int* data = nullptr;
    iterator begin() const { return iterator{data}; }
    sentinel end() const { return {}; }
};

void sentinel_terminated_ranges()
{
    const int raw[] = {1, 1, 2, 0, 99, 99};
    zero_terminated_range seq{raw};
    auto chunks = seq | std::views::chunk_by(std::equal_to<>{});
    static_assert(std::ranges::forward_range<decltype(chunks)>);
    static_assert(!std::ranges::common_range<decltype(chunks)>);

    std::vector<std::vector<int>> collected;
    for (auto chunk : chunks) {
        collected.emplace_back(chunk.begin(), chunk.end());
    }
    assert(collected.size() == 2);
    assert((collected[0] == std::vector<int>{1, 1}));
    assert((collected[1] == std::vector<int>{2}));

    const int empty_raw[] = {0, 42};
    zero_terminated_range empty_seq{empty_raw};
    int calls = 0;
    auto empty_chunks = std::views::chunk_by(empty_seq, [&calls](int a, int b) {
        ++calls;
        return a == b;
    });
    assert(empty_chunks.empty());
    assert(empty_chunks.begin() == empty_chunks.end());
    assert(calls == 0);
}

void empty_and_boundaries()
{
    int calls = 0;
    auto counting_eq = [&calls](int a, int b) {
        ++calls;
        return a == b;
    };

    std::array<int, 0> empty{};
    auto none = empty | std::views::chunk_by(counting_eq);
    assert(none.empty());
    assert(none.begin() == none.end());
    assert(calls == 0);

    std::array<int, 1> single{7};
    auto one = single | std::views::chunk_by(counting_eq);
    assert(!one.empty());
    auto it = one.begin();
    assert(std::ranges::size(*it) == 1 && *(*it).begin() == 7);
    assert(++it == one.end());
    assert(calls == 0);

    std::array<int, 4> same{5, 5, 5, 5};
    auto whole = same | std::views::chunk_by(std::equal_to<>{});
    assert(std::ranges::distance(whole) == 1);
    assert(std::ranges::size(whole.front()) == 4);

    std::array<int, 4> distinct{1, 2, 3, 4};
    auto singles = distinct | std::views::chunk_by(std::equal_to<>{});
    assert(std::ranges::distance(singles) == 4);
    for (auto chunk : singles)
        assert(std::ranges::size(chunk) == 1);

    std::ranges::chunk_by_view<std::ranges::empty_view<int>, std::equal_to<>> defaulted;
    assert(defaulted.empty());
}

void owning_and_borrowed_lifetimes()
{
    auto owned = std::vector<int>{1, 1, 2, 2, 2} | std::views::chunk_by(std::equal_to<>{});
    assert(!owned.empty());
    auto moved = std::move(owned);
    std::vector<std::vector<int>> out;
    for (auto chunk : moved)
        out.emplace_back(chunk.begin(), chunk.end());
    assert(out.size() == 2);
    assert((out[0] == std::vector<int>{1, 1}));
    assert((out[1] == std::vector<int>{2, 2, 2}));

    std::array<int, 4> raw{4, 4, 9, 9};
    auto borrowed_chunks = std::span<int>(raw) | std::views::chunk_by(std::equal_to<>{});
    static_assert(!std::ranges::borrowed_range<decltype(borrowed_chunks)>);
    *borrowed_chunks.front().begin() = 40;
    assert(raw[0] == 40 && raw[1] == 40);
}

struct move_only_view : std::ranges::view_interface<move_only_view> {
    std::vector<int> data;

    move_only_view() = default;
    explicit move_only_view(std::vector<int> values) : data(std::move(values)) {}
    move_only_view(const move_only_view&) = delete;
    move_only_view& operator=(const move_only_view&) = delete;
    move_only_view(move_only_view&&) = default;
    move_only_view& operator=(move_only_view&&) = default;

    auto begin() { return data.begin(); }
    auto end() { return data.end(); }
};

void move_only_range_and_predicate()
{
    static_assert(std::ranges::view<move_only_view>);
    static_assert(!std::copyable<move_only_view>);

    move_only_view view(std::vector<int>{1, 2, 5, 6, 10});
    auto pred = [limit = std::make_unique<int>(1)](int a, int b) {
        return (b - a) <= *limit;
    };

    auto chunks = std::move(view) | std::views::chunk_by(std::move(pred));
    static_assert(std::ranges::view<decltype(chunks)>);
    static_assert(std::ranges::forward_range<decltype(chunks)>);
    static_assert(!std::copyable<decltype(chunks)>);

    decltype(chunks) moved_chunks = std::move(chunks);
    chunks = std::move(moved_chunks);

    std::vector<std::vector<int>> groups;
    for (auto chunk : chunks)
        groups.emplace_back(chunk.begin(), chunk.end());
    assert(groups.size() == 3);
    assert((groups[0] == std::vector<int>{1, 2}));
    assert((groups[1] == std::vector<int>{5, 6}));
    assert((groups[2] == std::vector<int>{10}));

    auto recovered = std::move(chunks).base();
    assert(recovered.data.size() == 5);

    std::vector<int> source{1, 2, 10, 11, 12};
    auto piped = source
        | std::views::filter([](int x) { return x != 10; })
        | std::views::chunk_by([cap = std::make_unique<int>(1)](int a, int b) { return (b - a) <= *cap; });
    assert(std::ranges::distance(piped) == 2);
}
}

int main()
{
    assert(contiguous_and_bidirectional());
    assert(asymmetric_bidirectional());
    forward_only_list();
    sentinel_terminated_ranges();
    empty_and_boundaries();
    owning_and_borrowed_lifetimes();
    move_only_range_and_predicate();
}
