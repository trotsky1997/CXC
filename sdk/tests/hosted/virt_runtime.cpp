int seen=0;
bool mark(int v){seen=seen*10+v;return true;}
struct Base {virtual int f(int n) pre(n==3 && mark(1)) post(ret: ret==4 && mark(4)) {return n+1;}};
struct D:Base { int f(int n) override pre(n==3 && mark(2)) post(ret:ret==4 && mark(3)) {return n+1;}};
__attribute__((noinline)) int call(Base &b,int n){return b.f(n);}
int main(){D d;int k=2;int r=call(d,++k);if(k!=3 || r!=4 || seen!=1234)return 1;seen=0;d.f(3);if(seen!=23)return 2;seen=0;d.Base::f(3);if(seen!=14)return 3;return 0;}
