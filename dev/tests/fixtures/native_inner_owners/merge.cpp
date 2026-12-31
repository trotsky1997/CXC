// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <cstddef>
#include <iterator>

struct Record
{
	int key;
	int ordinal;
};

// A writable bidirectional iterator that deliberately has no indexing.
struct Cursor
{
	using value_type = int;
	using difference_type = std::ptrdiff_t;
	using pointer = int*;
	using reference = int&;
	using iterator_category = std::bidirectional_iterator_tag;

	int* position;
	int& operator*() const { return *position; }
	int* operator->() const { return position; }
	Cursor operator++(int) { return Cursor{ position++ }; }
	Cursor operator--(int) { return Cursor{ position-- }; }
	Cursor& operator++()
	{
		++position;
		return *this;
	}
	Cursor& operator--()
	{
		--position;
		return *this;
	}
	bool operator==(const Cursor& other) const { return position == other.position; }
	bool operator!=(const Cursor& other) const { return position != other.position; }
};

struct Owner
{
	int value;
	explicit Owner(int n) : value(n) {}
	Owner(const Owner&) = delete;
	Owner& operator=(const Owner&) = delete;
	Owner(Owner&&) noexcept = default;
	Owner& operator=(Owner&&) noexcept = default;
};

int main()
{
	// Include both empty halves, unequal sizes, and equal keys in each
	// run. The original ordinal must break ties without comparator help.
	for (int left = 0; left <= 28; ++left)
		for (int right = 0; right <= 28; ++right)
		{
			Record data[56];
			for (int i = 0; i < left; ++i)
				data[i] = Record{ 2 * (i / 2), i };
			for (int i = 0; i < right; ++i)
				data[left + i] = Record{ i / 2, left + i };
			std::inplace_merge(
				data, data + left, data + left + right, [](const Record& a, const Record& b) { return a.key < b.key; });
			bool seen[56] = {};
			for (int i = 0; i < left + right; ++i)
			{
				const int n = data[i].ordinal;
				if (n < 0 || n >= left + right || seen[n])
					return 1;
				seen[n] = true;
				if (data[i].key != (n < left ? 2 * (n / 2) : (n - left) / 2))
					return 2;
				if (i && (data[i - 1].key > data[i].key || (data[i - 1].key == data[i].key && data[i - 1].ordinal > n)))
					return 3;
			}
		}
	int values[] = { 4, 5, 6, 1, 2, 3 };
	std::inplace_merge(values, values + 3, values + 6);
	for (int i = 0; i < 6; ++i)
		if (values[i] != i + 1)
			return 4;
	std::inplace_merge(values, values + 6, values + 6);
	int reversed[] = { 10, 7, 2, 11, 8, 1 };
	std::inplace_merge(reversed, reversed + 3, reversed + 6, [](int x, int y) { return x > y; });
	const int expected[] = { 11, 10, 8, 7, 2, 1 };
	for (int i = 0; i < 6; ++i)
		if (reversed[i] != expected[i])
			return 5;
	int pairs[] = { 1, 3, 5, 0, 2, 4 };
	std::inplace_merge(Cursor{ pairs }, Cursor{ pairs + 3 }, Cursor{ pairs + 6 });
	for (int i = 0; i < 6; ++i)
		if (pairs[i] != i)
			return 6;
	Record ties[] = { { 5, 0 }, { 3, 1 }, { 3, 2 }, { 4, 3 }, { 3, 4 }, { 1, 5 } };
	std::inplace_merge(ties, ties + 3, ties + 6, [](const Record& a, const Record& b) { return a.key > b.key; });
	const int order[] = { 0, 3, 1, 2, 4, 5 };
	for (int i = 0; i < 6; ++i)
		if (ties[i].ordinal != order[i])
			return 7;
	Owner uneven[] = { Owner(3), Owner(1), Owner(2) };
	std::inplace_merge(uneven, uneven + 1, uneven + 3, [](const Owner& a, const Owner& b) {
		return a.value < b.value;
	});
	if (uneven[0].value != 1 || uneven[1].value != 2 || uneven[2].value != 3)
		return 8;
	return 42;
}
