struct A{int i; constexpr void operator++(){++i;} auto operator++(this A& a,int)=default;}; constexpr int f(){A a{5}; A v=a++;return a.i+v.i;}static_assert(f()==11);
