// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <array>
#include <unordered_map>
#include <vector>
#include <utility>

int alive = 0;
int attempts = 0;
bool reject = false;
struct Mapped
{
	int value = 0;
	Mapped()
	{
		++attempts;
		if (reject) throw 17;
		++alive;
	}
	Mapped(const Mapped&) = delete;
	Mapped(Mapped&&) = delete;
	~Mapped() noexcept { --alive; }
};
enum class Grade { a, b };

int main()
{
	static_assert(!__is_constructible(std::pair<const unsigned, unsigned>, unsigned));
	{
		std::unordered_map<unsigned, Mapped> map;
		Mapped* p = &map[1];
		p->value = 42;
		if (alive != 1 || attempts != 1 || map.size() != 1 || p != &map.at(1)) return 1;
		reject = true;
		if (map.try_emplace(1u).second || &map[1] != p || attempts != 1) return 2;
		try
		{
			map.try_emplace(2u);
			return 3;
		}
		catch (int n)
		{
			if (n != 17 || alive != 1 || attempts != 2 || map.size() != 1 || map.count(2) || p->value != 42)
				return 4;
		}
		reject = false;
		if (!map.try_emplace(2u).second || alive != 2 || attempts != 3 || map[2].value != 0)
			return 5;
	}
	if (alive != 0) return 6;
	std::unordered_map<unsigned, unsigned> counts;
	const unsigned key = 9;
	if (counts[key] != 0 || ++counts[key] != 1 || counts.at(key) != 1) return 7;
	std::vector<unsigned> x{1u, 3u, 8u}, y{1u, 3u, 8u};
	x.reserve(100);
	if (x != y) return 8;
	y[2] = 9;
	if (x == y) return 9;
	y[2] = 8;
	y.pop_back();
	if (x == y) return 10;
	std::vector<Grade> grades{Grade::a, Grade::b};
	if (grades != grades) return 11;
	using Coord = std::array<unsigned, 3>;
	Coord rows[4] = {{{1,256,0}}, {{1,255,8}}, {{0,9,0}}, {{1,255,7}}};
	std::sort(rows, rows + 4);
	if (rows[0][0] != 0 || rows[1][2] != 7 || rows[2][2] != 8 || rows[3][1] != 256) return 12;
	return 42;
}
