int calls,copies;bool mark(int n){calls=calls*10+n;return true;}
struct A{int n;A(int v):n(v){} A(const A&v):n(v.n){++copies;} ~A(){}};
struct X{virtual int f(A a) pre(a.n==6&&mark(1)) post(r:r==6&&mark(4)) =0;};
struct D:X{ int f(A a)override pre(mark(2))post(r:mark(3)){return a.n;}};
int by(X& c,A& a){return c.f(a);} int main(){D d;A a(6);return by(d,a)!=6||calls!=1234||copies!=1;}
