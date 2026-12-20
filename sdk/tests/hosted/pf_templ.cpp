template<class T> struct V{T n; constexpr V& operator++(){++n;return *this;} auto operator++(int)=default;}; constexpr int f(){V<int> v{5}; auto a=v++;return v.n+2*a.n;} static_assert(f()==16);
