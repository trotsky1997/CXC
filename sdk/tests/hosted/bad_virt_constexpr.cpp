struct X { virtual constexpr int f() pre(false){return 1;} };struct D:X {constexpr int f()override{return 4;}};
constexpr int call(X& x){return x.f();} constexpr int inspect(){D d;return call(d);}static_assert(inspect()==4);
