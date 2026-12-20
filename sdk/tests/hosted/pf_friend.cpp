struct A { int n; friend constexpr void operator--(A& a){--a.n;} friend decltype(auto) operator--(A&,int)=default;}; constexpr int f(){A a{5};auto v=a--;return v.n*2+a.n;} static_assert(f()==14);
