// SPDX-License-Identifier: Apache-2.0
#include <valarray>
#include <limits>
#include <utility>

namespace {
constexpr int twice(int n) { return n * 2; }
constexpr int increment_ref(const int& n) { return n + 1; }

constexpr bool owned_values()
{
	std::valarray<int> empty;
	if (empty.size() || empty.sum() || empty.shift(2).size() || empty.cshift(-1).size())
		return false;
	std::valarray<int> zeros(3);
	if (zeros.size() != 3 || zeros.sum() != 0)
		return false;
	std::valarray<int> a{1, 2, 3, 4};
	std::valarray<int> copy(a);
	copy[0] = 9;
	if (a[0] != 1 || copy[0] != 9 || a.sum() != 10 || a.min() != 1 || a.max() != 4)
		return false;
	std::valarray<int> moved(std::move(copy));
	if (moved.size() != 4 || moved[0] != 9)
		return false;
	std::valarray<int> assigned;
	assigned = a;
	assigned[1] = 7;
	if (a[1] != 2)
		return false;
	assigned = std::move(moved);
	if (assigned[0] != 9)
		return false;
	assigned = 6;
	if (assigned.sum() != 24)
		return false;
	assigned.resize(2, 5);
	if (assigned.size() != 2 || assigned.sum() != 10)
		return false;
	assigned.resize(2);
	return assigned.sum() == 0;
}

constexpr bool operations()
{
	std::valarray<int> a{1, 2, 3, 4};
	std::valarray<int> b{4, 3, 2, 1};
	a += b;
	if (a.min() != 5 || a.max() != 5)
		return false;
	a -= 1;
	a *= 3;
	a /= 2;
	if (a.sum() != 24)
		return false;
	a %= 5;
	a ^= 3;
	a |= 4;
	a &= 7;
	a <<= 1;
	a >>= 1;
	if (a[0] != 7)
		return false;
	a = std::valarray<int>{1, 2, 3, 4};
	a = 10 - a;
	if (a[0] != 9 || a[3] != 6)
		return false;
	a = 24 / std::valarray<int>{2, 3, 4};
	if (a[0] != 12 || a[1] != 8 || a[2] != 6)
		return false;
	a = (a + 2) * std::valarray<int>{1, 2, 3};
	if (a[0] != 14 || a[1] != 20 || a[2] != 24)
		return false;
	a = -a;
	if (a[0] != -14)
		return false;
	a = +a;
	return a[2] == -24;
}

constexpr bool comparisons()
{
	std::valarray<int> a{1, 0, 3};
	std::valarray<int> b{2, 0, 1};
	auto less = a < b;
	auto equal = a == 0;
	auto greater = 2 < a;
	auto logical = !a;
	auto both = a && b;
	auto either = a || b;
	auto different = a != b;
	auto at_most = a <= 1;
	auto at_least = 1 <= a;
	auto above = a > b;
	return less[0] && !less[1] && !less[2] && equal[1] &&
	       greater[2] && logical[1] && both[0] && !both[1] &&
	       either[2] && different[2] && at_most[0] && at_least[2] && above[2];
}

constexpr bool extraction()
{
	std::valarray<int> a{1, 2, 3, 4, 5};
	auto s = a[std::slice(1, 2, 2)];
	if (s.size() != 2 || s[0] != 2 || s[1] != 4)
		return false;
	s[0] = 99;
	if (a[1] != 2)
		return false;
	auto repeated = a[std::slice(2, 3, 0)];
	if (repeated.sum() != 9 || a[std::slice(100, 0, 9)].size())
		return false;
	auto left = a.shift(2);
	auto right = a.shift(-2);
	auto wrap = a.cshift(-2);
	auto far = a.shift(std::numeric_limits<int>::min());
	if (left[0] != 3 || left[3] || right[0] || right[2] != 1 || far.sum())
		return false;
	if (wrap[0] != 4 || wrap[1] != 5 || wrap[2] != 1 || a.cshift(6)[0] != 2)
		return false;
	auto doubled = a.apply(twice);
	auto incremented = a.apply(increment_ref);
	return doubled.sum() == 30 && incremented[4] == 6;
}

constexpr bool floating_values()
{
	const double values[]{1.5, 2.0, 4.5};
	std::valarray<double> a(values, 3);
	a *= 2.0;
	auto b = a / 2.0;
	return b.sum() == 8.0 && b.min() == 1.5 && b.max() == 4.5;
}

static_assert(owned_values());
static_assert(operations());
static_assert(comparisons());
static_assert(extraction());
static_assert(floating_values());
}

int main()
{
	return owned_values() && operations() && comparisons() && extraction() && floating_values() ? 0 : 1;
}
