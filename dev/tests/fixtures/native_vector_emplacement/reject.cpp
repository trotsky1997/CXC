// SPDX-License-Identifier: Apache-2.0
#include <vector>
struct Item
{
	Item() = default;
	Item(const char*) = delete;
};
int main()
{
	std::vector<Item> items;
	items.emplace_back("invalid");
}
