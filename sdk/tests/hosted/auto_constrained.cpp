#include <concepts>
struct A{int x; std::same_as<bool> auto operator==(const A&) const = default; };
static_assert(A{2}==A{2});
