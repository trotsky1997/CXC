struct T { int x; auto& operator=(const T&) = default; decltype(auto) operator=(T&&) = default; };
constexpr bool f(){T a{2},b{3}; bool x = &(a=b)==&a && a.x==3; a = T{6}; return x && a.x==6;} static_assert(f());
