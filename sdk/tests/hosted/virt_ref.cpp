int hits;bool check(){++hits;return true;}
struct Base{virtual int& f(int& x) pre(check()) post(r:r==5 && check()) =0;};
struct D:Base{int& f(int& x)override pre(check())post(r:r==5 && check()){return x;}};
int& by(Base& b,int& x){return b.f(x);}int main(){D d;int n=5;return &by(d,n)!=&n||hits!=4;}
