#include <ranges>

namespace rg = std::ranges;
using O = rg::any_view_options;
rg::any_view<int, O::input, int&, int&&, const long> bad;
