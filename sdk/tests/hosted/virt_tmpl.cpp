int hits;bool check(){++hits;return true;}
template<class T>struct X{virtual T f(T t) pre(check())post(r:check()&&r>0)=0;};
struct D:X<int>{int f(int t)override pre(check())post(check()){return t;}};
template<class U> U call(X<U>&x){return x.f(9);}
int main(){D d;return call(d)!=9||hits!=4;}
