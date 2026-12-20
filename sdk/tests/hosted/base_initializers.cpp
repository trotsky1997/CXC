struct Base { int x; };struct Point:Base {int y;};
constexpr Point p{.x=42,.y=23};static_assert(p.x==42 && p.y==23);
