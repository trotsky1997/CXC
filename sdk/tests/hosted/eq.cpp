struct A { int x; auto operator==(const A&) const = default; decltype(auto) operator!=(const A&) const = default; };
static_assert(A{4}==A{4}); static_assert(A{1}!=A{2});
