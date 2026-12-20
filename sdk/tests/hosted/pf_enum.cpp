enum class E { a,b }; constexpr E& operator++(E& e) noexcept { e=E::b;return e;} E operator++(E&,int) = default; constexpr bool f(){E v=E::a; return v++==E::a && v==E::b;} static_assert(f());
