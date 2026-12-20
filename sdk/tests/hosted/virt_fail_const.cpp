struct X{virtual constexpr int f(int n)pre(n>0){return n;}};struct Y:X{constexpr int f(int n)override{return n;}};
constexpr int test(X& b){return b.f(-1);} constexpr int use(){Y y;return test(y);}static_assert(use()==-1);int main(){return 0;}
