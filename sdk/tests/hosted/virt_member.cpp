int hits;bool check(){++hits;return true;}
struct X{virtual int f() pre(check())post(check()){return 2;}};
struct D:X{int f()override pre(check())post(check()){return 3;}};
int test(X&x,int(X::*g)()){return (x.*g)();}
int main(){D d;return test(d,&X::f)!=3 || hits!=2;}
