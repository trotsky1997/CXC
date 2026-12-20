int visits; bool check(int n){visits=10*visits+n;return true;}
struct X{virtual int f() pre(check(1)) post(check(4)) =0;};struct D:X{int f()override pre(check(2))post(check(3)){throw 1;}};
int by(X&b){return b.f();} int main(){D d;try{by(d);}catch(int value){return visits!=12||value!=1;}return 1;}
