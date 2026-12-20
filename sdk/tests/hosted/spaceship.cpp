#include <compare>
struct A { int x; decltype(auto) operator<=>(const A&) const = default; auto operator<(const A&) const = default; };
static_assert(A{1}<A{2});
