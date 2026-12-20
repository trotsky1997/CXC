template<class X> struct A { static constexpr int x=1;using value=X; }; template<class X> struct B { static constexpr int x=2;using value=X; };
template<int N,template<class>class...T>using index=T...[N]<long>; static_assert(index<1,A,B>::x==2 && index<0,B,A>::x==2);
