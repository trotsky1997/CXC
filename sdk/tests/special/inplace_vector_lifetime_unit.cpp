// SPDX-License-Identifier: Apache-2.0
#include <inplace_vector>
#include <memory>
#include <type_traits>
#include <cstdint>
#include "inplace_vector_test_support.hpp"
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
using inplace_unit::tracked;
using Zero = std::inplace_vector<inplace_unit::no_default, 0>;
static_assert(std::is_empty_v<Zero> && std::is_trivially_copyable_v<Zero>);
static_assert(std::is_trivially_default_constructible_v<Zero>);
static_assert(!std::is_copy_constructible_v<std::inplace_vector<std::unique_ptr<int>, 2>>);
static_assert(!std::is_constructible_v<std::optional<const int&>, int>);
constexpr bool empty_case() {
    Zero original;
    auto copy = original;
    copy.clear(); copy.resize(0); copy.reserve(0); copy.shrink_to_fit();
    copy.swap(original);
    return copy.empty() && copy.size() == 0 && copy.capacity() == 0
        && copy.data() == nullptr && copy.begin() == copy.end() && copy == original;
}
static_assert(empty_case());
int main() {
    expect(empty_case());
    {
        std::inplace_vector<tracked, 4> values;
        expect(tracked::live == 0);
        values.emplace_back(1); values.emplace_back(2); values.emplace_back(3);
        tracked::destroyed_count = 0;
        values.clear();
        expect(tracked::live == 0 && tracked::destroyed_count == 3);
        expect(tracked::destroyed[0] == 3 && tracked::destroyed[1] == 2 && tracked::destroyed[2] == 1);
        values.emplace_back(4); values.emplace_back(5);
        auto* address = values.data();
        auto moved = std::move(values);
        expect(moved.size() == 2 && moved[0].value == 4 && values.size() == 2);
        expect(values[0].value == -1 && tracked::live == 4 && values.data() == address);
        values.clear();
        expect(tracked::live == 2);
        values.emplace_back(9);
        values = std::move(moved);
        expect(values.size() == 2 && moved.size() == 2 && values[1].value == 5);
        expect(tracked::live == 4);
    }
    expect(tracked::live == 0);
    {
        std::inplace_vector<tracked, 1> full;
        full.emplace_back(7);
        const auto before = tracked::constructed;
        expect(!full.try_emplace_back(99) && tracked::constructed == before && full[0].value == 7);
    }
    expect(tracked::live == 0);
    {
        std::inplace_vector<std::unique_ptr<int>, 1> owning;
        auto first = std::make_unique<int>(10);
        expect(owning.try_push_back(std::move(first)).has_value() && !first);
        auto second = std::make_unique<int>(20);
        expect(!owning.try_push_back(std::move(second)) && second && *second == 20);
        std::inplace_vector<std::unique_ptr<int>, 0> zero;
        expect(!zero.try_push_back(std::move(second)) && second);
    }
    {
        std::inplace_vector<inplace_unit::aligned_value, 3> aligned;
        aligned.emplace_back(3);
        aligned.emplace(aligned.begin(), 2);
        expect(reinterpret_cast<std::uintptr_t>(aligned.data()) % 64 == 0);
        expect(aligned[0].value == 2 && aligned[1].value == 3);
    }
    int left = 1, right = 2;
    std::optional<int&> borrowed(left);
    auto copied = borrowed;
    borrowed = right;
    *borrowed = 5;
    expect(left == 1 && right == 5 && std::addressof(*copied) == &left);
    const std::optional<int&> const_handle = borrowed;
    *const_handle = 6;
    std::optional<const int&> readonly = borrowed;
    expect(right == 6 && *readonly == 6);
    borrowed.reset();
    expect(!borrowed && right == 6);
    borrowed.emplace(left);
    expect(std::addressof(*borrowed) == &left);
    borrowed.emplace(right);
    borrowed.swap(copied);
    expect(std::addressof(*borrowed) == &left && std::addressof(*copied) == &right);
    expect(borrowed.transform([](int value) { return value + 1; }) == 2);
    return runtime_unit::finish();
}
