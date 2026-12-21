#include <ranges>
#include <concepts>
#include <utility>

static_assert(__cpp_lib_any_view == 202611L);

namespace rg = std::ranges;
using O = rg::any_view_options;

struct End {
    int* last = nullptr;
};

struct Cursor {
    using iterator_concept = std::input_iterator_tag;
    using difference_type = short;
    using value_type = int;

    int* current;
    int* moves;
    constexpr Cursor(int* p, int* n) : current(p), moves(n) {}
    Cursor(const Cursor&) = delete;
    Cursor& operator=(const Cursor&) = delete;
    constexpr Cursor(Cursor&&) = default;
    constexpr Cursor& operator=(Cursor&&) = default;
    constexpr int& operator*() const { return *current; }
    constexpr Cursor& operator++() { ++current; return *this; }
    constexpr void operator++(int) { ++*this; }
    friend constexpr bool operator==(const Cursor& c, End e) {
        return c.current == e.last;
    }
    friend constexpr int&& iter_move(const Cursor& c) {
        ++*c.moves;
        return std::move(*c.current);
    }
};

struct SinglePass : rg::view_interface<SinglePass> {
    int* current;
    int* moves;
    constexpr SinglePass(int* p, int* n) : current(p), moves(n) {}
    SinglePass(const SinglePass&) = delete;
    SinglePass& operator=(const SinglePass&) = delete;
    constexpr SinglePass(SinglePass&&) = default;
    constexpr SinglePass& operator=(SinglePass&&) = default;
    constexpr Cursor begin() { return Cursor(current, moves); }
    constexpr End end() { return {current + 3}; }
};

using Stream = rg::any_view<int, O::input, int&, int&&, short>;
static_assert(rg::view<SinglePass> && rg::input_range<SinglePass>);
static_assert(!std::default_initializable<Cursor> && !std::copyable<Cursor>);
static_assert(rg::input_range<Stream> && !rg::forward_range<Stream>);
static_assert(!std::copyable<Stream> && !std::copyable<rg::iterator_t<Stream>>);
static_assert(std::same_as<rg::range_difference_t<Stream>, short>);
static_assert(std::constructible_from<Stream, SinglePass>);
static_assert(!std::constructible_from<rg::any_view<int, O::forward>, SinglePass>);
static_assert(!std::constructible_from<Stream, int(&)[3]>);

constexpr bool single_pass(int first) {
    int data[] = {first, 4, 5};
    int moves = 0;
    Stream source(SinglePass(data, &moves));
    Stream stream(std::move(source));
    if (source.begin() != source.end()) return false;
    auto cursor = stream.begin();
    if (rg::iter_move(cursor) != first || moves != 1) return false;
    cursor++;
    *cursor = 9;
    auto last = std::move(cursor);
    ++last;
    return *last == 5 && ++last == stream.end() && data[1] == 9;
}

static_assert(single_pass(3));
int main(int argc, char**) { return !single_pass(argc); }
