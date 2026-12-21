#include <ranges>
#include <vector>

namespace rg = std::ranges;
using O = rg::any_view_options;
rg::owning_view<std::vector<int>> owned(std::vector<int>{1,2});
rg::any_view<int> bad(owned);
