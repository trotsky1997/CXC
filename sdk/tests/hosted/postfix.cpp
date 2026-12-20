struct A { int x; constexpr A& operator++() noexcept { ++x; return *this; } auto operator++(int) = default; };
constexpr int f(){A a{5}; return a++.x + a.x;} static_assert(f() == 11); static_assert(noexcept(A{}++));
