#include <ranges>
#include <vector>

namespace rg = std::ranges;
using O = rg::any_view_options;
rg::any_view<int, O::input | O::copyable> bad(std::vector<int>{1,2});
