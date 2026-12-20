int visits; bool touch(){++visits;return true;}
struct Result{int n; explicit Result(int tag):n(tag){} Result(const Result&)=delete;Result(Result&&)=delete;~Result(){}};
struct Base{virtual Result f(int n) pre(touch()) post(r: r.n==3&&touch())=0;};
struct D:Base{Result f(int n)override pre(touch())post(r:r.n==3&&touch()){return Result(n);}};
Result by(Base& b){return b.f(3);}int main(){D d;auto r=by(d);return r.n!=3||visits!=4;}
