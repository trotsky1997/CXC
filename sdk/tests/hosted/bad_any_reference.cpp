#include <ranges>

namespace rg = std::ranges;
using O = rg::any_view_options;
struct Unrelated {};
rg::any_view<int, O::input, Unrelated&, int&&> bad;
